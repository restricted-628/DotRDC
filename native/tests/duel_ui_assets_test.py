#!/usr/bin/env python3
"""Every exported card/HUD pixel, including padding, against source RH2s."""
import hashlib,json,struct,sys,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_pvr_assets import dotr_rh2,spread
out,disc=map(Path,sys.argv[1:]);r=json.loads((out/'duel-ui-provenance.json').read_text());cache={};pixels=0
for a in r['assets']:
 w,h=a['width'],a['height'];expected=bytearray(w*h*4)
 for s in a['regions']:
  key=(s['file'],s['base'],s['source_bytes'])
  if key not in cache:
   with (disc/s['file']).open('rb') as f:f.seek(s['base']);cache[key]=f.read(s['source_bytes'])
  b=cache[key];assert hashlib.sha256(b).hexdigest()==s['source_sha256']
  rec=next(rec for rec in dotr_rh2.records(b) if rec.offset==s['record_offset']);rgba=dotr_rh2.rgba_pixels(b,rec,s['swizzle'],True,False)
  sx,sy,rw,rh=s['crop'];dx,dy=s['destination']
  if s.get('point_sample'):
   dw,dh=s['destination_size']
   for y in range(dh):
    for x in range(dw):
     source=((sy+int((y+.5)*rh/dh))*rec.width+sx+int((x+.5)*rw/dw))*4
     dest=((dy+y)*w+dx+x)*4
     expected[dest:dest+4]=rgba[source:source+3]+(b'\xff' if s.get('ignore_alpha') else rgba[source+3:source+4])
  else:
   for y in range(rh):expected[((dy+y)*w+dx)*4:((dy+y)*w+dx+rw)*4]=rgba[((sy+y)*rec.width+sx)*4:((sy+y)*rec.width+sx+rw)*4]
 b=(out/'disc'/a['path'][4:]).read_bytes();assert len(b)==a['bytes'] and zlib.crc32(b)==a['crc'];side=min(w,h)
 for y in range(h):
  for x in range(w):
   pos=(x//side if w>=h else y//side)*side*side+spread(y%side)+2*spread(x%side)
   if a['palette']:
    v=a['palette'][b[pos]];got=bytes(((v>>16)&255,(v>>8)&255,v&255,v>>24))
   else:
    if a.get('vq_palette'):
     # Address all four physical texels independently. Doubled dimensions
     # must reproduce exactly the logical texel under point sampling.
     hw,hh=w*2,h*2;hs=min(hw,hh);values=[]
     for dy in range(2):
      for dx in range(2):
       hx,hy=x*2+dx,y*2+dy
       hp=(hx//hs if hw>=hh else hy//hs)*hs*hs+spread(hy%hs)+2*spread(hx%hs)
       ix=b[2048+hp//4];values.append(struct.unpack_from('<H',b,8*ix+2*(hp%4))[0])
     assert values==[values[0]]*4;v=values[0]
    else:v=struct.unpack_from('<H',b,2*pos)[0]
    got=bytes((((v>>10)&31)*255//31,((v>>5)&31)*255//31,(v&31)*255//31,255 if v&32768 else 0))
   assert got==expected[(y*w+x)*4:(y*w+x+1)*4],(a['path'],x,y)
   pixels+=1
print('DOTR DUEL UI ASSET PASS pixels=',pixels,'exact_mixed_palette=1 VQ_physical_texels=1 bytes=',r['texture_bytes'])
