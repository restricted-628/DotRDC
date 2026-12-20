#!/usr/bin/env python3
"""Verify prepared texture pixels against the pinned source resources."""
import hashlib,json,struct,sys,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_pvr_assets import dotr_rh2,spread
out,disc=map(Path,sys.argv[1:]);r=json.loads((out/'practice-provenance.json').read_text());raw={}
for s in r['sources']:
 with (disc/s['file']).open('rb') as f:f.seek(s['offset']);b=f.read(s['bytes'])
 assert hashlib.sha256(b).hexdigest()==s['sha256'];raw[s['name']]=b
pixels=0;lossy_pixels=0;lossy_textures=0
for t in r['textures']:
 b=(out/'disc'/t['path'][4:]).read_bytes()
 if t.get('vq_entries'):b=b[t['bundle_offset']:t['bundle_offset']+t['bytes']]
 assert len(b)==t['bytes'] and zlib.crc32(b)==t['crc']
 src=raw[t['source_model']];rec=next(a for a in dotr_rh2.records(src) if a.offset==t['source_texture_offset']);rgba=dotr_rh2.rgba_pixels(src,rec,True,True,False)
 w,h=rec.width,rec.height;side=min(w,h)
 if t.get('vq_palette'):
  book=struct.unpack('<1024H',b[:2048]);assert all(book[i:i+4]==(book[i],)*4 for i in range(0,1024,4))
 compact=t.get('vq_entries',0);squared=0;source_words=bytearray(w*h*2)
 if compact:
  assert compact==128 and t['source_model'] in ('PRM000','PRFIELD') and t['opaque']
  book=struct.unpack('<'+str(compact*4)+'H',b[:compact*8])
  assert len(b)==compact*8+w*h//4 and min(b[compact*8:])>=256-compact
 for y in range(h):
  for x in range(w):
   off=((x//side if w>=h else y//side)*side*side)|spread(y%side)|(spread(x%side)<<1)
   if compact:c=book[4*(b[compact*8+off//4]-(256-compact))+off%4]
   elif t.get('vq_palette'):
    hw,hh=w*2,h*2;hs=min(hw,hh);hx,hy=x*2,y*2
    hp=((hx//hs if hw>=hh else hy//hs)*hs*hs)|spread(hy%hs)|(spread(hx%hs)<<1)
    c=book[4*b[2048+hp//4]+hp%4]
   elif t['format']:c=struct.unpack_from('<H',b,2*off)[0]
   else:c=r['palettes'][(0,1,3).index(t['bank'])][b[off]]
   got=bytes((((c>>10)&31)*255//31,((c>>5)&31)*255//31,(c&31)*255//31,255 if c&32768 else 0))
   a=4*(y*w+x)
   if compact:
    rr,gg,bb,aa=rgba[a:a+4];assert got[3]==aa==255
    word=0x8000|(((rr*31+127)//255)<<10)|(((gg*31+127)//255)<<5)|((bb*31+127)//255)
    struct.pack_into('<H',source_words,2*off,word)
    squared+=sum((got[k]-rgba[a+k])**2 for k in range(3));lossy_pixels+=1
   else:
    assert got==rgba[a:a+4],(t['path'],x,y);pixels+=1
 if compact:
  import math
  assert hashlib.sha256(source_words).hexdigest()==t['unpacked_sha256']
  psnr=10*math.log10(255**2/(squared/(w*h*3))) if squared else float('inf')
  assert psnr>=29,(t['path'],psnr)
  lossy_textures+=1
for m in r['models']:
 b=(out/'disc'/m['path'][4:]).read_bytes();assert len(b)==m['bytes'] and zlib.crc32(b)==m['crc']
 assert struct.unpack_from('<II',b)==(m['vertex_words'],m['polygon_words'])
print('DOTR PRACTICE ASSET PASS exact_pixels=',pixels,'lossy_pixels=',lossy_pixels,'lossy_textures=',lossy_textures,'approved_profile_PSNR_min29dB=1 source_hashes_verified=1 texture_bytes=',r['texture_bytes'],'geometry_bytes=',r['geometry_bytes'])
