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
# Check both ends: a caller can still use an intermediate writer without
# importing any device APIs, and a writer can construct packets inline.
PACKETS = re.compile(
    r"RhBase_SetZBufferMode|ExZBufferMode|ExFlushTexture|"
    r"RhText_SetTextureFlush|SzText_(?:DoRequest_Pipe|Load_Pipe|GetClutGsAddr)|"
    r"SzModel_(?:Draw|DrawWithOutCalc|LoadTexture|LoadTexAnim)_Pipe|"
    r"ShFace_Draw_Pipe|TkCamp_Draw_Pipe|sceVif1Pk\w+"
)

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
        syms=subprocess.check_output([nm,"-g",obj],text=True).splitlines()
        inspect, consumers, writers = [], [], []
        for line in syms:
            if not line.strip(): continue
            kind, name = line.split()[-2:]
            name = name.removeprefix("_")
            if kind in ("U", "w", "v"):
                if POSSIBLE.match(name): inspect.append(name)
                if PACKETS.fullmatch(name): consumers.append(name)
            elif kind in ("T", "W") and PACKETS.fullmatch(name):
                writers.append(name)
        return {"source":src,"compiled":True,"inspect":inspect,
                "packet_imports":consumers,"packet_definitions":writers}
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows=list(pool.map(compile_one,subjects))
    (out/"units.json").write_text(json.dumps(rows,indent=2)+"\n")
    for r in rows:
        if not r["compiled"]: print("compile failed:",r["source"])
        elif r["inspect"]: print(r["source"],", ".join(r["inspect"]))
    count=sum(r["compiled"] for r in rows)
    print(f"{count}/{len(rows)} audited units compiled; {sum(bool(r.get('inspect')) for r in rows)} with candidate imports")
    packet_rows = [r for r in rows if r.get("packet_imports") or r.get("packet_definitions")]
    additional = [r["source"] for r in packet_rows if not r["inspect"]]
    candidates = sum(bool(r.get("inspect")) for r in rows) + len(additional)
    print(f"{len(packet_rows)} with packet imports or definitions; {len(additional)} additional; "
          f"{candidates} distinct candidates")
    for src in additional: print("packet-only:",src)
    return int(count!=len(rows))

if __name__=="__main__": raise SystemExit(main())
