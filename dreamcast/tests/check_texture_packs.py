"""Verify real merged RH2 archives from the owner's extracted NTSC-U DATA directory."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"dreamcast"))
from effect_entries import image_reader

def check(build,elf,archives,cc):
    span=image_reader(elf.read_bytes())
    ids=struct.unpack("<223H",span(0x2ce9fc,446))
    assert len(set(ids))==223
    bounds=struct.unpack("<4I",span(0x293cc0,16))
    specs=[("PICTURE",0x10,1,0x4800),("PICMINI",2,2,0x1000),("PICPACK",1,1,0),
           ("TEXSYS",3,3,0),("TEXEFF",4,4,0),("TEXANM",5,7,0),("TEXEVE",6,8,0),
           *(("TEXETC",i,9,0) for i in (7,8,9))]
    out=Path(tempfile.mkdtemp(prefix="packed-rh2-",dir=build.parent))
    print(out,flush=True)
    asm=[".data"]; packs=[]; checked=0; submitted=0
    for seq,(name,mode,category,stride) in enumerate(specs):
        data=(archives/(name+".MRG")).read_bytes()
        if name=="TEXETC": data=data[bounds[mode-7]:bounds[mode-6]]
        pos=0; rows=[]
        while data[pos:pos+4]==b"RH2\0":
            size,base,desc=struct.unpack_from("<III",data,pos+8)
            n,=struct.unpack_from("<I",data,pos+88)
            step=stride or size
            assert base==0 and 96<=size<=step<=len(data)-pos and 96<=desc<=size and n<=(size-desc)//48
            offsets=[struct.unpack_from("<I",data,pos+desc+48*j+4)[0] for j in range(n)]
            assert all(t<size for t in offsets)
            rows.append((pos,desc,offsets)); pos+=step
        assert rows and 0<=len(data)-pos<2048,(name,pos,len(data))
        checked+=len(rows)
        if name=="PICPACK":
            assert len(rows)==len(ids)
            start,end=0,len(rows)
        else:
            start=100 if name=="PICTURE" else 0
            end=min(start+2,len(rows))
        begin=rows[start][0]
        limit=rows[end][0] if end<len(rows) else len(data)
        # Originals remain untouched. Only ignored local build inputs enter this witness.
        (out/f"p{seq}.bin").write_bytes(data[begin:limit])
        asm.extend((".balign 16",f"p{seq}:",f'.incbin "p{seq}.bin"'))
        records=[]
        for i,(off,desc,offsets) in enumerate(rows[start:end]):
            ident=ids[i] if mode==1 else start+i
            label=f"o{seq}_{i}"
            asm.extend((".balign 4",label+":",".long "+",".join(map(str,offsets))))
            records.append(f".long {ident},{off-begin},{desc},{len(offsets)},{label}")
        asm.extend([f"m{seq}:",*records])
        packs.append(f".long p{seq},{limit-begin},{mode},{category},{end-start},m{seq}")
        submitted+=end-start
    asm.extend([".global _packs","_packs:",*packs,".global _packs_end","_packs_end:"])
    subprocess.run([cc,"-ml","-m4-single","-x","assembler","-c","-","-o","inputs.o"],
                   input="\n".join(asm)+"\n",text=True,cwd=out,check=True)
    subprocess.run([cc,"-ml","-m4-single","-std=gnu17","-O0","-ffreestanding","-DDOTR_DREAMCAST",
        "-DDOTR_DREAMCAST_GAME","-I"+str(ROOT/"include"),ROOT/"dreamcast/tests/texture_pack.c","inputs.o",
        build/"src/system/sztext.o",build/"src/render/rhtext.o",build/"src/render/rhmem.o",
        build/"resident_data.o","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
        "-lc","-lgcc","-o","test.elf"],cwd=out,check=True)
    cmds=["set endian little","target sim","sim set-memory-size 24","load","break *main","break *pack_done",
          "run","set $r15=0xf00000","continue",
          'printf "cases=%u members=%u rejected=%u failures=%u\\n",(unsigned)cases,(unsigned)members,(unsigned)rejected,(unsigned)failures']
    with (out/"sim.log").open("w") as log:
        subprocess.run([str(cc).removesuffix("gcc")+"gdb","-nx","-q","-batch","test.elf",
                        *(x for c in cmds for x in ("-ex",c))],cwd=out,stdout=log,stderr=subprocess.STDOUT,check=True)
    log=(out/"sim.log").read_text()
    assert " in pack_done ()" in log and f"cases={len(specs)} members={submitted} rejected=4 failures=0" in log, out
    print(f"PASS: {checked} authored members checked; {submitted} members through SH-4 registry and real relocator")

if __name__=="__main__":
    check(*(Path(a).resolve() for a in sys.argv[1:]))
