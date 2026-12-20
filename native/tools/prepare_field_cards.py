#!/usr/bin/env python3
"""Bake native field cards or full-resolution starter-card composition into fixed ARGB1555 PVR surfaces."""
from pathlib import Path
import json,re,subprocess,sys,hashlib,zlib
import numpy as np
from build_pvr_assets import spread,write_changed
from pvr_vq_palette import decode as vq_decode
starter='--starter' in sys.argv[2:]
out=Path(sys.argv[1]).resolve();native=Path(__file__).resolve().parents[1]
width,height,face_w,face_h=(256,512,256,368) if starter else (128,256,120,180)
def function(text,name):
 m=re.search(r'^static [^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m,name
 end=text.index('{',m.start())+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]+'\n'
ui=json.loads((out/'duel-ui-provenance.json').read_text());tr=json.loads((out/'tutorial-text-provenance.json').read_text())
cards=sorted({p['card'] for p in tr['pictures'] if p['card']!=683})
starter_assets=[]
if starter:
 text=(out/'generated/dialogue_assets.h').read_text()
 rows=re.findall(r'\{"(/cd/ASSETS/DECK\d+.PVR)",(\d+)u,(\d+)u,128,128,2,0\}',text)
 leaders=list(map(int,re.search(r'dialogue_deck_leaders\[\] = \{([^}]+)',(out/'generated/dialogue_data.h').read_text())[1].replace('u','').split(',')))
 assert len(rows)==len(leaders)==17
 starter_assets=list(zip(leaders,rows));cards=leaders

c='''#include "duel_ui.h"
#include "tutorial_assets.h"
#include "duel_ui_assets.h"
#include <stdio.h>
#include <stdlib.h>
typedef struct {unsigned id;} pvr_poly_hdr_t;
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT],tutorial_headers[1+TUTORIAL_PICTURE_COUNT],duel_invert_header={98},duel_additive_header={96},maple_header={99};
static bool practice_picture_live[TUTORIAL_PICTURE_COUNT];
#define tutorial_font_header tutorial_headers[0]
#define practice_picture_header(i) (assert(practice_picture_live[(i)]), &tutorial_headers[(i)+1])
CardConstInfo *SzDuel_GetCardConstInfo(s32 card){return (CardConstInfo *)(gSzDuel_CardConstInfo+20*card);}
static void quad(const pvr_poly_hdr_t *h,float x,float y,float w,float height,float u0,float v0,float u1,float v1,uint32_t color) {
 printf("[%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%u]\\n",h->id,x,y,w,height,u0,v0,u1,v1,color);
}
'''
for name in ('tutorial_message','tutorial_text_scaled'):c+=function((native/'src/renderer/practice_video.inc').read_text(),name)
if starter:
 c=c.replace('#include "duel_ui.h"','#include "duel_ui.h"\n#include "dialogue_assets.h"\n#include "dialogue_data.h"')
 c=c.replace('static const tutorial_message_t *tutorial_message(unsigned id) {','''static const tutorial_message_t *tutorial_message(unsigned id) {
  for(unsigned k=0;k<17;++k)if(id==dialogue_deck_leaders[k]+0x140u) {
   const dialogue_message_t *d=&dialogue_messages[DIALOGUE_CARD_NAME_INDEX+k];
   static tutorial_message_t name;name.width=d->width;return &name;
  }''')
 c=c.replace('static void tutorial_text_scaled(unsigned id,float x,float y,float sx,float sy,uint32_t color) {','''static void tutorial_text_scaled(unsigned id,float x,float y,float sx,float sy,uint32_t color) {
  for(unsigned k=0;k<17;++k)if(id==dialogue_deck_leaders[k]+0x140u) {
   const dialogue_message_t *d=&dialogue_messages[DIALOGUE_CARD_NAME_INDEX+k];pvr_poly_hdr_t font={97};
   for(unsigned j=0;j<d->count;++j) {
    const dialogue_glyph_t *g=&dialogue_glyphs[d->start+j];
    float u=g->glyph%(DIALOGUE_FONT_WIDTH/24)*24,v=g->glyph/(DIALOGUE_FONT_WIDTH/24)*24;
    quad(&font,x+g->x*sx,y+g->y*sy,g->width*sx,22*sy,u/DIALOGUE_FONT_WIDTH,v/DIALOGUE_FONT_HEIGHT,
     (u+g->width)/DIALOGUE_FONT_WIDTH,(v+22)/DIALOGUE_FONT_HEIGHT,color);
   }return;
  }''')
