"""Check actual SH-4 event submissions against the original castle table."""
import argparse
from itertools import chain
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT / "dreamcast"))
from effect_entries import image_reader


def check(build, elf, cc):
    span = image_reader(elf.read_bytes())
    rows = list(struct.iter_unpack("<hhII",span(0x2cf750,37*12)))
    assert all(b >= 0 for _,b,_,_ in rows[:-1]) and rows[-1][1] < 0
    _, y, _, w = struct.unpack("<4I",span(0x292470,16))
    out = Path(tempfile.mkdtemp(prefix="castle-", dir=build.parent))
    src = build/"src/battle"
    subprocess.run([cc,"-ml","-m4-single","-std=gnu17","-O0","-ffreestanding","-DDOTR_DREAMCAST",
        "-DDOTR_DREAMCAST_GAME","-DDOTR_DC_LEGACY_SCREEN_TEST","-ffunction-sections",
        "-I"+str(ROOT/"include"),"-I"+str(ROOT/"src"),ROOT/"dreamcast/tests/castle_event.c",
        ROOT/"src/battle/szevent.c",src/"szmodel.o",build/"resident_data.o","-nostdlib",
        "-Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=SzModel_DrawWithOutCalc_Pipe",
        "-lc","-lgcc","-o","test.elf"],cwd=out,check=True)
    commands = ["set endian little","target sim","load","break *main","break *castle_done",
        "run","set $r15=0xf0000","continue","dump binary memory draws.bin &draws (char*)&draws+32*(int)count",
        "dump binary memory ends.bin &ends (char*)&ends+20","printf \"failures=%d\\n\", (int)failures"]
    with (out/"sim.log").open("w") as log:
        subprocess.run([str(cc).removesuffix("gcc")+"gdb","-nx","-q","-batch","test.elf",
            *chain.from_iterable(("-ex",c) for c in commands)],cwd=out,check=True,
            stdout=log,stderr=subprocess.STDOUT)
    log = (out/"sim.log").read_text()
    assert " in castle_done ()" in log and "failures=0" in log, out
    expect, ends, counts = [], [], []
    for case in range(5):
        start = len(expect)
        for first,second,x,z in (rows[:-1] if case!=3 else [(-1,i,0,0) for i in range(40)]):
            for index in (first,second):
                if index<0 or case in (2,4) or (case==1 and index%5 in (1,2,3)):
                    continue
                p = 0x1000 + (len(expect)-start)*16
                expect.append((case,p,34+index,int(case!=3),*( (x,y,z,w) if case!=3 else (0,)*4 )))
        counts.append(len(expect)-start)
        ends.append(0x1000+16*counts[-1])
    got = list(struct.iter_unpack("<8I",(out/"draws.bin").read_bytes()))
    assert got==expect, (out,len(got),len(expect),next(((i,g,e) for i,(g,e) in enumerate(zip(got,expect)) if g!=e),None))
    assert list(struct.unpack("<5I",(out/"ends.bin").read_bytes()))==ends
    print(f"PASS: {counts} model submissions; all IDs, positions, order and packet returns match ({out})")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for arg in ("build","elf","cc"): parser.add_argument(arg,type=Path)
    args=parser.parse_args()
    check(args.build.resolve(),args.elf.resolve(),args.cc.resolve())
