#!/usr/bin/env python3
"""Pack the original loading cells and proportional NOW LOADING glyphs."""
import argparse,hashlib,json,struct,zlib
from pathlib import Path
from build_pvr_assets import dotr_rh2,twiddle,write_changed
from extract_data import ELF_SHA
from extract_resident import HASHES

def build(repo,disc,out):
    source_sha=hashlib.sha256((repo/'src/game/szgame.c').read_bytes()).hexdigest()
    assert source_sha==HASHES['src/game/szgame.c']
    elf=(repo/'assets/SLUS_205.15').read_bytes()
    assert hashlib.sha256(elf).hexdigest()==ELF_SHA
    ph=struct.unpack_from('<I',elf,28)[0];stride,n=struct.unpack_from('<HH',elf,42)
    segments=[struct.unpack_from('<8I',elf,ph+i*stride) for i in range(n)]
    def read(a,n):
        s=next(s for s in segments if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4])
        return elf[s[1]+a-s[2]:s[1]+a-s[2]+n]
    text=read(0x2be815,12).split(b'\0')[0].decode();assert text=='NOW LOADING'
    raw=(disc/'DATA/TEXSYS.MRG').read_bytes();records=dotr_rh2.records(raw)
    rgba=dotr_rh2.rgba_pixels(raw,records[6],True,True,False)
    width,height=256,64;canvas=bytearray(width*height*4);regions=[]
    def crop(sx,sy,w,h,dx,dy):
        assert sx+w<=records[6].width and sy+h<=records[6].height
        assert dx+w<=width and dy+h<=height
        for y in range(h):
            canvas[((dy+y)*width+dx)*4:((dy+y)*width+dx+w)*4]=rgba[((sy+y)*records[6].width+sx)*4:((sy+y)*records[6].width+sx+w)*4]
        regions.append([sx,sy,w,h,dx,dy])
    for page in range(5):crop((200 if page<3 else 80)+page%3*18,136 if page<3 else 128,18,24,page*18,0)
    x=0
    for c in text:
        if c==' ':x+=11;continue
        texture,_,left,top,right,bottom=struct.unpack('<BB4H',read(0x290b70+(74+ord(c)-65)*10,10))
        assert texture==6
        crop(left,top,right-left,bottom-top,x,32);x+=right-left
    words=[]
    for r,g,b,a in zip(*[iter(canvas)]*4):
        rgb=[(v*31+127)//255 for v in (r,g,b)]
        assert tuple(v*255//31 for v in rgb)==(r,g,b) and a in (0,255)
        words.append(((a==255)<<15)|(rgb[0]<<10)|(rgb[1]<<5)|rgb[2])
    payload=twiddle(words,width,height);assert len(payload)==32768
    write_changed(out/'disc/ASSETS/LOADING.PVR',payload)
    write_changed(out/'generated/loading_assets.h',('#ifndef DOTR_LOADING_ASSETS_H\n#define DOTR_LOADING_ASSETS_H\n'
        f'#define LOADING_BYTES {len(payload)}u\n#define LOADING_CRC 0x{zlib.crc32(payload):08x}u\n'
        f'#define LOADING_TEXT_WIDTH {x}u\n#endif\n').encode())
    (out/'loading-provenance.json').write_text(json.dumps(dict(source_sha256=source_sha,elf_sha256=ELF_SHA,texture_sha256=hashlib.sha256(raw).hexdigest(),record=6,text_address='0x2be815',glyph_table='0x290b70',regions=regions,text_width=x,bytes=len(payload)),indent=2)+'\n')
    dotr_rh2.write_png(out/'loading-atlas.png',width,height,bytes(canvas))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path)
    a=p.parse_args();build(a.repo,a.disc,a.out)
