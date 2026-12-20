#!/usr/bin/env python3
"""Rasterize captured live battle packets for sharing; no GPU parity claim."""
import json,struct,re,sys
from pathlib import Path
import numpy as np
from PIL import Image
out=Path(sys.argv[1]);dest=out/'share-previews';dest.mkdir(exist_ok=True)
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_pvr_assets import spread
from pvr_vq_palette import decode as vq_decode
arrival='--arrival' in sys.argv
hand='--hand' in sys.argv or arrival
effect=next((name for name in ('fusion','equip','ritual') if '--'+name in sys.argv),None)
board_path=next((Path(arg.removeprefix('--board=')) for arg in sys.argv if arg.startswith('--board=')),None)
board=np.asarray(Image.open(board_path).convert('RGB'),dtype=np.float32)/255 if board_path else None
assert board is None or board.shape==(480,640,3)
spec={} if hand else json.loads((out/'prepared-battle/provenance.json').read_text());ui=json.loads((out/'duel-ui-provenance.json').read_text());tutorial=json.loads((out/'tutorial-text-provenance.json').read_text())
spell='--spell' in sys.argv
name={'fusion':'fusion','equip':'power-increase','ritual':'ritual'}.get(effect,
    'hand-arrival' if arrival else 'spell-activation' if spell else 'hand-card' if hand else 'practice-battle')
selected_ticks={'fusion':(16,58,104,133),'equip':(16,35,51,73),'ritual':(16,65,135,166)}.get(effect,
    (10,18,26,32) if arrival else (20,30,40,66) if spell else (0,10,30,74) if hand else (79,87,105,115))
frames={}
packet_file=f'{effect}-packets.jsonl' if effect else 'hand-arrival-packets.jsonl' if arrival else 'spell-activation-packets.jsonl' if spell else 'hand-card-packets.jsonl' if hand else 'abbreviated-live-packets.jsonl'
with (out/packet_file).open() as packets:
 for line in packets:
  q=json.loads(line);frames.setdefault(q['tick'],[]).append(q)
