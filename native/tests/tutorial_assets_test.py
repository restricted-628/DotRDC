#!/usr/bin/env python3
"""Compare prepared font/picture pixels with their original binary resources."""
import hashlib,json,re,struct,sys,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_pvr_assets import spread,dotr_rh2
from maple_controls import GLYPHS,glyph
out,disc,repo=map(Path,sys.argv[1:]);r=json.loads((out/'tutorial-text-provenance.json').read_text())
elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==r['elf_sha256']
tables=(repo/'src/tutorial/lessons_3_5.c').read_text()
offsets=re.findall(r'\bfirst\s*=\s*(0x[0-9A-Fa-f]+|\d+);\s*last\s*=\s*(0x[0-9A-Fa-f]+|\d+);',tables)
required={0x9dc+i for first,last in offsets for i in range(int(first,0),int(last,0)+1)}
assert {0xa70,0xa71}<=required<=set(r['messages'])
ph=struct.unpack_from('<I',elf,28)[0];size,n=struct.unpack_from('<HH',elf,42)
segments=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(n)]
font_addr=0x2f8dec;s=next(s for s in segments if s[0]==1 and s[2]<=font_addr<s[2]+s[4]);base=s[1]+font_addr-s[2]
b=(out/'disc/ASSETS/TUTOFONT.PVR').read_bytes();assert len(b)==r['bytes'] and zlib.crc32(b)==r['crc']
w,h=r['width'],r['height'];pixels=0
for i,code in enumerate(r['glyph_codes']):
 raw=glyph(code,None) if code in GLYPHS else elf[base+code*242:base+(code+1)*242]
 for y in range(24):
  for x in range(24):
   xx=i%(w//24)*24+x;yy=i//(w//24)*24+y
   address=(xx//h)*h*h+spread(yy)+2*spread(xx%h)
   got=(b[address//2]>>(4*(address%2)))&15
   expected=(raw[y*11+x//2]>>(4*(x%2)))&15 if x<22 and y<22 else 0
   assert got==expected,(i,x,y);pixels+=1
for p in r['pictures']:
 with (disc/'DATA/PICTURE.MRG').open('rb') as f:f.seek(p['card']*0x4800);raw=f.read(0x4800)
 assert hashlib.sha256(raw).hexdigest()==p['source_sha256']
 rgba=dotr_rh2.rgba_pixels(raw,dotr_rh2.records(raw)[0],True,True,False)
 b=(out/'disc'/p['path'][4:]).read_bytes();assert len(b)==p.get('bytes',32768) and zlib.crc32(b)==p['crc']
 if p.get('vq_palette'):
  book=struct.unpack('<1024H',b[:2048]);assert all(book[i:i+4]==(book[i],)*4 for i in range(0,1024,4))
 for y in range(128):
  for x in range(128):
   if p.get('vq_palette'):
    hp=spread(y*2)+2*spread(x*2);c=book[4*b[2048+hp//4]+hp%4]
   else:c=struct.unpack_from('<H',b,2*(spread(y)+2*spread(x)))[0]
   rr,g,bb,a=rgba[4*(y*128+x):4*(y*128+x+1)]
   assert c==((a>=128)<<15)|((rr*31+127)//255<<10)|((g*31+127)//255<<5)|((bb*31+127)//255)
   pixels+=1
print('DOTR TUTORIAL ASSET PASS messages=',len(r['messages']),'glyphs=',len(r['glyph_codes']),'pictures=',len(r['pictures']),'pixels=',pixels)