for name in ('duel_sprite','duel_slice','duel_digits','duel_picture','duel_invert_card','duel_card_tinted','duel_detailed_card'):c+=function((native/'src/renderer/duel_video.inc').read_text(),name)
if starter:
 start=c.index('static void duel_picture(');end=c.index('static void duel_invert_card(',start)
 c=c[:start]+'static void duel_picture(unsigned card,float x,float y,float w,float h,uint32_t color) {pvr_poly_hdr_t h0={1000+card};quad(&h0,x,y,w,h,0,0,1,1,color);}' + c[end:]
c+='''int main(int argc,char **argv){assert(argc==2);
 for(unsigned i=0;i<DUEL_UI_ASSET_COUNT;++i)duel_ui_headers[i].id=i+1;
 for(unsigned i=0;i<=TUTORIAL_PICTURE_COUNT;++i)tutorial_headers[i].id=i+100;
 for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)practice_picture_live[i]=true;
 duel_card_tinted(atoi(argv[1]),0,false,false,0,0,0,120,180,0xffffffff);return 0;}
'''
if starter:c=c.replace('duel_card_tinted(atoi(argv[1]),0,false,false,0,0,0,120,180,0xffffffff)',
                     'duel_detailed_card(atoi(argv[1]),0,false,0xffffffff)')
p=out/'field-card-compose.c';p.write_text(c)
sys.path.insert(0,str(native/'tests'))
from math_provider import host_math_flags
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),str(out/'generated/data_tables.c'),'-lm','-o',str(out/'field-card-compose')],check=True)
header=(out/'generated/tutorial_assets.h').read_text();fontpal=[int(v[:-1]) for v in header.split('tutorial_palette[16]={')[1].split('}')[0].split(',')]
specs=[(i+1,a['path'],a['width'],a['height'],a['palette']) for i,a in enumerate(ui['assets'])]
specs+=[(100,'/cd/ASSETS/TUTOFONT.PVR',tr['width'],tr['height'],True)]+[(i+101,p['path'],128,128,None) for i,p in enumerate(tr['pictures'])]
if starter:
 specs += [(1000+card,row[0],128,128,None) for card,row in starter_assets]
 dh=(out/'generated/dialogue_assets.h').read_text()
 dw=int(re.search(r'DIALOGUE_FONT_WIDTH (\d+)',dh)[1]);ht=int(re.search(r'DIALOGUE_FONT_HEIGHT (\d+)',dh)[1])
 talkpal=list(map(int,re.search(r'dialogue_palette\[\] = \{([^}]+)',dh)[1].replace('u','').split(',')))
 specs += [(97,'/cd/ASSETS/TALKFONT.PVR',dw,ht,True)]
