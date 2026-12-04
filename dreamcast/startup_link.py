"""Identify surviving relocations from one native entry; never stub a missing import."""
import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def relocations(listing):
    section = None
    for line in listing.splitlines():
        if line.startswith('RELOCATION RECORDS FOR ['):
            section = line.split('[',1)[1].split(']',1)[0]
        elif section and (m := re.match(r'^[0-9a-fA-F]+\s+\S+\s+(\S+)',line)):
            yield section, re.split(r'[+-]0x',m[1])[0]


def shortest_paths(symbols, relocs, root, missing):
    """One static section path per import, not an execution order."""
    where = {}
    for line in symbols.splitlines():
        fields = line.split()
        if len(fields)>=4 and fields[-3].startswith('.'):
            where[fields[-1]] = fields[-3]
    edges = collections.defaultdict(set)
    for section, name in relocs:
        if name in missing or name in where:
            edges[section].add(where.get(name, name))
    start = where[root]
    previous = {start:None}
    queue = collections.deque([start])
    while queue:
        s = queue.popleft()
        for n in sorted(edges[s]):
            if n not in previous:
                previous[n] = s
                queue.append(n)
    paths = {}
    for name in sorted(set(missing) & previous.keys()):
        walk = [name]
        while previous[walk[-1]] is not None:
            walk.append(previous[walk[-1]])
        paths[name] = walk[::-1]
    return paths


