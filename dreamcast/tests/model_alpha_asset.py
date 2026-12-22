"""Extract one real translucent RH0 block and independently decode its strips."""
from pathlib import Path
import struct
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from disc_map import Iso
from effect_entries import image_reader

def inspect_archive(merged,word):
    streams=uploads=references=0; highest=0
    for group in range(39):
        begin=word(0x292a50+group*4); end=word(0x292a54+group*4)
        offsets=word(0x292e80+group*4);count=word(0x292de0+group*4)
        cuts=[begin+word(offsets+j*4) for j in range(count)]+[end]
        for start,stop in zip(cuts,cuts[1:]):
            m=memoryview(merged)[start:stop]
            assert m[:4]==b'RH0\0'
            at,n=struct.unpack_from('<II',m,0x28)
            if not n:continue
            streams+=1; end_stream=at+n
            assert end_stream<=len(m)
            while at<end_stream:
                cmd,ptr,_,mode=struct.unpack_from('<4I',m,at)
                if cmd>>28==3:
                    if mode:
                        slot=mode&1023
                        assert slot<=252
                        highest=max(highest,slot);uploads+=1
                    else:
                        base,length=struct.unpack_from('<II',m,0x30)
                        assert ptr>>28==5 and (ptr&0xfffffff)+(cmd&65535)*16<=length
                        assert base+length<=len(m)
                        references+=1
                    at+=16
                else:
                    at+={0x10000008:144,0x10000003:64,0x10000000:16}[cmd]
            assert at==end_stream
    print(f"{streams} alpha streams; {uploads} matrix uploads, highest quadword base {highest}; "
          f"{references} bounded static references")

def emit(elf,disc,out):
    span=image_reader(elf.read_bytes())
    u=lambda a:struct.unpack("<I",span(a,4))[0]
    with disc.open("rb") as f:
        iso=Iso(f)
        assert iso.read(*iso.find("SLUS_205.15"))==elf.read_bytes()
        merged=iso.read(*iso.find("DATA/MODEL.MRG"))
        inspect_archive(merged,u)
        group=u(0x292a50); table=u(0x292e80)
        start=group+u(table+3*4); end=group+u(table+4*4)
        model=merged[start:end]
    assert model[:4]==b'RH0\0' and len(model)==end-start
    at,n=struct.unpack_from("<II",model,0x28)
    static,size=struct.unpack_from("<II",model,0x30)
    assert n==0xf0 and at+n<=len(model) and static+size<=len(model)
    q,ptr,_,mode=struct.unpack_from("<4I",model,at+n-16)
    assert ptr==0x50000000 and q==0x30000000+size//16 and not mode
    pos=static; triangles=[]
    while pos<static+size:
        _,count,_,fmt,matrix,_=struct.unpack_from("<6I",model,pos)
        assert not fmt&0x8000 and matrix==4
        vs=[];pos+=24
        for i in range(count&0x7fff):
            _,_,x,y,z=struct.unpack_from("<2h8x3h",model,pos);pos+=18
            v=(int((x/32+1032)*16)|(int((y/32+1033)*16)<<16),
               int(z/32+1024))
            if i<3:vs.append(v)
            else:vs[i%3]=v
            if i>=2:triangles.append(tuple(k for point in vs for k in point))
        pos=(pos+3)&~3
        if count&0x8000:pos+=4
        while pos<static+size and model[pos:pos+4]==bytes(4):pos+=4
    assert pos==static+size and 0<len(triangles)<64
    (out/"model.bin").write_bytes(model)
    (out/"model.S").write_text('.data\n.balign 16\n.global _alpha_rh0\n_alpha_rh0:\n.incbin "'+str(out/"model.bin")+'"\n')
    (out/"alpha_oracle.h").write_text('static const unsigned triangles[][6]={\n'+
        ',\n'.join('{'+','.join(hex(x)+'u' for x in t)+'}' for t in triangles)+'};\n')
    print(f"RH0 {start:#x}: {len(triangles)} translucent triangles")

if __name__=='__main__':emit(*map(Path,sys.argv[1:]))
