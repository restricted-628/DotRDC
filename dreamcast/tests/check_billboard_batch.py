"""Build the amended SH-4 entries in parallel and compare every changed draw leaf."""
import argparse
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import re
import shutil
import subprocess as sp
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SHAPES = {"single": "b000:01E02A30", "particle": "b001:01E00A30"}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("entries", type=Path, help="generated game entries directory")
    cli.add_argument("--jobs", type=int, default=4)
    args = cli.parse_args()
    entries = args.entries.resolve(strict=True)
    os.chdir(ROOT)
    dest = ROOT / "build/dreamcast"
    dest.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="billboards-", dir=dest))
    print(out, flush=True)
    sdk = Path(os.environ["KOS_BASE"])
    cc = shutil.which("sh-elf-gcc")
    prefix = cc.removesuffix("gcc")
    flags = ["-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding", "-ffp-contract=off",
             "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections", "-DDOTR_DREAMCAST",
             "-DDOTR_DREAMCAST_GAME", "-D_arch_dreamcast", "-Iinclude", "-Isrc", "-I"+str(entries.parent),
             "-I"+str(sdk/"include"), "-I"+str(sdk/"addons/include"),
             "-I"+str(sdk/"kernel/arch/dreamcast/include"), "-isystem", str(sdk/"addons/libsh4zam/upstream/include")]
    report = json.loads((entries.parent/'report.json').read_bytes())
    if sp.check_output([cc,'--version'],text=True).splitlines()[0] != report['compiler']:
        raise ValueError('use the compiler from the selected game build')
    member_flags = [*report['flags'], '-DDOTR_DREAMCAST_GAME','-DDOTR_DREAMCAST_MODULE',
                    '-ffp-contract=off', '-I'+str(entries.parent)]
    run = lambda cmd: sp.run(cmd, check=True, capture_output=True)
    members = {}
    for path in sorted((ROOT/"src/mod").glob("*.c")):
        source = path.read_text()
        for kind, shape in SHAPES.items():
            if f'#include "dreamcast/effect_billboard_{kind}.inc"' not in source:
                continue
            body = source.split("/* shape "+shape+",", 1)[1].split("/* shape ", 1)[0]
            function = re.search(r"static s32 (func_[0-9A-F]+_\w+)\(s32 obj,", body)[1]
            members.setdefault(path.stem, []).append((kind, function))
    if len(members) != 57 or sum(map(len,members.values())) != 66:
        raise ValueError("review the changed billboard families and update their coverage")

    def build(item):
        member, leaves = item
        entry = entries/(member+".c")
        objects = []
        for variant in ("original", "native"):
            roots = ["-u", "_dotr_play_"+member] if variant=="native" else []
            code = '#include "'+str(entry)+'"\n'
            for kind, func in leaves:
                name = f"{variant}_{member}_{kind}"
                code += f"int {name}(int ot, void *a,void *b,void *c){{return {func}(ot,a,b,c);}}\n"
                roots.extend(["-u", "_"+name])
            src = out/f"{variant}_{member}.c"
            src.write_text(code)
            obj = src.with_suffix(".o")
            root = src.with_suffix(".root.o")
            defs = ["-DDOTR_TEST_BILLBOARD_REFERENCE"] if variant=="original" else []
            run([cc,*member_flags,*defs,"-c",src,"-o",obj])
            if variant=="native":
                actual = out/(member+".member.o")
                run([prefix+"ld","-EL","-r","--gc-sections",*roots[:2],obj,"-o",actual])
                imports = run([prefix+"nm","-u",actual]).stdout.split()
                if b"_dotr_billboard_project" not in imports or b"_dotr_billboard_shape" not in imports:
                    raise ValueError(f"no native projector in rooted {member}")
                roots = roots[2:]
            run([prefix+"ld","-EL","-r","--gc-sections",*roots,obj,"-o",root])
            objects.append(root)
        return objects

    try:
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            objects = [obj for group in pool.map(build,members.items()) for obj in group]
        common = []
        for source in ("src/render/ex3d.c","src/render/rhgeom.c","src/sdk/dreamcast/vu0_vectors.c","src/effect_lib/lk.c"):
            obj=out/(Path(source).stem+".o")
            run([cc,*flags,"-c",source,"-o",obj])
            common.append(obj)
        def bind(member):
            obj = out/(member+'.bound.o')
            run([prefix+'ld','-EL','-r','--gc-sections','-u','_dotr_play_'+member,
                 out/(member+'.member.o'), *common[:3], '-o',obj])
            if b'_dotr_billboard_' in run([prefix+'nm','-u',obj]).stdout:
                raise ValueError(f'unbound billboard provider in {member}')
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(bind,members))
        table = ""
        rows = []
        for name, leaves in members.items():
            for kind,_ in leaves:
                pair = [f"{v}_{name}_{kind}" for v in ("original","native")]
                table += "".join("extern draw_fn "+func+";\n" for func in pair)
                rows.append("{"+",".join(pair)+","+str(int(kind=="particle"))+"}")
        (out/"billboards.inc").write_text(table+"static const struct row rows[]={"+",".join(rows)+"};\n")
        fixture=out/"compare.o"
        run([cc,*flags,"-iquote",str(out),"-c","dreamcast/tests/billboard_batch.c","-o",fixture])
        elf=out/"compare.elf"
        run([cc,"-ml","-m4-single","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",fixture,
             *objects,*common,"-lc","-lgcc","-o",elf])
        res=run([prefix+"gdb","-nx","-q","-batch",elf,"-ex","set endian little","-ex","target sim",
                 "-ex","load","-ex","break *main","-ex","break *billboards_done","-ex","run",
                 "-ex","set $r15=0x300000","-ex","continue","-ex",
                 'printf "members=57 leaves=66 cases=%u draws=%u checks=%u errors=%u first=%u\\n", *(unsigned*)&cases, *(unsigned*)&draws, *(unsigned*)&checks, *(unsigned*)&errors, *(unsigned*)&first'])
        (out/"result.log").write_bytes(res.stdout+res.stderr)
        line = re.search(rb"^members=57 leaves=66 cases=(\d+) draws=(\d+) checks=(\d+) errors=(\d+) first=(\d+)$",res.stdout,re.M)
        if not line or int(line[1]) != 66*64*3 or not int(line[2]) or not int(line[3]) or int(line[4]):
            raise RuntimeError("SH-4 comparison failed: "+str(out/"result.log"))
        print(line[0].decode())
    except sp.CalledProcessError as error:
        print(error.stderr.decode(errors="replace"))
        raise


if __name__ == "__main__":
    main()
