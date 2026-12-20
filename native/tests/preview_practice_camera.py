"""Offline raster of native C field packets. Layout review, not GPU parity."""
import sys,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
sys.path.insert(0,str(Path('native/tools').resolve()))
from build_pvr_assets import spread
from pvr_vq_palette import decode as vq_decode
from trial_practice_vq import decode as compact_vq_decode
out=Path(sys.argv[1]);kind='blueeyes' if '--blue-eyes' in sys.argv[2:] else 'range' if '--range' in sys.argv[2:] else 'field' if '--field' in sys.argv[2:] else 'camera';j=json.loads((out/'practice-provenance.json').read_text());textures=[]
texture_stride=len(j['textures']);specs=list(j['textures'])
if kind in ('field','range','blueeyes'):
 cards=json.loads((out/'field-card-provenance.json').read_text())['assets']
 specs += [dict(path=a['path'],width=128,height=256,format=1,bank=0) for a in cards]
 ui=json.loads((out/'duel-ui-provenance.json').read_text())['assets']
 specs += [dict(path=ui[i]['path'],width=ui[i]['width'],height=ui[i]['height'],format=1,bank=0,vq_palette=ui[i].get('vq_palette',False)) for i in (8,6,7)]
for t in specs:
 w,h=t['width'],t['height'];side=min(w,h);b=(out/'disc'/t['path'][4:]).read_bytes()
 if t.get('vq_entries'):
  start=t['bundle_offset'];b=compact_vq_decode(b[start:start+t['bytes']],t['vq_entries'],w*h)
 b=vq_decode(b) if t.get('vq_palette') else b
 xx=np.arange(w)[None,:];yy=np.arange(h)[:,None]
 sx=np.array([spread(int(x%side)) for x in range(w)])[None,:];sy=np.array([spread(int(y%side)) for y in range(h)])[:,None]
 off=(xx//side if w>=h else yy//side)*side*side+sy+2*sx
 raw=np.frombuffer(b,dtype='<u2' if t['format'] else np.uint8)
 c=raw[off] if t['format'] else np.array(j['palettes'][(0,1,3).index(t['bank'])],dtype=np.uint32)[raw[off]]
 textures.append(np.stack((((c>>10)&31)/31,((c>>5)&31)/31,(c&31)/31,(c>>15)&1),axis=-1).astype(np.float32))
dest=out/('shadow-previews' if '--hide-ranges' in sys.argv else 'share-previews');dest.mkdir(exist_ok=True)
images=[]
def shadow_mask(data,depth):
 mask=np.zeros(depth.shape,dtype=bool)
 assert len(data)%96==0
 for offset in range(0,len(data),96):
  v=np.array(struct.unpack_from('<9f',data,offset+36),dtype=np.float32).reshape(3,3)
  xa=max(0,int(np.floor(v[:,0].min())));xb=min(639,int(np.ceil(v[:,0].max())))
  ya=max(0,int(np.floor(v[:,1].min())));yb=min(479,int(np.ceil(v[:,1].max())))
  if xa>xb or ya>yb:continue
  x,y=np.meshgrid(np.arange(xa,xb+1)+.5,np.arange(ya,yb+1)+.5)
  d=(v[1,1]-v[2,1])*(v[0,0]-v[2,0])+(v[2,0]-v[1,0])*(v[0,1]-v[2,1])
  if abs(d)<1e-8:continue
  a=((v[1,1]-v[2,1])*(x-v[2,0])+(v[2,0]-v[1,0])*(y-v[2,1]))/d
  b=((v[2,1]-v[0,1])*(x-v[2,0])+(v[0,0]-v[2,0])*(y-v[2,1]))/d
  z=a*v[0,2]+b*v[1,2]+(1-a-b)*v[2,2];receiver=depth[ya:yb+1,xa:xb+1]
  mask[ya:yb+1,xa:xb+1]|=(a>=0)&(b>=0)&(a+b<=1)&(receiver>0)&(z>=receiver)
 return mask
for view in range(1 if '--still' in sys.argv else 30 if kind=='blueeyes' else 5):
 b=(out/f'{kind}-{view}.bin').read_bytes();offset=0;passes=[]
 for passid in range(4 if kind in ('range','blueeyes') else 3):
  count=struct.unpack_from('<I',b,offset)[0];offset+=4;strip=[];triangles=[];tex=0
  for _ in range(count):
   p=b[offset:offset+32];offset+=32;flags=struct.unpack_from('<I',p)[0]
   if flags not in (0xe0000000,0xf0000000):tex=(-1 if p[1]==253 else -2) if kind in ('range','blueeyes') and p[0]==254 and p[1] in (252,253) else (p[0]-(2 if kind in ('range','blueeyes') and passid==3 else passid)*texture_stride)%255;assert tex<len(textures);strip=[];continue
   _,x,y,z,u,v,argb,_=struct.unpack('<I5fII',p);col=np.array([(argb>>16)&255,(argb>>8)&255,argb&255,argb>>24])/255
   strip.append((x,y,z,u,v,*col))
   if len(strip)>=3:triangles.append((tex,np.array(strip[-3:],dtype=np.float32)))
   if flags==0xf0000000:strip=[]
  passes.append(triangles)
 assert offset==len(b)
 canvas=np.zeros((480,640,3),np.float32);canvas[:,:,2]=.125;depth=np.zeros((480,640),np.float32)
 for passid,triangles in enumerate(passes):
  if passid==2 and '--hide-ranges' in sys.argv:continue
  if passid==1 and '--shadows' in sys.argv:
   coverage=shadow_mask((out/f'{kind}-{view}.shadow').read_bytes(),depth)
   canvas[coverage]*=.65
  if passid==(3 if kind in ('range','blueeyes') else 2):triangles.sort(key=lambda item:float(item[1][:,2].mean()))
  for tex,v in triangles:
   xa=max(0,int(np.floor(v[:,0].min())));xb=min(639,int(np.ceil(v[:,0].max())))
   ya=max(0,int(np.floor(v[:,1].min())));yb=min(479,int(np.ceil(v[:,1].max())))
   if xa>xb or ya>yb:continue
   x,y=np.meshgrid(np.arange(xa,xb+1)+.5,np.arange(ya,yb+1)+.5)
   d=(v[1,1]-v[2,1])*(v[0,0]-v[2,0])+(v[2,0]-v[1,0])*(v[0,1]-v[2,1])
   if abs(d)<1e-6:continue
   a=((v[1,1]-v[2,1])*(x-v[2,0])+(v[2,0]-v[1,0])*(y-v[2,1]))/d
   c=((v[2,1]-v[0,1])*(x-v[2,0])+(v[0,0]-v[2,0])*(y-v[2,1]))/d;weights=np.stack((a,c,1-a-c),axis=-1)
   inside=np.ones(x.shape,dtype=bool)
   for k in range(3):
    e0,e1=v[(k+1)%3],v[(k+2)%3];dx=(e1[0]-e0[0])*np.sign(d);dy=(e1[1]-e0[1])*np.sign(d)
    inclusive=dy<0 or (dy==0 and dx>0)
    inside&=(weights[:,:,k]>1e-7)|((np.abs(weights[:,:,k])<=1e-7)&inclusive)
   z=weights@v[:,2];mask=inside&(z>0)&(z>=depth[ya:yb+1,xa:xb+1])
   if not mask.any():continue
   uv=(weights@(v[:,3:5]*v[:,2,None]))/np.where(mask,z,1)[:,:,None]
   uv[~mask]=0
   color=weights@v[:,5:9]
   if tex>=0:
    t=textures[tex];h,w=t.shape[:2]
    if specs[tex].get('filter')=='bilinear':
     p=uv*np.array([w,h])-.5;lo=np.floor(p).astype(int);f=p-lo
     fx=f[:,:,0,None];fy=f[:,:,1,None];x0=lo[:,:,0]%w;y0=lo[:,:,1]%h;x1=(x0+1)%w;y1=(y0+1)%h
     color*=((1-fy)*((1-fx)*t[y0,x0]+fx*t[y0,x1])+fy*((1-fx)*t[y1,x0]+fx*t[y1,x1]))
    else:
     tx=np.floor(uv[:,:,0]*w).astype(int)%w;ty=np.floor(uv[:,:,1]*h).astype(int)%h
     color*=t[ty,tx]
   alpha=np.clip(color[:,:,3],0,1)
   if passid==1:mask&=alpha>=.5
   dst=canvas[ya:yb+1,xa:xb+1];rgb=color[:,:,:3]
   if tex==-2:rgb=1-dst
   elif passid>=2:rgb=np.minimum(rgb+dst,1) if tex<0 else rgb*alpha[:,:,None]+dst*(1-alpha[:,:,None])
   dst[mask]=rgb[mask]
   if passid<2:depth[ya:yb+1,xa:xb+1][mask]=z[mask]
 im=Image.fromarray(np.uint8(np.clip(canvas,0,1)*255));images.append(im);im.save(dest/f'{kind}-{view}.png')
if kind=='blueeyes':
 if '--still' in sys.argv:
  images[0].save(dest/'blue-eyes.png');print('BLUE EYES STILL native_geometry=1 approximate_raster=1 GPU=0');sys.exit(0)
 palette=images[0].quantize(colors=256)
 frames=[im.quantize(palette=palette,dither=Image.Dither.NONE) for im in images]
 frames[0].save(dest/'blue-eyes-idle.gif',save_all=True,append_images=frames[1:],duration=[70,60,70]*10,loop=0,disposal=2,optimize=False)
 images[0].save(dest/'blue-eyes.png')
 print('BLUE EYES ANIMATION PASS frames=30 native_idle_ticks=60 loop_ms=2000 labels=0 watermark=0 approximate_raster=1 GPU=0')
 sys.exit(0)
sheet=Image.new('RGB',(1280,960))
for i,im in enumerate(images[1:]):sheet.paste(im,((i%2)*640,(i//2)*480))
sheet.save(dest/f'practice-{kind}.png')
print(f'{kind.upper()} PREVIEWS PASS views=5 native_packets=1 labels=0 watermark=0 approximate_raster=1 GPU=0')
