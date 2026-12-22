"""Link a compile_c object set and the complete native effect catalogue, relocatably."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from core_sources import verify_core_providers
from effect_catalog import emit

ROOT = Path(__file__).resolve().parents[1]


def link(build, cc, with_runtime):
    report = json.loads((build / "report.json").read_text())
    verify_core_providers(report)
    rows = [u for u in report["units"] if u["state"] == "object"]
    run = lambda cmd: subprocess.check_output(cmd, text=True, cwd=ROOT)
    if run([cc, "--version"]).splitlines()[0] != report["compiler"]:
        raise ValueError("use the SH-4 toolchain from this compilation")
    tool = lambda name: str(Path(cc).with_name(Path(cc).name.removesuffix("gcc") + name))
    out = Path(tempfile.mkdtemp(prefix="partial-", dir=build))
    catalog = out / "catalog.c"
    emit(build / "entries/inventory.json", catalog)
    run([cc, *report["flags"], "-DDOTR_DREAMCAST_GAME", "-c", catalog, "-o", out/"catalog.o"])
    objs = [build / Path(u["source"]).with_suffix(".o") for u in rows]
    if report.get("disc_map"):
        objs.append(build / report["disc_map"])
    for name in ("screen_data","resident_data","kos_hsync","kos_display","kos_boot_services","kos_pad","kos_sfx","kos_voice"):
        if report.get(name):
            objs.append(build / report[name])
    if report.get("kos_disc"):
        objs.append(build / report["kos_disc"])
    objs.extend(build / obj for obj in (report.get("native_scene") or {}).get("objects", []))
    music=report.get("adx_bgm")
    if music:
        objs.append(build/music["object"])
    if report.get("module_tables"):
        objs.append(build / report["module_tables"]["object"])
    run([tool("ld"), "-EL", "-r", "-o", out/"game.partial.o", out/"catalog.o", *objs])
    def undefined(obj):
        return {line.split()[-1] for line in run([tool("nm"), "-u", obj]).splitlines() if line.strip()}
    missing = undefined(out/"game.partial.o")
    imports = collections.Counter()
    for_symbol = {}
    # One nm invocation keeps the complete member-to-import crosswalk cheap.
    for line in run([tool("nm"), "-A", "-u", *objs]).splitlines():
        name, _, symbol = line.rsplit(maxsplit=2)
        if symbol in missing:
            imports[symbol] += 1
            for_symbol.setdefault(symbol, []).append(str(Path(name.rstrip(":")).relative_to(build)))
    result = dict(game_entries_missing=sum(s.startswith("_dotr_play_") for s in missing),
                  other_missing=sum(not s.startswith("_dotr_play_") for s in missing),
                  undefined=sorted(missing), users=for_symbol,
                  most_referenced=imports.most_common(25))
    if music:
        for path,digest in music["archives"].items():
            if hashlib.sha256(Path(path).read_bytes()).hexdigest()!=digest:
                raise ValueError(f"music dependency changed: {path}")
        linked=out/"music.partial.o"
        run([tool("ld"),"-EL","-r","-o",linked,out/"game.partial.o",
             "--start-group",*music["archives"],"--end-group"])
        rest=undefined(linked)
        for prefix in ("_dotr_bgm_","_kosdec_adx_","_kosdec_acx_"):
            if any(s.startswith(prefix) for s in rest):
                raise ValueError(f"unresolved music provider {prefix}")
        result["with_music"]=dict(resolved=sorted(missing-rest),introduced=sorted(rest-missing),
                                  undefined=sorted(rest))
    if with_runtime:
        libs = [run([cc, "-ml", "-m4-single", "-print-file-name=" + n]).strip()
                for n in ("libgcc.a", "libc.a")]
        runtime = out / "runtime.partial.o"
        run([tool("ld"), "-EL", "-r", "-o", runtime, out/"game.partial.o",
             "--start-group", *libs, "--end-group"])
        rest = undefined(runtime)
        result["with_runtime"] = dict(resolved=sorted(missing-rest), introduced=sorted(rest-missing),
                                      undefined=sorted(rest))
    (out/"imports.json").write_text(json.dumps(result, indent=2) + "\n")
    print(f"{out}: {result['game_entries_missing']} named entries and {result['other_missing']} other imports unresolved")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--cc", default="sh-elf-gcc")
    parser.add_argument("--with-runtime", action="store_true",
                        help="also partially link the matching libgcc/newlib archives")
    args = parser.parse_args()
    cc = shutil.which(args.cc)
    if not cc or not Path(cc).name.endswith("gcc"):
        parser.error("supply the original sh-elf-gcc")
    link(args.build.resolve(), cc, args.with_runtime)
