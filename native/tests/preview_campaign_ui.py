#!/usr/bin/env python3
"""Rasterize actual native campaign UI packets for offline review, not GPU proof."""
from math_provider import host_math_flags
import json,re,struct,subprocess,sys
from pathlib import Path
import numpy as np
from PIL import Image
native=Path(__file__).resolve().parents[1];sys.path.insert(0,str(native/'tools'))
from build_pvr_assets import spread
from maple_controls import PALETTE as maple_palette
out=Path(sys.argv[1]).resolve()
def function(text,name):
 m=re.search(r'^static [^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m,name
 end=text.index('{',m.start())+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]+'\n'
c=r'''
#include "dialogue.h"
#include "dialogue_assets.h"
#include "duel_ui_assets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
typedef struct {int id;} pvr_poly_hdr_t;
typedef struct {unsigned flags;float x,y,z,u,v;unsigned argb,oargb;} pvr_vertex_t;
#define PVR_CMD_VERTEX 1
#define PVR_CMD_VERTEX_EOL 2
static pvr_poly_hdr_t dialogue_headers[DIALOGUE_TEXTURE_COUNT],solid_header={0},kaiba_header={6},cards_headers[3],dialogue_maple_header={7};
static bool dialogue_resident=true,dialogue_ui_palette_resident=true,dialogue_kaiba_resident=true,dialogue_cards_resident=true;
static unsigned layer;static int current;static dialogue_state_t state;
const dialogue_state_t *dialogue_state(void) {return &state;}
unsigned dialogue_message_index(void) {return 0;}
static int pvr_prim(const void *p,size_t size) {
 if(size==sizeof(pvr_poly_hdr_t)) {current=((const pvr_poly_hdr_t *)p)->id;return 0;}
 assert(size==4*sizeof(pvr_vertex_t));const pvr_vertex_t *v=p;
 printf("{\"id\":%d,\"v\":[",current);
 for(unsigned i=0;i<4;++i) {
  assert(isfinite(v[i].x)&&isfinite(v[i].y)&&isfinite(v[i].z));
  assert(v[i].u>=0&&v[i].u<=1.01f&&v[i].v>=0&&v[i].v<=1.01f);
  printf("%s[%.6f,%.6f,%.8f,%.8f,%u]",i?",":"",v[i].x,v[i].y,v[i].u,v[i].v,v[i].argb);
 }
 puts("]}");return 0;
}
static void quad(const pvr_poly_hdr_t *h,float x,float y,float w,float height,float u0,float v0,float u1,float v1,uint32_t color) {
 assert(w>=0&&height>=0);float z=layer++;
 pvr_vertex_t v[4]={{.x=x,.y=y,.z=z,.u=u0,.v=v0,.argb=color},{.x=x+w,.y=y,.z=z,.u=u1,.v=v0,.argb=color},{.x=x,.y=y+height,.z=z,.u=u0,.v=v1,.argb=color},{.x=x+w,.y=y+height,.z=z,.u=u1,.v=v1,.argb=color}};
 pvr_prim(h,sizeof(*h));pvr_prim(v,sizeof(v));
}
static void rect(float x,float y,float w,float h,unsigned color) {quad(&solid_header,x,y,w,h,0,0,0,0,color);}
'''
title=(native/'src/renderer.c').read_text();src=(native/'src/renderer/dialogue_video.inc').read_text()
for name in ('white_alpha','gradient_quad','text_alpha'):c+=function(title,name)
for name in ('ui_sprite','ui_name_label','ui_gradient','ui_window','ui_decor','dialogue_glyph_index','dialogue_glyph','dialogue_window_text','dialogue_name_glyph','dialogue_name_width','dialogue_message_tinted','dialogue_message','dialogue_speaker_draw','dialogue_kaiba_draw','dialogue_deck_draw','dialogue_draw'):c+=function(src,name)
c+=r'''
int main(int argc,char **argv) {
 assert(argc>=2);for(unsigned i=0;i<DIALOGUE_TEXTURE_COUNT;++i)dialogue_headers[i].id=i+1;
 state.window_open=argc>2?atoi(argv[2]):100;assert(state.window_open<=100);
 state.phase=DIALOGUE_NAME;state.table=2;state.frame=20;state.column=6;state.row=2;
 state.name[0]=dialogue_grid_display[2][0];state.length=1;
 if(strcmp(argv[1],"name")!=0) {
  state.phase=DIALOGUE_PRACTICE;state.choice=strcmp(argv[1],"choice1")==0;state.duelistSlide[1]=1024;
  if(strcmp(argv[1],"simon")==0) {state.phase=DIALOGUE_TALK;state.talkSpeaker=2;state.talkStep=4;
   for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)state.unk5380[i][j]=128;
  }
 }
 if(strcmp(argv[1],"faction")==0)state.phase=DIALOGUE_FACTION;
 if(strcmp(argv[1],"deck")==0||strcmp(argv[1],"deck-turn")==0) {
  state.phase=DIALOGUE_DECK;state.deck_phase=1;state.choice=0;
  for(unsigned i=0;i<3;++i) {state.deck_choices[i]=12+i;state.deck_slide[i]=100;cards_headers[i].id=8+i;}
  if(strcmp(argv[1],"deck-turn")==0) {state.turn=1;state.turn_ticks=2;}
 }
 dialogue_draw();return 0;
}
'''
(out/'campaign-ui-capture.c').write_text(c)
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out/'generated'),str(out/'campaign-ui-capture.c'),'-lm','-o',str(out/'campaign-ui-capture')],check=True)
header=(out/'generated/dialogue_assets.h').read_text();provenance=json.loads((out/'dialogue-provenance.json').read_text())
def palette(name):return np.array([[(int(v.rstrip('u'))>>k)&255 for k in (16,8,0,24)] for v in re.search(name+r'\[\] = \{(.*?)\};',header)[1].split(',')],dtype=np.float64)
textures={}
for id,a in enumerate(provenance['assets'],1):
 w,h=a['width'],a['height'];side=min(w,h);raw=(out/'disc/ASSETS'/(a['name']+'.PVR')).read_bytes()
 y,x=np.mgrid[:h,:w];sy=np.array([spread(i) for i in range(side)]);address=(x//side if w>=h else y//side)*side*side+sy[y%side]+2*sy[x%side]
 data=np.frombuffer(raw,dtype=np.uint8)
 if a['format']=='PAL4':
  indices=(data[address//2]>>(4*(address%2)))&15
  rgba=palette('dialogue_palette')[indices]
  colors=np.array([[(c>>k)&255 for k in (16,8,0,24)] for c in maple_palette],dtype=float)
  textures[7]=colors[indices]
 elif a['format']=='PAL8':rgba=palette('selim_palette' if a['name']=='SELIM' else 'dialogue_ui_palette')[data[address]]
 else:
  word=np.frombuffer(raw,dtype='<u2')[address];rgba=np.stack([((word>>10)&31)*255//31,((word>>5)&31)*255//31,(word&31)*255//31,(word>>15)*255],axis=-1).astype(float)
 textures[id]=rgba
starter=json.loads((out/'starter-card-provenance.json').read_text())
for i,a in enumerate(starter['assets'][12:15]):
 w,h=256,512;y,x=np.mgrid[:h,:w];sy=np.array([spread(k) for k in range(w)])
 address=(y//w)*w*w+sy[y%w]+2*sy[x]
 word=np.frombuffer((out/'disc'/a['path'][4:]).read_bytes(),dtype='<u2')[address]
 textures[8+i]=np.stack([((word>>10)&31)*255//31,((word>>5)&31)*255//31,(word&31)*255//31,(word>>15)*255],axis=-1).astype(float)
reports=[]
for mode,percent in [('name',100),('name',48),('choice0',100),('choice1',100),('choice0',48),('simon',100),('deck',100),('deck-turn',100),('deck',48)]:
 commands=[json.loads(l) for l in subprocess.check_output([str(out/'campaign-ui-capture'),mode,str(percent)],text=True).splitlines()]
 y,x=np.mgrid[:480,:640];shade=((x//32+y//32)%2)*16+36;canvas=np.stack([shade,shade+12,shade+20],axis=-1).astype(float)
 for cmd in commands:
  v=np.array(cmd['v'],dtype=float);colors=np.array([[(int(a)>>k)&255 for k in (16,8,0,24)] for a in v[:,4]])
  x0=max(0,int(np.ceil(v[:,0].min()-.5)));x1=min(640,int(np.ceil(v[:,0].max()-.5)))
  y0=max(0,int(np.ceil(v[:,1].min()-.5)));y1=min(480,int(np.ceil(v[:,1].max()-.5)))
  if x0>=x1 or y0>=y1:continue
  yy,xx=np.mgrid[y0:y1,x0:x1];xx=xx+.5;yy=yy+.5;covered=np.zeros(xx.shape,dtype=bool)
  for inds in ([0,1,2],[2,1,3]):
   a,b,d=v[inds,:2];den=(b[1]-d[1])*(a[0]-d[0])+(d[0]-b[0])*(a[1]-d[1])
   if abs(den)<1e-8:continue
   wa=((b[1]-d[1])*(xx-d[0])+(d[0]-b[0])*(yy-d[1]))/den
   wb=((d[1]-a[1])*(xx-d[0])+(a[0]-d[0])*(yy-d[1]))/den;wc=1-wa-wb
   mask=(wa>=-1e-7)&(wb>=-1e-7)&(wc>=-1e-7)&~covered;covered|=mask
   weights=np.stack([wa,wb,wc],axis=-1);rgba=weights@colors[inds]
   if cmd['id']:
    tex=textures[cmd['id']];uv=weights@v[inds,2:4];th,tw=tex.shape[:2]
    ix=np.clip((uv[:,:,0]*tw).astype(int),0,tw-1);iy=np.clip((uv[:,:,1]*th).astype(int),0,th-1)
    if cmd['id']>=8:
     px=uv[:,:,0]*tw-.5;py=uv[:,:,1]*th-.5;ix=np.floor(px).astype(int);iy=np.floor(py).astype(int)
     fx=(px-ix)[:,:,None];fy=(py-iy)[:,:,None];x0i=np.clip(ix,0,tw-1);x1i=np.clip(ix+1,0,tw-1);y0i=np.clip(iy,0,th-1);y1i=np.clip(iy+1,0,th-1)
     sample=(tex[y0i,x0i]*(1-fx)+tex[y0i,x1i]*fx)*(1-fy)+(tex[y1i,x0i]*(1-fx)+tex[y1i,x1i]*fx)*fy
    else:sample=tex[iy,ix]
    rgba=rgba*sample/255
   alpha=rgba[:,:,3:4]/255;dest=canvas[y0:y1,x0:x1];dest[mask]=(rgba[:,:,:3]*alpha+dest*(1-alpha))[mask]
 path=out/f'campaign-{mode}-{percent}.png';Image.fromarray(np.clip(canvas,0,255).astype(np.uint8)).save(path)
 reports.append(dict(mode=mode,open=percent,quads=len(commands),path=str(path)))
 print('CAMPAIGN UI OFFLINE',mode,percent,'quads',len(commands))
(out/'campaign-ui-capture-report.json').write_text(json.dumps(dict(evidence='Actual C packets, software rasterizer; no PVR execution or PS2 screenshot comparison',frames=reports),indent=2)+'\n')
