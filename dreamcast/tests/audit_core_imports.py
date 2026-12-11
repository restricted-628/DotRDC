"""Recompile non-overlay game logic with a recorded profile and list candidate imports.

An object import is a lead, not proof that main reaches it or that the
implementation is a Sony provider. Inline MMIO and data layout require a
separate source audit. No old objects, fixed members or disc images are used.
"""
import argparse
import concurrent.futures
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from core_sources import PS2_BOOT_SOURCES, PS2_DEVICE_SOURCES, PS2_LIBC_SOURCES, PS2_VU_SOURCES, ps2_movie_sources
from resident_names import emit

DIRS = "core game system ai duel rules battle campaign tutorial sound".split()
POSSIBLE = re.compile(r"(?:sce(?:Sif|Cd|Dma|Gs|Vpu|Vu|Ipu|Mc|Sd|Pad)|RhFile_LoadIop|SDRPC_|SDFS_.*EE|RhBase_.*(?:Gs|Vif)|RhText_BindAddress|SzGame_ClearGsMem|ExSortPrim|ExGetMyOT)")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("report", type=Path)
    p.add_argument("--cc", default="sh-elf-gcc")
    p.add_argument("--all-core", action="store_true", help="include renderer, shared effects and SDK; account for excluded PS2 providers")
    args = p.parse_args()
    cc = shutil.which(args.cc)
    profile = json.loads(args.report.read_text())
    if not cc or subprocess.check_output([cc, "--version"], text=True).splitlines()[0] != profile["compiler"]:
        p.error("select the compiler from the report")
    flags = {u["source"]:u["flags"] for u in profile["units"] if "flags" in u}
    subjects = sorted(str(f.relative_to(ROOT)) for d in DIRS for f in (ROOT/"src"/d).glob("*.c")
                      if f.relative_to(ROOT) not in PS2_BOOT_SOURCES)
    if args.all_core:
        all_core = {f.relative_to(ROOT) for f in (ROOT/"src").rglob("*.c")
                    if f.relative_to(ROOT).parts[1] != "mod"}
        excluded = all_core & (PS2_BOOT_SOURCES | PS2_DEVICE_SOURCES | PS2_LIBC_SOURCES | PS2_VU_SOURCES | ps2_movie_sources(all_core))
        subjects = sorted(str(p) for p in all_core-excluded)
    missing = set(subjects)-flags.keys()
    if missing: p.error("missing profile for "+", ".join(sorted(missing)))
    dest = ROOT/"build/dreamcast"
    dest.mkdir(parents=True,exist_ok=True)
    out=Path(tempfile.mkdtemp(prefix="core-imports-",dir=dest))
    if args.all_core:
        (out/"excluded.json").write_text(json.dumps(sorted(map(str,excluded)),indent=2)+"\n")
        print(f"{len(all_core)} non-overlay src C files; {len(excluded)} excluded PS2 providers",flush=True)
    emit(ROOT, out/"dotr_resident_aliases.generated.h")
    print(out,flush=True)
    nm = cc.removesuffix("gcc")+"nm"
    def compile_one(src):
        obj=out / (src.replace("/","-")+".o")
        cmd=[cc, "-I"+str(out), *flags[src], "-I"+str(args.report.resolve().parent), "-c", src, "-o", str(obj)]
        proc=subprocess.run(cmd,cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        if proc.returncode:
            obj.with_suffix(".log").write_text(proc.stdout)
            return {"source":src,"compiled":False}
        syms=subprocess.check_output([nm,"-u",obj],text=True).splitlines()
        imports=[s.split()[-1].removeprefix("_") for s in syms if s.strip()]
        return {"source":src,"compiled":True,"inspect":[s for s in imports if POSSIBLE.match(s)]}
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows=list(pool.map(compile_one,subjects))
    (out/"units.json").write_text(json.dumps(rows,indent=2)+"\n")
    for r in rows:
        if not r["compiled"]: print("compile failed:",r["source"])
        elif r["inspect"]: print(r["source"],", ".join(r["inspect"]))
    count=sum(r["compiled"] for r in rows)
    print(f"{count}/{len(rows)} audited units compiled; {sum(bool(r.get('inspect')) for r in rows)} with candidate imports")
    return int(count!=len(rows))

if __name__=="__main__": raise SystemExit(main())
