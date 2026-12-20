#!/usr/bin/env python3
"""Pinned original card layouts, HUD slices and exact-color native textures."""
import argparse,hashlib,json,struct,zlib,itertools
from pathlib import Path
from build_pvr_assets import dotr_rh2,twiddle,write_changed
from extract_data import ELF_SHA
from extract_duel import PINS
from pvr_indexed import encode as indexed
from pvr_vq_palette import encode as vq_palette,decode as vq_decode

def build(repo,disc,out):
 for name in ['src/duel/szduel_cards.c','src/duel/szduel_unit.c']:
  assert hashlib.sha256((repo/name).read_bytes()).hexdigest()==PINS[name]
 pins={'src/duel/szduel_window.c':'26146776c00bac88566fecef467ffef0ffa298215b30adf39e2944ecde114eee','src/system/sztext.c':'217b1cf5bd112759a0b2fbafb1f35b3138ac9b3301f4651c26f45ef5219aa68e'}
 for name,h in pins.items():assert hashlib.sha256((repo/name).read_bytes()).hexdigest()==h
 elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==ELF_SHA
 ph=struct.unpack_from('<I',elf,28)[0];size,n=struct.unpack_from('<HH',elf,42);ss=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(n)]
 def rd(a,n):
  s=next(s for s in ss if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]);return elf[s[1]+a-s[2]:s[1]+a-s[2]+n]
 def entries(a,n):return [struct.unpack('<BB4H',rd(a+i*10,10)) for i in range(n)]
 raw=(disc/'DATA/TEXSYS.MRG').read_bytes();records=dotr_rh2.records(raw)
 layouts=[struct.unpack('<16H',rd(0x2bed50+i*32,32)) for i in range(2)]
 sources=[];assets=[];canvases={}
 def asset(name,w,h,regions):
  canvas=bytearray(w*h*4);spec=[]
  for blob,rec,file,base,sx,sy,rw,rh,dx,dy in regions:
   swizzle=file!='DATA/PICMINI.MRG'
   if not swizzle:
    # Mini portraits upload their declared 40x32 rectangle directly. Their
    # image bytes are linear, unlike the repacked large picture resources.
    assert struct.unpack_from('<Q',blob,rec.offset+rec.pixel_packet_offset+0x30)[0]==rec.width|(rec.height<<32)
   rgba=dotr_rh2.rgba_pixels(blob,rec,swizzle,True,False)
   assert 0<=sx<sx+rw<=rec.width and 0<=sy<sy+rh<=rec.height and dx+rw<=w and dy+rh<=h
   for y in range(rh):canvas[((y+dy)*w+dx)*4:((y+dy)*w+dx+rw)*4]=rgba[((y+sy)*rec.width+sx)*4:((y+sy)*rec.width+sx+rw)*4]
   spec.append(dict(file=file,base=base,source_bytes=len(blob),record_offset=rec.offset,swizzle=swizzle,source_sha256=hashlib.sha256(blob).hexdigest(),crop=[sx,sy,rw,rh],destination=[dx,dy]))
  if name=='DUISPELLSM':
   # The only admitted board magic card is 683. Bake its illustration into
   # the existing small skin, using the same point sampling as the UI quad.
   # Source artwork has ABE clear, so its stored alpha is ignored.
   with (disc/'DATA/PICTURE.MRG').open('rb') as f:f.seek(683*0x4800);blob=f.read(0x4800)
   rec,=dotr_rh2.records(blob);assert rec.width==rec.height==128
   rgba=dotr_rh2.rgba_pixels(blob,rec,True,True,False);dx,dy=layouts[0][6:8]
   for y in range(96):
    for x in range(96):
     src=(((2*y+1)*128//192)*128+(2*x+1)*128//192)*4;dst=((dy+y)*w+dx+x)*4
     canvas[dst:dst+4]=rgba[src:src+3]+b'\xff'
   spec.append(dict(file='DATA/PICTURE.MRG',base=683*0x4800,source_bytes=len(blob),record_offset=rec.offset,swizzle=True,
                    source_sha256=hashlib.sha256(blob).hexdigest(),crop=[0,0,128,128],destination=[dx,dy],
                    destination_size=[96,96],point_sample=True,ignore_alpha=True))
  canvases[name]=(w,h,bytes(canvas))
  words=[]
  for r,g,b,a in zip(*[iter(canvas)]*4):
   rgb=[(v*31+127)//255 for v in (r,g,b)]
   assert tuple(v*255//31 for v in rgb)==(r,g,b) and a in (0,255)
   words.append(((a==255)<<15)|(rgb[0]<<10)|(rgb[1]<<5)|rgb[2])
  raw=twiddle(words,w,h);paletted=name=='DUIFRAME'
  payload,palette=indexed(raw) if paletted else (raw,None)
  vq=name in ('DUISMALL','DUIICONS','DUIWINDOW','DUIMINI','DUISPELL','DUILEADER','DUIBACK',
              'DUITRAP','DUIRITUAL','DUIOTHER')
  if vq:
   payload=vq_palette(raw);assert vq_decode(payload)==raw and w*2<=1024 and h*2<=1024
  path=f'/cd/ASSETS/{name}.PVR';write_changed(out/'disc'/path[4:],payload)
  assets.append(dict(path=path,width=w,height=h,bytes=len(payload),crc=zlib.crc32(payload),regions=spec,palette=palette if paletted else None,vq_palette=vq,hardware_width=w*(2 if vq else 1),hardware_height=h*(2 if vq else 1)))
 def region(i,sx,sy,w,h,dx=0,dy=0):return (raw,records[i],'DATA/TEXSYS.MRG',0,sx,sy,w,h,dx,dy)
 asset('DUIFRAME',512,512,[region(0,0,0,512,384)])
 # Four small skins: normal, effect, and each side's hidden-information face.
 asset('DUISMALL',256,512,[region(4,0,0,120,180),region(4,120,0,120,180,128,0),region(4,360,0,120,180,0,256),region(4,360,180,120,180,128,256)])
 asset('DUIICONS',256,256,[region(6,0,0,256,256)])
 asset('DUIWINDOW',256,256,[region(7,0,0,256,256)])
 minis=[]
 for side,card in enumerate((60,0)):
  with (disc/'DATA/PICMINI.MRG').open('rb') as f:f.seek(card*4096);b=f.read(4096)
  rr=dotr_rh2.records(b);assert len(rr)==1 and (rr[0].width,rr[0].height)==(40,32)
  minis.append((b,rr[0],'DATA/PICMINI.MRG',card*4096,0,0,40,32,side*64,0))
 asset('DUIMINI',128,32,minis)
 asset('DUISPELL',256,512,[region(1,0,0,256,368)])
 asset('DUISPELLSM',128,256,[region(4,120,180,120,180)])
 # SzDuel_DrawLeaderBase: original side-zero/side-one rose halves.
 assert entries(0x290000,2)==[(5,0,0,0,128,128),(5,0,128,0,256,128)]
 asset('DUILEADER',256,128,[region(5,0,0,256,128)])
 # Original TEXSYS record2 physical vortex back, not a secret-card face.
 asset('DUIBACK',256,512,[region(2,256,0,256,368)])
 # Lesson 4 introduces the trap and ritual rows of D_0028FF30.
 asset('DUIOTHER',256,256,[region(4,240,0,120,180),region(4,0,180,120,180,128,0)])
 asset('DUITRAP',256,512,[region(2,0,0,256,368)])
 asset('DUIRITUAL',256,512,[region(1,256,0,256,368)])

 icons=entries(0x290080,280);attrs=entries(0x290020,9);fonts=entries(0x290b70,111)
 colors=[]
 for i in range(16):
  b=rd(0x2be840+i*8,8);colors.append(tuple((min(255,b[j+3]*255//128)<<24)|(b[j+2]<<16)|(b[j+1]<<8)|b[j] for j in (0,4)))
 # Invert the composed card with destination-color blending. Row spans
 # follow the existing skin silhouette; no duplicate textures or VRAM.
 # The physical small back occupies record4 column2, row1. Its alpha
 # silhouette is independent of the two question-mark information skins.
 back=dotr_rh2.rgba_pixels(raw,records[4],True,True,False)
 canvases['BACKMASK']=(records[4].width,records[4].height,back)
 masks=[];mask_ranges=[]
 for name,sx,sy,w,h,pic in [('DUISMALL',0,0,120,180,layouts[0][6:8]),('DUISMALL',128,0,120,180,layouts[0][6:8]),('BACKMASK',240,180,120,180,None),('BACKMASK',240,180,120,180,None),('DUIFRAME',256,0,256,368,layouts[1][6:8]),('DUIFRAME',0,0,256,368,layouts[1][6:8])]:
  tw,th,pixels=canvases[name];start=len(masks);last={}
  for y in range(h):
   filled=[x for x in range(w) if pixels[((sy+y)*tw+sx+x)*4+3]]
   if pic and pic[1]<=y<pic[1]+(192 if w==256 else 96):filled+=list(range(pic[0],pic[0]+(192 if w==256 else 96)))
   current={}
   for _,group in itertools.groupby(enumerate(sorted(set(filled))),lambda pair:pair[1]-pair[0]):
    run=[x for _,x in group];lo,hi=run[0],run[-1]+1;key=(lo,hi)
    if key in last:
     index=last[key];masks[index][3]+=1
    else:index=len(masks);masks.append([lo,y,hi-lo,1])
    current[key]=index
   last=current
  mask_ranges.append([start,len(masks)-start])
 header='#pragma once\n#include <stdint.h>\n'
 header+='static const uint16_t duel_card_masks[][4]={'+','.join('{'+','.join(map(str,row))+'}' for row in masks)+'};\n'
 header+='static const uint16_t duel_card_mask_ranges[6][2]={'+','.join('{'+','.join(map(str,row))+'}' for row in mask_ranges)+'};\n'
 header+='static const uint32_t duel_ui_palette[256]={'+','.join(str(v)+'u' for v in assets[0]['palette'])+'};\n'
 header+='typedef struct {const char *path;unsigned width,height,bytes,crc,vq_palette;} duel_ui_asset_t;\n'
 header+=f'#define DUEL_UI_ASSET_COUNT {len(assets)}\n'
 header+='static const duel_ui_asset_t duel_ui_assets[]={'+','.join('{"'+a['path']+'",'+','.join(str(int(a[k]))+'u' for k in ('width','height','bytes','crc','vq_palette'))+'}' for a in assets)+'};\n'
 header+='typedef struct {unsigned texture,pad,u0,v0,u1,v1;} duel_ui_slice_t;\n'
 for name,typ,rows in [('duel_ui_icons','duel_ui_slice_t',icons),('duel_ui_attrs','duel_ui_slice_t',attrs),('duel_ui_fonts','duel_ui_slice_t',fonts),('duel_card_layout','uint16_t',layouts)]:
  suffix='[16]' if name=='duel_card_layout' else ''
  header+='static const '+typ+' '+name+'[]'+suffix+'={'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'};\n'
 header+='static const uint32_t duel_ui_colors[16][2]={'+','.join('{'+','.join(str(c)+'u' for c in row)+'}' for row in colors)+'};\n'
 header+='static const uint8_t duel_ui_margins[14][4]={'+','.join('{'+','.join(map(str,rd(0x2be9c0+4*i,4)))+'}' for i in range(14))+'};\n'
 def cstring(a):return rd(a,96).split(b'\0')[0].decode('ascii')
 surrender=[cstring(struct.unpack('<I',rd(0x291130+8*4,4))[0]),cstring(0x2bef6f),cstring(0x2bef73)]
 header+='static const char *const duel_surrender_labels[]={'+','.join(json.dumps(v) for v in surrender)+'};\n'
 bgra=rd(0x2be944,4)
 gray=(min(255,bgra[3]*255//128)<<24)|sum(min(255,bgra[2-k]*255//128)<<(16-8*k) for k in range(3))
 header+='static const uint32_t duel_surrender_dim='+str(gray)+'u;\n'
 write_changed(out/'generated/duel_ui_assets.h',header.encode())
 report=dict(elf_sha256=ELF_SHA,source_pins={**pins,**{p:PINS[p] for p in ['src/duel/szduel_cards.c','src/duel/szduel_unit.c']}},assets=assets,card_masks=masks,card_mask_ranges=mask_ranges,layouts=layouts,icons=icons,attributes=attrs,texture_bytes=sum(a['bytes'] for a in assets),limits=['Monster card skins admitted; spell/trap skins require later lesson assets','Native hand layout and camera; no retail card-motion claim'])
 write_changed(out/'duel-ui-provenance.json',(json.dumps(report,indent=2)+'\n').encode());print('DUEL UI ASSETS',report['texture_bytes'],'bytes',len(assets),'textures')
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path);a=p.parse_args();build(a.repo,a.disc,a.out)