textures={};vq_paths={a['path'] for a in ui['assets']+tr['pictures'] if a.get('vq_palette')}
def offsets(w,h):
 side=min(w,h);x=np.arange(w)[None,:];y=np.arange(h)[:,None]
 return (x//side if w>=h else y//side)*side*side+np.array([spread(int(v%side)) for v in range(h)])[:,None]+2*np.array([spread(int(v%side)) for v in range(w)])[None,:]
for ident,path,w,h,pal in specs:
 data=(out/'disc'/path[4:]).read_bytes();data=vq_decode(data) if path in vq_paths else data
 raw=np.frombuffer(data,dtype=np.uint8 if pal else '<u2');off=offsets(w,h)
 if pal:
  ix=(raw[off//2]>>(4*(off%2)))&15 if pal is True else raw[off]
  v=np.array((talkpal if ident==97 else fontpal) if pal is True else pal,dtype=np.uint32)[ix]
  rgba=np.stack(((v>>16)&255,(v>>8)&255,v&255,v>>24),axis=-1)
 else:
  v=raw[off];rgba=np.stack((((v>>10)&31)*255//31,((v>>5)&31)*255//31,(v&31)*255//31,(v>>15)*255),axis=-1)
 if ident>=101:rgba[:,:,3]=255
 textures[ident]=rgba.astype(np.uint32)
assets=[];pixel_count=0
surface_w,surface_h=(width,height) if starter else (width//2,height//2)
off=offsets(surface_w,surface_h)
for card in cards:
 commands=[json.loads(s) for s in subprocess.check_output([str(out/'field-card-compose'),str(card)],text=True).splitlines()]
 rgba=np.zeros((height,width,4),dtype=np.uint32)
 for ident,x,y,w,h,u0,v0,u1,v1,color in commands:
  if not w or not h:continue
  assert ident!=98
  x0=max(0,int(np.ceil(x-.5)));x1=min(face_w,int(np.ceil(x+w-.5)))
  y0=max(0,int(np.ceil(y-.5)));y1=min(face_h,int(np.ceil(y+h-.5)))
  xx=np.arange(x0,x1)+.5;yy=np.arange(y0,y1)+.5;tex=textures[ident];th,tw=tex.shape[:2]
  tx=np.clip(((u0+(xx-x)/w*(u1-u0))*tw).astype(int),0,tw-1);ty=np.clip(((v0+(yy-y)/h*(v1-v0))*th).astype(int),0,th-1)
  src=tex[ty[:,None],tx[None,:]]*np.array([(color>>16)&255,(color>>8)&255,color&255,color>>24],dtype=np.uint32)//255
  if ident>=101:src[:,:,3]=255
  a=src[:,:,3,None];dst=rgba[y0:y1,x0:x1]
  dst[:,:,:3]=(src[:,:,:3]*a+dst[:,:,:3]*(255-a))//255
  dst[:,:,3]=src[:,:,3]+dst[:,:,3]*(255-src[:,:,3])//255
 words=((rgba[:,:,3]>=128).astype(np.uint16)<<15)|((rgba[:,:,0].astype(np.uint16)>>3)<<10)|((rgba[:,:,1].astype(np.uint16)>>3)<<5)|(rgba[:,:,2].astype(np.uint16)>>3)
 # The opaque card silhouette survives quantization; padding remains clear.
 assert np.all(words[face_h:]==0) and np.all(words[:,face_w:]==0)
 # Field cards are small in world space. Amortize their artwork residency
 # over both players' full boards, keeping the same normalized content UVs.
 if not starter:words=words[1::2,1::2]
 payload=np.zeros(surface_w*surface_h,dtype='<u2');payload[off]=words
 raw=payload.tobytes();assert np.array_equal(np.frombuffer(raw,dtype='<u2')[off],words)
 name=f'{"SCD" if starter else "FCRD"}{card:03}.PVR';write_changed(out/'disc/ASSETS'/name,raw)
 assets.append(dict(card=card,path='/cd/ASSETS/'+name,bytes=len(raw),crc=zlib.crc32(raw),sha256=hashlib.sha256(raw).hexdigest(),quads=len(commands)))
 pixel_count+=face_w*face_h
h='#pragma once\n#include <stdint.h>\n#define FIELD_CARD_COUNT '+str(len(assets))+'u\n'
if not starter:h+=f'#define FIELD_CARD_WIDTH {surface_w}u\n#define FIELD_CARD_HEIGHT {surface_h}u\n'
h+='typedef struct {unsigned card;const char *path;unsigned bytes,crc;} field_card_asset_t;\nstatic const field_card_asset_t field_cards[]={'+','.join('{'+str(a['card'])+',"'+a['path']+'",'+str(a['bytes'])+'u,'+str(a['crc'])+'u}' for a in assets)+'};\n'
if starter:
 h=h.replace('FIELD_CARD_COUNT','STARTER_CARD_COUNT').replace('field_card_asset_t','starter_card_asset_t').replace('field_cards','starter_cards')
write_changed(out/('generated/starter_card_assets.h' if starter else 'generated/field_card_assets.h'),h.encode())
report={'assets':assets,'format':f'ARGB1555 twiddled{surface_w}x{surface_h}','composition':('Detailed source-size 256x368 card compositor; scale once at display; original leader names and frame' if starter else 'Native field-card composition reduced offline using point sampling; same card UVs'),'source_files':{str(p.relative_to(native)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (native/'src/renderer/duel_video.inc',native/'src/renderer/practice_video.inc')},'limits':['Native composition, not retail GPU pixel parity','Card stats are base values; terrain/effect revisions are not baked']}
write_changed(out/('starter-card-provenance.json' if starter else 'field-card-provenance.json'),(json.dumps(report,indent=2)+'\n').encode())
print(f'FIELD CARD ASSETS PASS cards={len(cards)} composed_pixels={pixel_count} transparent_padding=1 twiddle_roundtrip=1 format=ARGB1555 runtime_quads_per_card=1')
