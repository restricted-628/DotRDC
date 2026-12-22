"""Replay both complete seal managers against their reference SH-4 builds."""
import argparse
import os
from pathlib import Path
from pvr_sources import overlay_dir
import re
import shutil
import subprocess as sp
import tempfile
import json
from concurrent.futures import ThreadPoolExecutor

ROOT=Path(__file__).resolve().parents[2]
def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("build",type=Path,help="generated entries, effect_tables.o and compiler report")
    d=cli.parse_args().build.resolve(strict=True)
    os.chdir(ROOT)
    out=Path(tempfile.mkdtemp(prefix="seals-",dir=d.parent))
    print(out,flush=True)
    cc=shutil.which("sh-elf-gcc")
    prefix=cc.removesuffix("gcc")
    report=json.loads((d/"report.json").read_bytes())
    if sp.check_output([cc,"--version"],text=True).splitlines()[0]!=report["compiler"]:
        raise ValueError("compiler mismatch")
    sdk=Path(os.environ["KOS_BASE"])
    flags=[*report["flags"],"-DDOTR_DREAMCAST_GAME","-ffp-contract=off","-I"+str(d)]
    def compile_member(task):
        n,v=task
        name=v+"_"+n
        defs=["-DDOTR_"+n.upper()+"_NATIVE"] if v=="native" else []
        sp.run([cc,*flags,"-DDOTR_DREAMCAST_MODULE",*defs,"-Ddotr_play_"+n+"="+name,
                "-c",d/"entries"/(n+".c"),"-o",out/(name+".o")],check=True)
        obj=out/(name+".root.o")
        sp.run([prefix+"ld","-EL","-r","--gc-sections","-u","_"+name,out/(name+".o"),"-o",obj],check=True)
        if defs:
            syms=set(sp.check_output([prefix+"nm","-u",obj],text=True).split())
            if "_dotr_practice_seal_quad" not in syms or any(s.startswith(("_ExAssign","_ExSort","_ExGetMyOT","_LkAssignUV","_LkInitTex")) for s in syms):
                raise ValueError((name,syms))
        return obj
    with ThreadPoolExecutor(max_workers=4) as pool:
        objs=list(pool.map(compile_member,[(n,v) for n in ("c518","c533") for v in ("original","native")]))
    objs.append(d/"effect_tables.o")
    flags += ["-Os","-fno-keep-static-functions","-D_arch_dreamcast","-DDOTR_DREAMCAST_PRACTICE_SEALS",
              *["-I"+str(path) for path in (sdk/"include",sdk/"kernel/arch/dreamcast/include",
                sdk/"addons/include",overlay_dir(sdk),"dreamcast/graphics","dreamcast/storage",
                "dreamcast/math")]]
    for src in ("src/effect_lib/lk.c","dreamcast/graphics/practice_seal.c","dreamcast/tests/overlay_sim_assert.c","dreamcast/tests/seal_members.c"):
        obj=out/(Path(src).stem+".o")
        defs=["-DLkChange2D=unused_change","-DLkInitTex2=unused_tex"] if "lk.c" in src else []
        sp.run([cc,*flags,*defs,"-g","-c",src,"-o",obj],check=True);objs.append(obj)
    elf=out/"compare.elf"
    sp.run([cc,"-ml","-m4-single","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
            *objs,"-lm","-lc","-lgcc","-o",elf],check=True)
    steps=["set endian little","target sim","load","break *main","break *seal_done","run",
           "set $r15=0x700000","continue",'printf "frames=%u quads=%u mats=%x peak=%u errors=%u first=%u\\n",frames,quads,visited,peak,errors,first']
    result=sp.run([prefix+"gdb","-nx","-q","-batch",elf,*[v for s in steps for v in ("-ex",s)]],
                  stdout=sp.PIPE,stderr=sp.STDOUT,check=True)
    (out/"result.log").write_bytes(result.stdout)
    match=re.search(rb"^frames=390 quads=[1-9]\d* mats=3fffff peak=[1-9]\d* errors=0 first=0$",result.stdout,re.M)
    if not match: raise RuntimeError(str(out/"result.log"))
    print(match[0].decode())
    objects=[]
    for src in ("dreamcast/graphics/duel_window_media.c","dreamcast/tests/seal_palette.c"):
        obj=out/(Path(src).stem+".o")
        sp.run([cc,*flags,"-DDOTR_DREAMCAST_PRACTICE_HOMING","-g","-c",src,"-o",obj],check=True)
        objects.append(obj)
    elf=out/"palette.elf"
    sp.run([cc,"-ml","-m4-single","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
            *objects,"-lc","-lgcc","-o",elf],check=True)
    steps[4]="break *seal_palette_done"
    steps[-1]='printf "palette checks=%u errors=%u\\n",checks,errors'
    result=sp.run([prefix+"gdb","-nx","-q","-batch",elf,*[v for s in steps for v in ("-ex",s)]],
                  stdout=sp.PIPE,stderr=sp.STDOUT,check=True)
    (out/"palette.log").write_bytes(result.stdout)
    match=re.search(rb"^palette checks=[1-9]\d* errors=0$",result.stdout,re.M)
    if not match: raise RuntimeError(str(out/"palette.log"))
    print(match[0].decode())
if __name__=="__main__":main()
