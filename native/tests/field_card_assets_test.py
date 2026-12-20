#!/usr/bin/env python3
"""Field-card artwork against original RH2 data, independently of the baker."""
from pathlib import Path
import hashlib,json,struct,sys,zlib
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_pvr_assets import dotr_rh2,spread
out,disc,repo=map(Path,sys.argv[1:]);report=json.loads((out/'field-card-provenance.json').read_text())
elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()=='1df7759b68e6aee73d8deab2efd2e556ec553d952af00fe8bf0f499a57298719'
ph=struct.unpack_from('<I',elf,28)[0];size,n=struct.unpack_from('<HH',elf,42)
for i in range(n):
 s=struct.unpack_from('<8I',elf,ph+i*size)
 if s[0]==1 and s[2]<=0x2bed50 and 0x2bed70<=s[2]+s[4]:layout=struct.unpack_from('<16H',elf,s[1]+0x2bed50-s[2]);break
x0,y0=layout[6:8];pixels=0
for a in report['assets']:
 b=(out/'disc'/a['path'][4:]).read_bytes();assert len(b)==65536 and zlib.crc32(b)==a['crc'] and hashlib.sha256(b).hexdigest()==a['sha256']
 with (disc/'DATA/PICTURE.MRG').open('rb') as f:f.seek(a['card']*0x4800);raw=f.read(0x4800)
 rec,=dotr_rh2.records(raw);rgba=dotr_rh2.rgba_pixels(raw,rec,True,True,False)
 for y in range(96):
  for x in range(96):
   at=(((2*y+1)*128//192)*128+(2*x+1)*128//192)*4;r,g,blue,_=rgba[at:at+4]
   expected=0x8000|((r>>3)<<10)|((g>>3)<<5)|(blue>>3)
   xx,yy=x0+x,y0+y;off=(yy//128)*16384+spread(yy%128)+2*spread(xx)
   got=struct.unpack_from('<H',b,off*2)[0];assert got==expected,(a['card'],x,y,hex(got),hex(expected));pixels+=1
print(f'FIELD CARD SOURCE PIXELS PASS cards={len(report["assets"])} illustration_pixels={pixels} original_layout=1 original_art=1 transparent_art_RGB_preserved=1 CRC=1')
