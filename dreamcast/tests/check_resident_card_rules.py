"""Execute the port's fusion and equip lookups; compare with original table data."""
import itertools
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/"dreamcast"))
from effect_entries import image_reader

def check(build, elf, cc):
    span = image_reader(elf.read_bytes())
    out = Path(tempfile.mkdtemp(prefix="card-rules-",dir=build.parent))
    flags = ["-ml","-m4-single","-std=gnu17","-O0","-ffreestanding","-ffunction-sections",
             "-fdata-sections","-DDOTR_DREAMCAST","-DDOTR_DREAMCAST_GAME","-I"+str(root/"include")]
    subprocess.run([cc,*flags,root/"dreamcast/tests/resident_card_rules.c",build/"resident_data.o",
                    build/"src/rules/ta_enchant.o",build/"src/game/shanime.o","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
                    "-lc","-lgcc","-o","test.elf"],cwd=out,check=True)
    commands = ["set endian little","target sim","load","break *main","break *card_rules_result",
                "run","set $r15=0xf0000","continue",
                "dump binary memory equip.bin &equip_results (char*)&equip_results+683*32",
                "dump binary memory fusion.bin &fusion_results (char*)&fusion_results+5*16",
                "dump binary memory effects.bin &effects (char*)&effects+49*16",
                "dump binary memory portraits.bin &portrait (char*)&portrait+8*(int)used"]
    with (out/"sim.log").open("w") as log:
        subprocess.run([str(cc).removesuffix("gcc")+"gdb","-nx","-q","-batch","test.elf",
                        *itertools.chain.from_iterable(("-ex",c) for c in commands)],
                       cwd=out,stdout=log,stderr=subprocess.STDOUT,check=True)
    assert " in card_rules_result ()" in (out/"sim.log").read_text(),out
    results = list(struct.iter_unpack("<4i",(out/"effects.bin").read_bytes()))
    for i, result in enumerate(results):
        kind = span(0x29d4e0+i,1)[0]
        value, = struct.unpack("<H",span(0x29d512+2*i,2))
        assert result==(kind, value if kind==0 else 1000 if kind in (1,4) else 0,
                        -1 if kind in (2,3) or (kind==4 and value==9) else 1,
                        int(kind==0)), (i,result)
    expect = bytearray()
    for head, in struct.iter_unpack("<I",span(0x29d488,22*4)):
        rect,pat,rec,count=struct.unpack("<4I",span(head,16))
        expect.extend(span(rect,pat-rect))
        def record(link):
            assert link<(head-rec)//8
            return span(rec+8*link,8)
        def follow(link,steps):
            for _ in range(steps):
                nxt=record(link)[0]
                if nxt in (0,255): break
                link=nxt
            return record(link)
        for i in range(count):
            pattern=span(pat+8*i,8)
            expect.extend(pattern)
            for step in range(pattern[0]):
                fix=follow(pattern[1],step)
                expect.extend(fix)
                if fix[1]&0x80:
                    for frame in range(int.from_bytes(fix[4:6],"little")):
                        expect.extend(follow(fix[6],frame))
    assert (out/"portraits.bin").read_bytes()==expect,out
    print(f"PASS: {len(expect)//8} portrait results across 22 sets; 49 equip effect records")
    equip = (out/"equip.bin").read_bytes()
    for i in range(683):
        flags = span(0x29d580+i*7,7)
        ids = [0x2f0+j for j in range(49) if flags[j//8] & (1<<(j%8))
               and 0x2f0+j not in (0x315,0x30c,0x31c)][:12]
        assert struct.unpack_from("<16H",equip,i*32) == (
            flags[6]>>1 & 1,len(ids),0xa55a,*ids,*([0xffff]*(12-len(ids))),0xa55a), i
    words = struct.unpack("<26540I",span(0x29e830,26540*4))
    answers = {}
    for word in words:
        answers.setdefault(word & 0xfffff,word>>20 & 1023)  # first match wins
    assert 0xfffff not in answers
    fusion = (out/"fusion.bin").read_bytes()
    for i, key in enumerate([words[j]&0xfffff for j in (0,1,0x33d6,0x67ab)]+[0xfffff]):
        a, b = key & 1023, key >> 10
        expected = answers.get(max(a,b) | min(a,b)<<10,999)
        assert struct.unpack_from("<4I",fusion,i*16) == (a,b,expected,expected), i
    print(f"{out}: 683 equip lists and toon flags, 10 fusion lookups match")

if __name__ == "__main__":
    check(*(Path(a).resolve() for a in sys.argv[1:]))