used={q['texture'] for qs in frames.values() for q in qs};textures={}
pal=[] if hand else [0]*spec['first_palette_index']+list(struct.unpack('<33I',(out/'prepared-battle/C604FX.PAL').read_bytes()))
header=(out/'generated/tutorial_assets.h').read_text();fontpal=[int(v[:-1]) for v in header.split('tutorial_palette[16]={')[1].split('}')[0].split(',')]
for ident in used:
 if ident==0:
  textures[ident]=np.ones((1,1,4),dtype=np.float32)
  continue
 a={}
 if ident in (4096,4097):
  a=spec['ritual_ring' if ident==4096 else 'fusion_spark'];path=out/'prepared-battle'/a['file']
  w,h=a['width'],a['height'];palette=pal+[0]*(256-len(pal));bits=8
  if ident==4097:
   for entry in spec['fusion_palette']:palette[entry['slot']-512]=entry['value']
 elif ident<6:
  a=spec['compact_surfaces'][ident-1];path=out/'prepared-battle'/a['file'];w,h=a['width'],a['height'];palette=pal;bits=8
 elif ident<24:
  a=spec['destruction_surfaces'][ident-6];path=out/'prepared-battle'/a['file'];w=h=32;palette=None;bits=16
 elif ident<200:
  a=ui['assets'][ident-100];path=out/'disc'/a['path'][4:];w,h=a['width'],a['height'];palette=a['palette'];bits=8 if palette else 16
 elif ident==200:path=out/'disc/ASSETS/TUTOFONT.PVR';w,h=tutorial['width'],tutorial['height'];palette=fontpal;bits=4
 else:path=out/'disc'/tutorial['pictures'][ident-201]['path'][4:];w=h=128;palette=None;bits=16
 side=min(w,h);xx=np.arange(w)[None,:];yy=np.arange(h)[:,None];sx=np.array([spread(int(x%side)) for x in range(w)])[None,:];sy=np.array([spread(int(y%side)) for y in range(h)])[:,None];offset=(xx//side if w>=h else yy//side)*side*side+sy+2*sx
 data=path.read_bytes();data=vq_decode(data) if (100<=ident<200 and a.get('vq_palette')) or (ident>200 and ident not in (4096,4097) and tutorial['pictures'][ident-201].get('vq_palette')) else data
 raw=np.frombuffer(data,dtype='<u2' if bits==16 else np.uint8)
 if bits==16:
  c=raw[offset];im=np.stack((((c>>10)&31)*255//31,((c>>5)&31)*255//31,(c&31)*255//31,(c>>15)*255),axis=-1).astype(np.float32)/255
 else:
  indices=raw[offset] if bits==8 else (raw[offset//2]>>(4*(offset%2)))&15
  c=np.asarray(palette,dtype=np.uint32)[indices];im=np.stack(((c>>16)&255,(c>>8)&255,c&255,c>>24),axis=-1).astype(np.float32)/255
 if ident>=201 and ident not in (4096,4097):im[:,:,3]=1 # Art uses RGB replacement in the actual card composer.
 textures[ident]=im

def raster(quads):
 canvas=board.copy() if board is not None else np.zeros((480,640,3),dtype=np.float32)
 for q in quads:
  vertices=np.array(q['vertices'],dtype=np.float64);tex=textures[q['texture']];th,tw,_=tex.shape
  packed=vertices[:,5].astype(np.uint32);colors=np.stack(((packed>>16)&255,(packed>>8)&255,packed&255,packed>>24),axis=-1)/255
  if q['texture']==0 and len(vertices)==4 and np.all(colors==colors[0]) and (
      vertices[0,:2].tolist()==[0,0] and vertices[-1,:2].tolist()==[640,480]):
   rgb=colors[0,:3];alpha=colors[0,3]
   canvas[:]=np.clip(rgb if q['blend']==0 else rgb*alpha+canvas*(1 if q['blend']==1 else 1-alpha),0,1)
   continue
  # Each strip owns its shared edges once under additive blending.
  covered=np.zeros((480,640),dtype=bool) if len(vertices)>3 else None
  for i in range(len(vertices)-2):
   ids=(i,i+1,i+2)
   v=vertices[list(ids)];col=colors[list(ids)];x0=max(0,int(np.floor(v[:,0].min())));x1=min(640,int(np.ceil(v[:,0].max())));y0=max(0,int(np.floor(v[:,1].min())));y1=min(480,int(np.ceil(v[:,1].max())))
   if x0>=x1 or y0>=y1:continue
   y,x=np.mgrid[y0:y1,x0:x1];x=x+.5;y=y+.5
   den=(v[1,1]-v[2,1])*(v[0,0]-v[2,0])+(v[2,0]-v[1,0])*(v[0,1]-v[2,1])
   if abs(den)<1e-9:continue
   a=((v[1,1]-v[2,1])*(x-v[2,0])+(v[2,0]-v[1,0])*(y-v[2,1]))/den;b=((v[2,1]-v[0,1])*(x-v[2,0])+(v[0,0]-v[2,0])*(y-v[2,1]))/den;weights=np.stack((a,b,1-a-b),axis=-1)
   mask=weights.min(axis=-1)>=-1e-7
   ys,xs=np.nonzero(mask)
   if not len(xs):continue
   if covered is not None:
    valid=~covered[ys+y0,xs+x0];covered[ys+y0,xs+x0]=True;ys,xs=ys[valid],xs[valid]
   if not len(xs):continue
   wgt=weights[ys,xs];z=wgt@v[:,4];uv=(wgt@(v[:,2:4]*v[:,4,None]))/z[:,None]
   # PVR FX use bilinear edge clamp; source fonts/card layers point sampling.
   if 2<=q['texture']<=23 or q['texture'] in (4096,4097):
    u=uv[:,0]*tw-.5;vv=uv[:,1]*th-.5;ix=np.floor(u).astype(int);iy=np.floor(vv).astype(int);fx=(u-ix)[:,None];fy=(vv-iy)[:,None]
    c00=tex[np.clip(iy,0,th-1),np.clip(ix,0,tw-1)];c10=tex[np.clip(iy,0,th-1),np.clip(ix+1,0,tw-1)];c01=tex[np.clip(iy+1,0,th-1),np.clip(ix,0,tw-1)];c11=tex[np.clip(iy+1,0,th-1),np.clip(ix+1,0,tw-1)]
    sample=(c00*(1-fx)+c10*fx)*(1-fy)+(c01*(1-fx)+c11*fx)*fy
   else:sample=tex[np.floor(uv[:,1]*th).astype(int)%th,np.floor(uv[:,0]*tw).astype(int)%tw]
   color=sample*(wgt@col);alpha=color[:,3,None];rgb=color[:,:3];dst=canvas[ys+y0,xs+x0]
   rgb=rgb if q['blend']==0 else rgb*alpha+dst*(1 if q['blend']==1 else 1-alpha)
   canvas[ys+y0,xs+x0]=np.clip(rgb,0,1)
 return Image.fromarray(np.uint8(canvas*255))
images=[];step=1 if effect else 2;ticks=list(range(0 if arrival else min(frames),max(frames)+1,step))
for tick in ticks:
 im=raster(frames.get(tick,[]));images.append(im)
 if tick in selected_ticks:im.save(dest/f'{name}-{tick:03}.png')
durations=[(round((i+1)*step*100/30)-round(i*step*100/30))*10 for i in range(len(images))]
if effect:durations[-1]+=450
images[0].save(dest/(name+'.gif'),save_all=True,append_images=images[1:],duration=durations,loop=0,optimize=True,disposal=2)
# Clean contact sheet, no labels or watermark.
selected=[Image.open(dest/f'{name}-{t:03}.png') for t in selected_ticks]
sheet=Image.new('RGB',(1280,960));
for i,im in enumerate(selected):sheet.paste(im,((i%2)*640,(i//2)*480))
sheet.save(dest/(name+'.png'))
print('BATTLE PREVIEWS',dest,'frames',len(images),'offline raster, no GPU execution')
