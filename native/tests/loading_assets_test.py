"""Verify the packed VRAM atlas against the original decoded texture pixels."""
import json,re,struct,sys,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
import dotr_rh2
out,disc=map(Path,sys.argv[1:3])
meta=json.loads((out/'loading-provenance.json').read_text())
raw=(disc/'DATA/TEXSYS.MRG').read_bytes();record=dotr_rh2.records(raw)[6]
source=dotr_rh2.rgba_pixels(raw,record,True,True,False)
payload=(out/'disc/ASSETS/LOADING.PVR').read_bytes()
assert len(payload)==32768
expected_crc=int(re.search(r'LOADING_CRC 0x([0-9a-f]+)',(out/'generated/loading_assets.h').read_text())[1],16)
assert zlib.crc32(payload)==expected_crc
# Decode each 64-square Morton tile from its linear storage index.
pixels=[None]*(256*64)
for index in range(256*64):
    tile,morton=divmod(index,4096);x=y=0
    for bit in range(6):
        y|=((morton>>(2*bit))&1)<<bit
        x|=((morton>>(2*bit+1))&1)<<bit
    v=struct.unpack_from('<H',payload,index*2)[0]
    pixels[y*256+tile*64+x]=bytes((((v>>10)&31)*255//31,((v>>5)&31)*255//31,(v&31)*255//31,(v>>15)*255))
covered=set()
for sx,sy,w,h,dx,dy in meta['regions']:
    for y in range(h):
        for x in range(w):
            i=(dy+y)*256+dx+x;covered.add(i)
            j=((sy+y)*record.width+sx+x)*4
            assert pixels[i]==source[j:j+4],(sx,sy,x,y)
assert all(p==b'\0\0\0\0' for i,p in enumerate(pixels) if i not in covered)
assert meta['text_width']==159 and len(meta['regions'])==15
print(f'DOTR LOADING ASSET PASS original_texels={len(covered)} atlas_bytes={len(payload)} crc={expected_crc:08x} exact_RGBA=1')
