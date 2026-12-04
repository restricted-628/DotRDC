"""Execute three real SH-4 walk schedulers using their own recovered event lists."""
from pathlib import Path
import csv
import hashlib
import re
import struct
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
build,modules,cc=Path(sys.argv[1]).resolve(),Path(sys.argv[2]),sys.argv[3]
out=Path(tempfile.mkdtemp(prefix="walk-events-",dir=build.parent))
print(out,flush=True)
flags=["-ml","-m4-single","-Wa,--isa=sh4"]
with (root/"config/modules.tsv").open() as f:
    hashes={r["name"]:r["sha1"] for r in csv.DictReader(f,delimiter="\t")}
# These independent retail operands cover distinct, repeated and mirrored
# slot assignments. Numeric frame values are read only from owned inputs.
for owner,offsets in (("b245",[0x6300,0x62e8]),("b078",[0x67b8]*4),
                      ("b508",[0x67e0,0x67d0,0x67d0,0x67e0])):
    raw=(modules/(owner+".mwo")).read_bytes()
    assert hashlib.sha1(raw).hexdigest()==hashes[owner]
    names=[];lists=[]
    for off in offsets:
        names.append(f"D_{0x1e00000+off:08X}_{owner}")
        frames=[]
        while (v:=struct.unpack_from("<h",raw,off)[0])>0:
            frames.append(v); off+=2
        assert v==0 and len(frames)==len(set(frames)) and frames
        lists.append(frames)
    masks=[sum(1<<i for i,lst in enumerate(lists) if f in lst)
           for f in range(max(map(max,lists))+2)]
    sym="_func_01E010E0_"+owner
    (out/"events.h").write_text(f'#define ENTRY_SYMBOL "{sym}"\n#define NSLOTS {len(names)}\n'
        +''.join(f"extern s16 {name}[];\n" for name in sorted(set(names)))+
        "static s16 *const slots[]={"+",".join(names)+"};\n"+
        "static const u8 masks[]={"+",".join(map(str,masks))+"};\n")
    def run(args,**kw):
        return subprocess.run(args,cwd=out,check=True,**kw)
    run([cc.removesuffix("gcc")+"objcopy","--globalize-symbol="+sym,
         build/f"src/mod/{owner}.o",owner+".o"])
    run([cc,*flags,"-std=gnu17","-ffreestanding","-fno-strict-aliasing","-DDOTR_DREAMCAST",
         "-I"+str(root/"include"),"-I"+str(out),root/"dreamcast/tests/walk_events.c",owner+".o",
         build/"effect_tables.o",build/"src/effect_lib/shfx.o",build/"src/sdk/dreamcast/game_runtime.o",
         "-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections","-lc","-lgcc","-o",owner+".elf"])
    with (out/(owner+".log")).open("w") as log:
        run([cc.removesuffix("gcc")+"gdb","-nx","-q","-batch",owner+".elf","-ex","set endian little",
             "-ex","target sim","-ex","load","-ex","break *main","-ex","break *walk_result",
             "-ex","run","-ex","set $r15=0xf0000","-ex","continue","-ex",
             'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures'],
            stdout=log,stderr=subprocess.STDOUT)
    result=re.search(r"^checks=(\d+) failures=0$",(out/(owner+".log")).read_text(),re.M)
    assert result and int(result[1])>=21*len(masks),owner
    print(owner, result[0], flush=True)