def trace(build, cc, entry, kos_cc, stop_iface=None, pilot=None, overlay_sdk=None):
    b = build.resolve()
    report = json.loads((b / 'report.json').read_text())
    if bool(report.get("stock_overlay_pilot")) != bool(pilot):
        raise ValueError("use --stock-pilot only with a matching --stock-overlay-pilot compile")
    out = Path(tempfile.mkdtemp(prefix='startup-', dir=b))
    print(out, flush=True)
    run = lambda cmd: subprocess.check_output(cmd, cwd=ROOT, text=True)
    tool = lambda name: str(Path(cc).with_name(Path(cc).name.removesuffix('gcc') + name))
    if run([cc, '--version']).splitlines()[0] != report['compiler']:
        raise ValueError('use matching SH-4 GCC')
    for f, h in report['input_sha256'].items():
        if hashlib.sha256((ROOT/f).read_bytes()).hexdigest() != h:
            raise ValueError(f'build inputs changed: {f}')
    rows = {b/Path(u['source']).with_suffix('.o'): u for u in report['units'] if u['state'] == 'object'}
    if pilot:
        rows = {path: unit for path, unit in rows.items()
                if not Path(unit["source"]).is_relative_to("src/mod")}
    extras = [b/report[k] for k in ('disc_map','screen_data','resident_data','kos_hsync',
              'kos_display','kos_boot_services','kos_pad','kos_disc','kos_sfx','kos_voice') if report.get(k)]
    extras += [b/report[k]['object'] for k in ('adx_bgm','sfd_movie','module_tables') if report.get(k)]
    extras.extend(b/obj for obj in (report.get("native_scene") or {}).get("objects", []))
    if (b/'entries/inventory.json').exists():
        from effect_catalog import emit
        emit(b/'entries/inventory.json', out/'catalog.c', metadata_only=bool(pilot))
        run([cc,*report['flags'],'-DDOTR_DREAMCAST_GAME','-ffunction-sections','-fdata-sections',
             '-c',out/'catalog.c','-o',out/'catalog.o'])
        extras.append(out/'catalog.o')
    link_env = os.environ.copy()
    if pilot:
        sdk = Path(os.environ["KOS_BASE"]).resolve(strict=True)
        pilot = pilot.resolve(strict=True)
        overlay_sdk = overlay_sdk.resolve(strict=True)
        intake = json.loads((pilot/"pilot-inputs.json").read_bytes())
        sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
        if (intake["resident_report"] != sha(b/"report.json") or
                any(sha(Path(f)) != h for f,h in intake["files"].items())):
            raise ValueError("pilot packages, import gates, or matching build changed")
        if run(["git","-C",overlay_sdk,"rev-parse","HEAD"]).strip() != report["kos_head"]:
            raise ValueError("overlay range loader must be based on the same SDK pin")
        for rel, expected in (
                ("addons/include/kos/overlay.h", "26c10fb222cc5c40760c40f083148dc6ac84506a3844d62493a76c211faabe6b"),
                ("addons/libkosoverlay/overlay.c", "b2cd3f94fadf7774b85e961d60fad26d5b34efd9d1a0075c892a51ba86c795d2"),
                ("addons/libkosoverlay/package.c", "d108e14139fcddc475f8b4c67b7daf6b88a4cea47a4cd400e813f473bbdfb870")):
            if sha(overlay_sdk/rel) != expected:
                raise ValueError("unreviewed range-loader input: " + rel)
        sources = [
            "dreamcast/effects/resident_effect_owner.c",
            "dreamcast/effects/stock_effect_source.c", "dreamcast/effects/stock_scheduler.c",
            "dreamcast/math/stock_math_thunks.c", pilot/"pilot_services.S",
            pilot/"package/dco_project.c", pilot/"afs/dotr_overlay_afs.generated.c",
            overlay_sdk/"addons/libkosoverlay/overlay.c",
            overlay_sdk/"addons/libkosoverlay/package.c",
        ]
        flags = ["-ml","-m4-single","-Wa,--isa=sh4","-std=gnu17","-O2","-ffunction-sections","-fdata-sections",
                 "-D_arch_dreamcast","-DDOTR_DCO_STOCK_PILOT",
                 *("-I"+str(path) for path in (ROOT/"include", pilot/"package",pilot/"afs",
                     overlay_sdk/"addons/include",sdk/"include",sdk/"kernel/arch/dreamcast/include"))]
        for source in map(Path, sources):
            obj = out/(source.stem+".o")
            game_flags = ["-DDOTR_DREAMCAST","-DDOTR_DREAMCAST_GAME",
                          "-ffreestanding","-I"+str(b)] if source.stem == "stock_math_thunks" else []
            run([cc,*flags,*game_flags,"-c",source,"-o",obj])
            extras.append(obj)
        # Use the selected SDK's exact script apart from its explicit P1
        # reservation. Replace the wrapper's script, never add a second -T.
        script_opt = "-T"+str(sdk/"utils/ldscripts/shlelf.xc")
        if link_env.get("KOS_LD_SCRIPT") != script_opt or link_env["KOS_LDFLAGS"].split().count(script_opt) != 1:
            raise ValueError("expected selected KOS SH linker script in the wrapper")
        script = Path(script_opt[2:]).read_text()
        end = "  _end = .; PROVIDE (end = .);"
        if script.count(end) != 1:
            raise ValueError("cannot place P1 reservation immediately before the heap")
        link_script = out/"pilot-resident.ld"
        link_script.write_text(script.replace(end, (pilot/"layout/slots.ld").read_text() + end))
        link_env["KOS_LDFLAGS"] = link_env["KOS_LDFLAGS"].replace(script_opt, "-T"+str(link_script))
        (out/"stock-overlay-pilot.json").write_text(json.dumps(dict(
            incomplete=True, excluded_member_bodies=True, supported_members=["c400","c401"],
            pilot_input_receipt_sha256=sha(pilot/"pilot-inputs.json"),
            linker_script_sha256=sha(link_script),
            sources={str(f):sha(ROOT/f) for f in map(Path, sources)}
        ),indent=2)+"\n")
    providers = {}
    for line in run([tool('nm'),'-A','-g','--defined-only',*rows,*extras]).splitlines():
        source, typ, name = line.rsplit(maxsplit=2)
        source = Path(source.rsplit(':',1)[0])
        if name in providers and providers[name] != source:
            raise ValueError(f'ambiguous definition: {name}')
        providers[name] = source

    def prepare(obj):
        if obj not in rows:
            return obj
        u = rows[obj]
        f = ROOT/u['source']
        if hashlib.sha256(f.read_bytes()).hexdigest() != u['source_sha256']:
            raise ValueError(f'unit changed: {f}')
        if '-ffunction-sections' in u['flags'] and '-fdata-sections' in u['flags']:
            return obj
        if (u['entry'] or '').startswith('dotr_play_'):
            f = b/'entries'/f.name
        dest = out/obj.relative_to(b)
        dest.parent.mkdir(parents=True, exist_ok=True)
        with dest.with_suffix('.log').open('w') as log:
            subprocess.run([cc,*u['flags'],'-ffunction-sections','-fdata-sections','-c',f,'-o',dest],
                           stdout=log,stderr=subprocess.STDOUT,cwd=ROOT,check=True)
        return dest

    target = '_' + entry
    selected = {}
    needed = {providers[target]}
    linked = out/'closure.o'
    while needed:
        batch = sorted(needed)
        with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
            selected.update(zip(batch,pool.map(prepare,batch)))
        run([tool('ld'),'-EL','-r','--gc-sections','-u',target,'-o',linked,*selected.values()])
        # nm -u still includes imports belonging only to discarded code.
        undefined = {l.split()[-1] for l in run([tool('nm'),'-u',linked]).splitlines()}
        missing = collections.defaultdict(set)
        listing = run([tool('objdump'),'-r',linked])
        for section, name in relocations(listing):
            if name in undefined:
                missing[name].add(section)
        needed = {providers[s] for s in missing if s in providers} - set(selected)
    result = dict(entry=entry, objects=[str(p.relative_to(b)) for p in selected],
                  unresolved={k:sorted(v) for k,v in sorted(missing.items())},
                  paths=shortest_paths(run([tool('objdump'),'-t',linked]),relocations(listing),target,missing))
    (out/'closure.json').write_text(json.dumps(result, indent=2)+'\n')
    print(f'{len(selected)} objects; {len(missing)} referenced unresolved imports before libraries')
    if kos_cc:
        # Link original sections (not the diagnostic relocatable) with KOS crt
        # and the genuine game main. No test entry, wrap or unresolved-symbol
        # suppression. Include objects that KOS startup might reference itself.
        kos = Path(os.environ['KOS_BASE'])
        if run(['git','-C',kos,'rev-parse','HEAD']).strip() != report['kos_head']:
            raise ValueError('KOS revision differs from object build')
        music = (report.get('adx_bgm') or {}).get('archives',{})
        movie = report.get('sfd_movie') or {}
        for f,h in (music | movie.get('archives',{}) | movie.get('headers',{})).items():
            if hashlib.sha256(Path(f).read_bytes()).hexdigest()!=h:
                raise ValueError(f'audio archive changed: {f}')
        rest = sorted((set(rows) | set(extras)) - set(selected))
        platform = []
        if stop_iface:
            # Explicit comparison/carrier for the game-pin STOP fix. Never
            # replace the SDK archive or pick a host's ambient object.
            if report['kos_head'] != '639e00c32f3ec285537759961baa18aae51e80ed':
                raise ValueError('the isolated STOP correction is for the original game SDK only')
            stop_iface = stop_iface.resolve(strict=True)
            firmware = out/'stop-firmware.bin'
            run([tool('objcopy'),'-O','binary','-j','.rodata.snd_stream_drv_data',stop_iface,firmware])
            digest=hashlib.sha256(firmware.read_bytes()).hexdigest()
            if digest!='46936975d41d1e3fac63dc3309a0309227555d45b33141890d02e6953badb609':
                raise ValueError('STOP interface lacks the verified source-built firmware')
            (out/'sound-interface.json').write_text(json.dumps(dict(
                correction='1e8e82cd7cd880979949cc6ebb14a8c428f41631',
                firmware_sha256=digest,object_sha256=hashlib.sha256(stop_iface.read_bytes()).hexdigest()
            ),indent=2)+'\n')
            platform.append(stop_iface)
        # An archive leaves unrelated objects out unless the linker needs
        # them. Their original sections may be coarser than selected ones.
        fallback = out/'remaining.a'
        run([tool('ar'),'rcs',fallback,*rest])
        with (out/'game-link.log').open('w') as log:
            status = subprocess.run([kos_cc,'-Wl,--gc-sections','-Wl,-Map,'+str(out/'game.map'),'-o',out/'game.elf',
                *selected.values(),*platform,'-Wl,--start-group',fallback,*music,*movie.get('archives',{}),'-lm','-Wl,--end-group'],
                cwd=ROOT,env=link_env,stdout=log,stderr=subprocess.STDOUT).returncode
        if pilot and status == 0:
            symbols = run([tool('nm'),'-g','--defined-only',out/'game.elf'])
            if re.search(r"(?m)\b_dotr_play_[bcm][0-9]{3}$",symbols):
                raise ValueError("resident leaked a module body")
        print(f'KOS executable link exit {status}: {out}/game-link.log')
        return status
    return 0


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path)
    p.add_argument('--entry',default='Main_Init')
    p.add_argument('--cc',default='sh-elf-gcc')
    p.add_argument('--kos-cc',help='attempt an actual unmodified game executable link (requires --entry main)')
    p.add_argument('--stop-iface',type=Path,help='explicit snd_iface.o from tests/build_bgm_stop_control.sh')
    p.add_argument('--stock-pilot',type=Path,help='sealed incomplete C400/C401 pilot artifact directory')
    p.add_argument('--overlay-sdk',type=Path,help='reviewed isolated SDK range-loader checkout')
    a = p.parse_args()
    if a.kos_cc and a.entry != 'main':
        p.error('--kos-cc requires --entry main')
    if a.stop_iface and not a.kos_cc:
        p.error('--stop-iface requires --kos-cc')
    if bool(a.stock_pilot) != bool(a.overlay_sdk) or (a.stock_pilot and not a.kos_cc):
        p.error('--stock-pilot requires --overlay-sdk and --kos-cc')
    raise SystemExit(trace(a.build,shutil.which(a.cc) or p.error('need SH-4 GCC'),a.entry,a.kos_cc,
                           a.stop_iface,a.stock_pilot,a.overlay_sdk))
