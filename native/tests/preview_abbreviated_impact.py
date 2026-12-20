#!/usr/bin/env python3
"""Rasterize captured native PVR packets for offline inspection.
Affine UVs, bilinear edge-clamped FX and point-filtered LP textures are
modeled in software. Not a PVR pixel-parity or gameplay screenshot claim.
"""
import argparse,json,struct,sys
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
p=argparse.ArgumentParser();p.add_argument('out',type=Path);a=p.parse_args();out=a.out
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_pvr_assets import spread
prepared=out/'prepared-battle';spec=json.loads((prepared/'provenance.json').read_text())
palette_first=spec['first_palette_index']
pal=struct.unpack('<33I',(prepared/'C604FX.PAL').read_bytes())
textures={}
for i,s in enumerate(spec['compact_surfaces'],1):
 w,h=s['width'],s['height'];side=min(w,h);raw=(prepared/s['file']).read_bytes();image=np.zeros((h,w,4),dtype=np.float64)
 for y in range(h):
  for x in range(w):
   ix=(x//side if w>=h else y//side)*side*side+spread(y%side)+2*spread(x%side)
   c=pal[raw[ix]-palette_first];image[y,x]=[(c>>k)&255 for k in (16,8,0,24)]
 textures[i]=image
for i,s in enumerate(spec['destruction_surfaces'],6):
 raw=(prepared/s['file']).read_bytes();image=np.zeros((32,32,4),dtype=np.float64)
 for y in range(32):
  for x in range(32):
   c=struct.unpack_from('<H',raw,2*(spread(y)+2*spread(x)))[0]
   image[y,x]=[((c>>k)&31)*255//31 for k in (10,5,0)]+[255 if c&32768 else 0]
 textures[i]=image
frames={}
for line in (out/'abbreviated-impact-packets.jsonl').read_text().splitlines():
 q=json.loads(line);frames.setdefault(('destruction' if q['texture']>=6 else 'impact',q['tick']),[]).append(q)
previews=[]
for (phase,tick),quads in frames.items():
 yy,xx=np.mgrid[:480,:640];base=((xx//16+yy//16)&1)[...,None]
 canvas=np.where(base,np.array([25,32,42]),np.array([35,42,52])).astype(np.float64)
 for q in quads:
  vertices=np.array(q['vertices'],dtype=np.float64);tex=textures[q['texture']];th,tw,_=tex.shape
  color=int(vertices[0,4]);rgb=np.array([(color>>k)&255 for k in (16,8,0)])/255
  for part,indices in enumerate(((0,1,2),(2,1,3))):
   v=vertices[list(indices)];left=max(0,int(np.ceil(v[:,0].min()-.5)));right=min(640,int(np.ceil(v[:,0].max()-.5)))
   top=max(0,int(np.ceil(v[:,1].min()-.5)));bottom=min(480,int(np.ceil(v[:,1].max()-.5)))
   if left>=right or top>=bottom:continue
   y,x=np.mgrid[top:bottom,left:right];x=x+.5;y=y+.5
   den=(v[1,1]-v[2,1])*(v[0,0]-v[2,0])+(v[2,0]-v[1,0])*(v[0,1]-v[2,1])
   if abs(den)<1e-10:continue
   b0=((v[1,1]-v[2,1])*(x-v[2,0])+(v[2,0]-v[1,0])*(y-v[2,1]))/den
   b1=((v[2,1]-v[0,1])*(x-v[2,0])+(v[0,0]-v[2,0])*(y-v[2,1]))/den;b2=1-b0-b1
   mask=(b0>=-1e-9)&(b1>=-1e-9)&(b2>(1e-9 if part else -1e-9))
   u=(b0*v[0,2]+b1*v[1,2]+b2*v[2,2])*tw;vv=(b0*v[0,3]+b1*v[1,3]+b2*v[2,3])*th
   if q['texture']==1:
    sample=tex[np.clip(vv.astype(int),0,th-1),np.clip(u.astype(int),0,tw-1)]
   else:
    u=np.clip(u-.5,0,tw-1);vv=np.clip(vv-.5,0,th-1);x0=u.astype(int);y0=vv.astype(int)
    x1=np.minimum(x0+1,tw-1);y1=np.minimum(y0+1,th-1);fx=(u-x0)[...,None];fy=(vv-y0)[...,None]
    sample=(tex[y0,x0]*(1-fx)+tex[y0,x1]*fx)*(1-fy)+(tex[y1,x0]*(1-fx)+tex[y1,x1]*fx)*fy
   alpha=sample[...,3:]/255;src=sample[...,:3]*rgb*alpha;dst=canvas[top:bottom,left:right]
   result=np.minimum(255,src+dst) if q['additive'] else src+dst*(1-alpha)
   dst[mask]=result[mask]
 image=Image.fromarray(np.uint8(np.clip(canvas,0,255)));image.save(out/f'abbreviated-{phase}-{tick}.png')
 previews.append((phase,tick,image));print('ABBREVIATED OFFLINE PREVIEW',phase,tick,'quads',len(quads))
montage=Image.new('RGB',(1280,500*((len(previews)+1)//2)))
for i,(phase,tick,image) in enumerate(previews):
 x=(i%2)*640;y=(i//2)*500;montage.paste(image,(x,y));ImageDraw.Draw(montage).text((x+8,y+482),f'Native {phase} packet model - update {tick}; no GPU',fill='white')
montage.save(out/'abbreviated-impact-contact.png')
