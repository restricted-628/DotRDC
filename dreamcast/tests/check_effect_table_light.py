"""Run the actual b360 light setup from a sectioned retarget build, not a model."""
import csv
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
build, modules, cc = Path(sys.argv[1]).resolve(), Path(sys.argv[2]), sys.argv[3]
out = Path(tempfile.mkdtemp(prefix="effect-light-",dir=build.parent))
print(out,flush=True)
with (root/"config/modules.tsv").open() as f:
    row=next(r for r in csv.DictReader(f,delimiter="\t") if r["name"]=="b360")
b=(modules/"b360.mwo").read_bytes()
assert hashlib.sha1(b).hexdigest()==row["sha1"]
# Independent retail coordinates and operand: verify the LUI/ADDIU in
# LkSetLight, then decode XYZ from each original 16-byte vector.
assert struct.unpack_from("<I",b,0x3d54)[0]==0x3c0201e0
assert struct.unpack_from("<I",b,0x3d5c)[0]==0x24426800
oracle=bytearray()
after=[]
for mode,n in ((0,64),(1,16)):
    state=0x7231+mode
    obj=bytearray([0xa5])*1120
    scale=2.5 if mode else -4.0
    struct.pack_into("<II",obj,0,7+mode,0x80000000 if mode else 0)
    struct.pack_into("<f",obj,12,scale)
    for i in range(4):
        xyz=struct.unpack_from("<3f",b,0x6800+16*i)
        struct.pack_into("<3f",obj,32+16*i,*(scale*v for v in xyz))
    for i in range(n):
        for j in range(3):
            state=(state*6364136223846793005+1) % (1<<64)
            struct.pack_into("<I",obj,96+16*i+4*j,(state>>32)&65535)
    after.append((((state*6364136223846793005+1)%(1<<64))>>32)&0x7fffffff)
    oracle.extend(obj)
oracle.extend(struct.pack("<2I",*after))
(out/"expected.bin").write_bytes(oracle)
(out/"expected.S").write_text('.section .rodata\n.balign 4\n.global _light_expected\n'
    '_light_expected:\n.incbin "expected.bin",0,2240\n.global _next_rand\n'
    '_next_rand:\n.incbin "expected.bin",2240,8\n')
def run(args,**kw):
    return subprocess.run(args,cwd=out,check=True,**kw)
flags=["-ml","-m4-single","-Wa,--isa=sh4"]
run([cc.removesuffix("gcc")+"objcopy","--globalize-symbol=_func_01E03D40_b360",
     build/"src/mod/b360.o","light.o"])
run([cc,*flags,"-std=gnu17","-O0","-ffreestanding","-fno-strict-aliasing","-DDOTR_DREAMCAST",
     "-I"+str(root/"include"),"-c",root/"dreamcast/tests/effect_table_light.c","-o","check.o"])
run([cc,*flags,"-c","expected.S","-o","expected.o"])
run([cc,*flags,"-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections","check.o","light.o",
     build/"effect_tables.o","expected.o",build/"src/effect_lib/lk.o",
     build/"src/sdk/dreamcast/game_runtime.o","-lgcc","-o","check.elf"])
gdb=cc.removesuffix("gcc")+"gdb"
with (out/"run.log").open("w") as log:
    run([gdb,"-nx","-q","-batch","check.elf","-ex","set endian little","-ex","target sim",
         "-ex","load","-ex","break *main","-ex","break *light_result","-ex","run",
         "-ex","set $r15=0xf0000","-ex","continue","-ex",
         'printf "checks=%u failures=%u\\n", *(unsigned int*)&checks, *(unsigned int*)&failures'],
        stdout=log,stderr=subprocess.STDOUT)
assert "checks=2308 failures=0" in (out/"run.log").read_text()
print("b360: 2308 checks passed (two real flag/RNG paths)")
