"""Compare whole C509/C547 manager executions on SH-4, including draw events."""
import argparse
from pathlib import Path
from pvr_sources import overlay_dir
import json, os, re, shutil, subprocess as sp, tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = Path(__file__).resolve().parents[2]

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("entries",type=Path)
    entries=cli.parse_args().entries.resolve(strict=True)
    os.chdir(ROOT)
    out=Path(tempfile.mkdtemp(prefix="homing-members-",dir=entries.parent.parent))
    print(out,flush=True)
    sdk=Path(os.environ["KOS_BASE"])
    cc=shutil.which("sh-elf-gcc")
    prefix=cc.removesuffix("gcc")
    report=json.loads((entries.parent/"report.json").read_bytes())
    if sp.check_output([cc,"--version"],text=True).splitlines()[0]!=report["compiler"]:
        raise ValueError("compiler mismatch")
    flags=[*report["flags"],"-DDOTR_DREAMCAST_GAME","-ffp-contract=off","-I"+str(entries.parent)]
    def run(args): sp.run(args,check=True)
    def member(job):
        card,variant=job
        entry="dotr_play_"+card
        name=variant+"_"+card
        defs=["-DDOTR_"+card.upper()+"_NATIVE"] if variant=="native" else ["-DDOTR_TEST_BILLBOARD_REFERENCE"]
        raw=out/(name+".o")
        run([cc,*flags,"-DDOTR_DREAMCAST_MODULE",*defs,"-D"+entry+"="+name,
             "-c",entries/(card+".c"),"-o",raw])
        root=out/(name+".root.o")
        run([prefix+"ld","-EL","-r","--gc-sections","-u","_"+name,raw,"-o",root])
        if variant=="native":
            syms=set(sp.check_output([prefix+"nm","-u",root],text=True).split())
            banned={"_ExAssignAlpha","_ExAssignTexture","_ExAssignClamp","_ExSortPrim","_ExSetAnchor",
                    "_ExSortAnchor","_LkAssignUVST","_LkAssignUVST3","_LkInitTex2","_ExGetMyOT"}
            if syms & banned or not {"_dotr_practice_homing_quad","_dotr_practice_homing_trail_group"} <= syms:
                raise ValueError((name,syms & banned))
        return root
    with ThreadPoolExecutor(max_workers=4) as pool:
        objs=list(pool.map(member,[(m,v) for m in ("c509","c547") for v in ("original","native")]))
    flags+=["-Os","-fno-keep-static-functions","-D_arch_dreamcast","-I"+str(sdk/"include"),
            "-I"+str(sdk/"kernel/arch/dreamcast/include"),"-I"+str(sdk/"addons/include"),
            "-DNDEBUG","-DDOTR_DREAMCAST_PRACTICE_C523","-Idreamcast/graphics","-Idreamcast/math",
            "-Idreamcast/storage","-I"+str(overlay_dir(sdk)),
            "-isystem",str(sdk/"addons/libsh4zam/upstream/include")]
    for src in ("src/effect_lib/lk.c","src/effect_lib/shfx.c","src/render/ex3d.c",
                "src/render/rhgeom.c","src/sdk/dreamcast/vu0_vectors.c","dreamcast/graphics/practice_homing.c",
                "dreamcast/tests/homing_members.c"):
        o=out/(Path(src).stem+".o")
        controlled="LkInitTex2 LkRotSF LkSetCoordinate LkSetAngleW2S LkVec2Rot RhGeom_GetRotVectorMatrix RhGeom_MulMatrixVector LkMoveHoming RhGeom_GetPointsDistance".split()
        defs=["-D"+k+"=unused_"+k for k in controlled] if src.startswith("src/") else []
        if src.endswith("practice_homing.c"):
            defs=["-Ddotr_practice_homing_quad=packet_quad","-Ddotr_practice_homing_trail_group=packet_group"]
        run([cc,*flags,*defs,"-g","-c",src,"-o",o])
        objs.append(o)
    elf=out/"compare.elf"
    run([cc,"-ml","-m4-single","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",*objs,
         "-lm","-lc","-lgcc","-o",elf])
    proc=sp.run([prefix+"gdb","-nx","-q","-batch",elf,"-ex","set endian little","-ex","target sim",
                 "-ex","load","-ex","break *main","-ex","break *homing_done","-ex","run",
                 "-ex","set $r15=0x700000","-ex","continue","-ex",
                 'printf "cases=%u ticks=%u quads=%u groups=%u materials=%x beyond13=%u bytes=%u frame_errors=%u errors=%u first=%u\\n", cases,ticks,total,groups,materials,beyond_sheet13,peak_bytes,frame_errors,errors,first'],
                stdout=sp.PIPE,stderr=sp.STDOUT,check=True)
    (out/"result.log").write_bytes(proc.stdout)
    line=re.search(rb"^cases=\d+ ticks=\d+ quads=[1-9]\d* groups=[1-9]\d* materials=ff beyond13=\d+ bytes=[1-9]\d* frame_errors=0 errors=0 first=0$",proc.stdout,re.M)
    if not line: raise RuntimeError("comparison failed: "+str(out/"result.log"))
    print(line[0].decode())
if __name__=="__main__": main()
