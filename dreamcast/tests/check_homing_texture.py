"""Reproduce C547's out-of-dimensions samples from actual upload tables/pages."""
import argparse, re, struct, subprocess as sp, sys, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/"dreamcast/graphics/tools"))
from cook_homing import cook, records
from cook_duel_panels import twiddled
from monster_inventory import Iso, words
from rh2_surface import indexed_uploads, storage_order

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("disc",type=Path); p.add_argument("generated",type=Path)
    args=p.parse_args(); checked=records(args.disc); payload=cook(args.disc)
    with args.disc.open("rb") as f:
        disc=Iso(f); raw=disc.read(*disc.find("DATA/TEXEFF.MRG"))
    members=[]; at=0
    for i in range(16):
        size,=words(raw,at+8,1); members.append(raw[at:at+size]); at+=size
    assert all(checked[i]==members[i] for i in checked)
    with tempfile.TemporaryDirectory() as tmp:
        out=Path(tmp); decl=[]
        for i,m in enumerate(members):
            pos,length=words(m,16,2)
            decl.append(f"static _Alignas(16) u8 head{i}[]={{"+",".join(map(str,m[:pos+length]))+"};")
        decl.append("static u8 *const headers[]={"+",".join(f"head{i}" for i in range(16))+"};")
        (out/"homing_tables.inc").write_text("\n".join(decl))
        cc="sh-elf-gcc"; exe=out/"transfer.elf"
        flags=["-ml","-m4-single","-std=gnu17","-Os","-g","-ffreestanding","-ffunction-sections","-fdata-sections","-fno-strict-aliasing","-DDOTR_DREAMCAST","-DDOTR_DREAMCAST_GAME","-Iinclude","-Isrc","-I"+str(args.generated.resolve()),"-I"+tmp]
        sp.run([cc,*flags,"dreamcast/tests/homing_texture_layout.c","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections","-lc","-lgcc","-o",exe],cwd=root,check=True)
        msg=sp.check_output(["sh-elf-gdb","-nx","-q","-batch",exe,"-ex","set endian little","-ex","target sim","-ex","load","-ex","break *main","-ex","break *layout_done","-ex","run","-ex","set $r15=0x700000","-ex","continue","-ex",'printf "checks=%u errors=%u first=%u\\n",checks,errors,first'],stderr=sp.STDOUT,text=True)
        found=re.search(r"^checks=[1-9]\d* errors=0 first=0$",msg,re.M)
        if not found: raise ValueError(msg)
    # Decode rows >=128 from their physical page, not logical sheet coordinates
    # passed to cook(). Use the upload stream and sheet 13's own GS CLUT.
    image,linear=indexed_uploads(members[15],256,256)
    assert not linear
    palette,=words(members[13],24,1)
    order=storage_order(128,64); samples=0
    for n in (2,3,6,7):
        for y in range(32):
            for x in range(32):
                col=n//4*20+min(x,19); row=(n%4-2)*32+y
                j=image[order[twiddled(col,row,64)]]
                slot=(j&~24)|((j&8)<<1)|((j&16)>>1)
                c,=struct.unpack_from("<H",members[13],palette+96+2*slot)
                expected=(c&0x83e0)|(c&31)<<10|(c>>10&31)
                word,=struct.unpack_from("<H",payload,12288+n*2048+2*twiddled(x,y,32))
                assert word==expected; samples+=1
    # Exhaust every binary four-texel neighborhood and every 4-bit filter
    # phase, including the four one-weight corners that round down to zero.
    shader=(root/"dreamcast/graphics/practice_homing.c").read_text()
    table=shader.split("shift[HIT_TAPS][2]={",1)[1].split("};",1)[0]
    taps=[tuple(map(int,t)) for t in re.findall(r"\{(-?\d+),(-?\d+)\}",table)]
    assert len(taps)==8
    for bits in range(16):
        a,b,c,d=[128*((bits>>k)&1) for k in range(4)]
        for y in range(16):
            for x in range(16):
                upper=(a*(16-x)+b*x)//16
                lower=(c*(16-x)+d*x)//16
                alpha=(upper*(16-y)+lower*y)//16
                masked=any(bits & (1<<(((x+8+dx)//16)+2*((y+8+dy)//16))) for dx,dy in taps)
                assert masked==(alpha>0),(bits,x,y)
    print(found[0],f"adjacent-page samples={samples} hit-coverage phases=4096")
if __name__=="__main__":main()
