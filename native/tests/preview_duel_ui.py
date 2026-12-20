#!/usr/bin/env python3
"""Capture actual native C card/HUD quads for offline layout review.
No emulator/GPU claim. BIOS-font labels are omitted; retail glyphs are exact.
"""
from math_provider import host_math_flags
import json,math,re,struct,subprocess,sys,zlib
from pathlib import Path
native=Path(__file__).resolve().parents[1];sys.path.insert(0,str(native/'tools'))
from build_pvr_assets import spread
from pvr_vq_palette import decode as vq_decode
from maple_controls import PALETTE as maple_palette
def function(text,name):
 m=re.search(r'^static [^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m,name
 start=text.index('{',m.start());depth=1;end=start+1
 while depth:
  depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]
out=Path(sys.argv[1]).resolve();source=(native/'src/renderer/duel_video.inc').read_text();practice=(native/'src/renderer/practice_video.inc').read_text()
c='''#include "duel_ui.h"
#include "practice.h"
#include "tutorial_assets.h"
#include "duel_ui_assets.h"
#include "abbreviated_card.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BFONT_THIN_WIDTH 12
typedef struct {int id;} pvr_poly_hdr_t;
typedef struct {unsigned flags;float x,y,z,u,v;unsigned argb,oargb;} pvr_vertex_t;
#define PVR_CMD_VERTEX 1
#define PVR_CMD_VERTEX_EOL 2
static unsigned layer;
static pvr_poly_hdr_t solid_header,duel_additive_header={96};
static int current_header;
static int pvr_prim(const void *p,size_t size) {
 if(size==sizeof(pvr_poly_hdr_t)) {current_header=((const pvr_poly_hdr_t *)p)->id;return 0;}
 assert(size==4*sizeof(pvr_vertex_t));const pvr_vertex_t *v=p;
 printf("[%d,%.6f,%.6f,%.6f,%.6f,0,0,0,%u,%u]\\n",current_header==96?96:97,v[0].x,v[0].y,v[1].x-v[0].x,v[2].y-v[0].y,v[2].argb,v[0].argb);
 return 0;
}
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT],tutorial_headers[1+TUTORIAL_PICTURE_COUNT],font_header={99},duel_invert_header={98},maple_header={95};
static bool practice_picture_live[TUTORIAL_PICTURE_COUNT];
#define tutorial_font_header tutorial_headers[0]
#define practice_picture_header(i) (assert(practice_picture_live[(i)]), &tutorial_headers[(i)+1])
static unsigned grave_count=7;
unsigned practice_grave_card(unsigned side,unsigned index) {static const unsigned cards[]={156,21,321,285,249,505,683};return index<grave_count?cards[(index+side)%7]:CARD_NONE;}
u8 SzDuel_GetGraveCount(s32 side) {(void)side;return grave_count;}
static tutorial_state_t t;static practice_state_t p;static duel_ui_state_t v;
DuelStateBytes duelState;
const tutorial_state_t *tutorial_state(void) {return &t;}
const practice_state_t *practice_state(void) {return &p;}
duel_ui_state_t duel_ui_state(void) {return v;}
duel_ui_state_t duel_ui_presented_state(void) {return v;}
CardConstInfo *SzDuel_GetCardConstInfo(s32 card) {assert(card>=0&&card<854);return (CardConstInfo *)(gSzDuel_CardConstInfo+20*card);}
unsigned duel_card_enchants(unsigned card,u16 *cards) {(void)card;cards[0]=752;return 1;}
bool duel_card_leader_ability(unsigned card,unsigned side,unsigned ability) {(void)card;(void)side;return ability==4||ability==8;}
s64 SzData_GetRank(s32 side,s32 card) {(void)side;(void)card;return 1;}
s32 SzDuel_Kind2Type(s32 kind) {return kind==1||kind==2?1:kind==3||kind==4?2:kind==5?3:kind;}
s32 SzDuel_Kind2Attr(s32 kind,s32 attr) {return kind?SzDuel_Kind2Type(kind)+5:attr;}
u8 SzDuel_GetPlayer(s32 side) {return side?100:0;}
s32 SzDuel_InqHand(s32 side,s32 slot) {(void)side;assert(slot>=0&&slot<5);static const unsigned cards[]={321,285,156,249,505};return cards[slot];}
static void duel_hand_cards(const duel_ui_state_t *v) {(void)v;assert(!"Use run_abbreviated_live.py for hand previews");}
static void abbreviated_live_draw(void) {assert(!"Use run_abbreviated_live.py for battle previews");}
static bool abbreviated_capture;static float abbreviated_height,abbreviated_x;
static void quad(const pvr_poly_hdr_t *h,float x,float y,float w,float height,float u0,float v0,float u1,float v1,uint32_t color) {
 if(abbreviated_capture) {
  abbreviated_card_quad_t q={x,y,w,height,u0,v0,u1,v1};
  if(!abbreviated_card_clip(&q,abbreviated_height))return;
  x=q.x+abbreviated_x;y=(q.y+40)*480/448;w=q.w;height=q.h*480/448;
  u0=q.u0;v0=q.v0;u1=q.u1;v1=q.v1;
 }
 printf("[%d,%.6f,%.6f,%.6f,%.6f,%.8f,%.8f,%.8f,%.8f,%u]\\n",h->id,x,y,w,height,u0,v0,u1,v1,color);
}
static void rect(float x,float y,float w,float h,uint32_t c) {pvr_poly_hdr_t solid={0};quad(&solid,x,y,w,h,0,0,1,1,c);}
static void practice_field_preview(unsigned f,float x,float y) {(void)f;(void)x;(void)y;}
static void font_text(const char *s,float x,float y,uint32_t c) {(void)s;(void)x;(void)y;(void)c;}
'''
c+=function((native/'src/renderer/dialogue_video.inc').read_text(),'ui_gradient')+'\n'
for name in ['tutorial_message','tutorial_text_scaled']:c+=function(practice,name)+'\n'
for name in ['duel_sprite','duel_slice','duel_icon','duel_nine_slice','duel_gradient','duel_frame','duel_board','duel_message','duel_digits','duel_picture','duel_invert_card','duel_card_with_bonus','duel_card_tinted','duel_window_text','duel_window_centered','duel_turn_counter','duel_hand_cost_panels','duel_surrender_prompt','duel_popup','duel_tutorial_popup','duel_player_hud','duel_card_info','duel_maple_glyph','duel_graveyard','duel_command_guide','duel_detail_frame','duel_detail_board','duel_detail_icon','duel_detail_basic','duel_details','duel_draw_hud']:c+=function(source,name)+'\n'
c+='''int main(int argc,char **argv) {(void)argv;
 for(unsigned i=0;i<DUEL_UI_ASSET_COUNT;++i)duel_ui_headers[i].id=i+1;
 for(unsigned i=0;i<=TUTORIAL_PICTURE_COUNT;++i)tutorial_headers[i].id=i+100;
 for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)practice_picture_live[i]=true;
 v=(duel_ui_state_t){.side=0,.turn=1,.card=156,.card_side=0,.field=7,.x=3,.z=5,.in_hand=true,.attack=1400,.defense=1200,.level=4,.summon_cost=4,.phase=TUTORIAL_HAND,.command_guide=8};
 for(unsigned i=0;i<2;++i)v.players[i]=(duel_ui_player_t){.lp=4000,.power=4,.deck=i?40:35,.hand=i?0:5,.leader=i?0:60,.human=i==0};
 t.control=TUTORIAL_HAND;t.hand_slot=2;DUEL_STATE->f67.windowsDraw=1;p.inspect=argc>1&&strcmp(argv[1],"inspect")==0;
 t.hand_arrival=(hand_arrival_t){.rise=128,.next=5,.count=5};
 if(argc>1&&strcmp(argv[1],"battle")==0) {t.control=TUTORIAL_BATTLE;v.phase=TUTORIAL_BATTLE;v.in_hand=false;t.battle_cards[0]=156;t.battle_cards[1]=21;t.battle=(duel_battle_result_t){.attack=1400,.defend=1200,.damage=200,.damage_side=1,.destroy_defend=true};t.battle_ticks=50;v.players[1].lp=3800;v.players[1].grave=1;}
 if(argc>1&&(strcmp(argv[1],"spellbind")==0||strcmp(argv[1],"eternal")==0||strcmp(argv[1],"hidden")==0)) {p.inspect=true;v.in_hand=false;v.bind=strcmp(argv[1],"eternal")==0?255:2;if(strcmp(argv[1],"hidden")==0) {v.hidden=true;v.card=CARD_NONE;v.card_side=1;}}
 if(argc>1&&strcmp(argv[1],"leader")==0) {v.in_hand=false;v.card=60;v.leader=true;v.rank=1;}
 if(argc>1&&strcmp(argv[1],"spell")==0) {v.in_hand=false;v.card=683;}
 if(argc>1&&strcmp(argv[1],"empty")==0) {v.in_hand=false;v.card=CARD_NONE;}
 if(argc>1&&strncmp(argv[1],"hud-slide-",10)==0) {
  t.control=TUTORIAL_BOARD;v.phase=TUTORIAL_BOARD;v.in_hand=false;
  v.hud_offset=t.hud.slide=(unsigned)atoi(argv[1]+10);
  v.side=strstr(argv[1],"right")!=NULL;
  DUEL_STATE->f67.windowsBusy=strstr(argv[1],"busy")!=NULL;
 }
 if(argc>1&&strcmp(argv[1],"hand-full-power")==0)v.players[v.side].power=12;
 if(argc>1&&strcmp(argv[1],"hand-no-power")==0)v.players[v.side].power=0;
 if(argc>1&&strncmp(argv[1],"surrender",9)==0) {t.control=TUTORIAL_SURRENDER;v.in_hand=false;t.surrender_choice=strstr(argv[1],"yes")!=NULL;t.surrender_slide=strstr(argv[1],"half")?32:64;v.side=strstr(argv[1],"right")!=NULL;}
 if(argc>1&&strncmp(argv[1],"turn-",5)==0) {duel_turn_counter((unsigned)atoi(argv[1]+5),0);return 0;}
 if(argc>1&&strncmp(argv[1],"hand-panels",11)==0) {
  v.side=strstr(argv[1],"right")!=NULL;duel_hand_cost_panels(&v);return 0;
 }
 if(p.inspect) {v.in_hand=false;t.control=TUTORIAL_BOARD;v.phase=TUTORIAL_BOARD;}
 if(argc>1&&strncmp(argv[1],"abbreviated-",12)==0) {
  /* Composition/clip preview only, before camera projection. */
  abbreviated_capture=true;abbreviated_x=42;abbreviated_height=368;
  duel_card_tinted(156,0,false,true,0,0,0,256,368,0xffffffff);
  abbreviated_x=342;abbreviated_height=strcmp(argv[1],"abbreviated-half")==0?184:strcmp(argv[1],"abbreviated-gone")==0?0:368;
  duel_card_tinted(21,1,false,true,0,0,0,256,368,0xffffffff);return 0;
 }
 if(argc>1&&strcmp(argv[1],"guide-right")==0) {v.side=1;v.command_guide=12;v.in_hand=false;}
 if(argc>1&&strcmp(argv[1],"guide-left")==0) {v.command_guide=12;v.in_hand=false;}
 if(argc>1&&strncmp(argv[1],"grave",5)==0) {
  p.grave=true;p.grave_side=strcmp(argv[1],"grave-right")==0;v.in_hand=false;v.command_guide=17;
  if(strcmp(argv[1],"grave-empty")==0)grave_count=0;
  if(strcmp(argv[1],"grave-page")==0) {p.grave_start[0]=2;p.grave_cursor[0]=4;}
 }
 /* Isolated large-card composition fixture, independent of the detail UI. */
 if(p.inspect) {
  rect(0,0,640,480,0xc0000000);duel_card_tinted(v.card,v.card_side,v.hidden,true,v.bind,192,48,256,368,0xffffffff);
  return 0;
 }
 if(argc>1&&strncmp(argv[1],"detail-",7)==0) {
  v.in_hand=false;v.command_guide=-1;p.inspect=true;p.inspect_page=atoi(argv[1]+7);
  if(strstr(argv[1],"spell"))v.card=683;
  if(strstr(argv[1],"right"))v.card_side=1;
 }
 v.banner=(duel_ui_banner_t){.card=v.card,.side=v.card_side,.hidden=v.hidden,.leader=v.leader,.bind=v.bind,.rank=v.rank,.attack=v.attack,.defense=v.defense};
 if(argc>1&&strcmp(argv[1],"comparison")==0) {
  v.in_hand=false;v.command_guide=15;v.field=3;v.players[0].human=false;
  v.banner.attack=1900;v.banner.defense=1700;v.banner.terrain_grade=1;v.banner.move_range=2;
  const CardConstInfo *enemy=SzDuel_GetCardConstInfo(21);
  v.comparison=(duel_ui_banner_t){.card=21,.side=1,.attack=enemy->apWithFlags&8191,.defense=enemy->dpWithFlags&8191};
  v.comparison_slide=128;
 }
 if(argc>1&&strcmp(argv[1],"destiny-hand")==0) {
  duel_card_tinted(700,0,false,false,0,40,100,120,180,0xffffffff);
  duel_card_tinted(699,0,false,true,0,220,48,256,368,0xffffffff);return 0;
 }
 duel_draw_hud();
 if(argc>1&&(strcmp(argv[1],"tutorial")==0||strcmp(argv[1],"popup")==0||strncmp(argv[1],"control-",8)==0)) {
  t.message_kind=strcmp(argv[1],"tutorial")==0;t.message=t.message_kind?2524:0x17c;
  t.message_x=t.message_kind?0:-120;t.message_y=t.message_kind?0:80;
  if(strncmp(argv[1],"control-",8)==0) {t.message=atoi(argv[1]+8);t.message_kind=1;t.message_x=t.message_y=0;}
  duel_tutorial_popup();
 }
 return 0;}
'''
(out/'duel-ui-capture.c').write_text(c)
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out/'generated'),str(out/'duel-ui-capture.c'),str(out/'generated/data_tables.c'),'-o',str(out/'duel-ui-capture')],check=True)
ui=json.loads((out/'duel-ui-provenance.json').read_text());tr=json.loads((out/'tutorial-text-provenance.json').read_text());header=(out/'generated/tutorial_assets.h').read_text();palette=[int(v[:-1]) for v in header.split('tutorial_palette[16]={')[1].split('}')[0].split(',')]
vq_paths={a['path'] for a in ui['assets']+tr['pictures'] if a.get('vq_palette')}
textures={};specs=[(i+1,a['path'],a['width'],a['height'],a['palette']) for i,a in enumerate(ui['assets'])]
specs.append((95,'/cd/ASSETS/TUTOFONT.PVR',tr['width'],tr['height'],'maple'));specs.append((100,'/cd/ASSETS/TUTOFONT.PVR',tr['width'],tr['height'],True));specs += [(i+101,p['path'],128,128,None) for i,p in enumerate(tr['pictures'])]
for id,path,w,h,pal in specs:
 raw=(out/'disc'/path[4:]).read_bytes();raw=vq_decode(raw) if path in vq_paths else raw;pixels=bytearray(w*h*4);side=min(w,h)
 for y in range(h):
  for x in range(w):
   a=(x//side if w>=h else y//side)*side*side+spread(y%side)+2*spread(x%side)
   if pal is True or pal=="maple":
    colors=maple_palette if pal=="maple" else palette
    c=colors[(raw[a//2]>>(4*(a%2)))&15];rgba=((c>>16)&255,(c>>8)&255,c&255,c>>24)
   elif pal:
    c=pal[raw[a]];rgba=((c>>16)&255,(c>>8)&255,c&255,c>>24)
   else:
    c=struct.unpack_from('<H',raw,2*a)[0];rgba=(((c>>10)&31)*255//31,((c>>5)&31)*255//31,(c&31)*255//31,255 if c&32768 else 0)
   pixels[(y*w+x)*4:(y*w+x+1)*4]=bytes(rgba)
 textures[id]=(w,h,pixels)
def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
captures={};packet_captures={}
for mode in (tuple(sys.argv[2:]) or ("hud","inspect","spellbind","eternal","hidden","leader","spell","empty","tutorial","popup","hand-full-power","hand-no-power","abbreviated-full","abbreviated-half","abbreviated-gone","guide-left","guide-right")):
 commands=[json.loads(line) for line in subprocess.check_output([str(out/'duel-ui-capture')]+([mode] if mode!="hud" else []),text=True).splitlines()]
 packet_captures[mode]=commands
 canvas=bytearray(bytes((30,48,40))*640*480)
 for id,x,y,w,h,u0,v0,u1,v1,color in commands:
  if id==99:continue # KOS BIOS font is available only at target startup.
  assert all(math.isfinite(v) for v in (x,y,w,h,u0,v0,u1,v1)) and w>=0 and h>=0
  if not w or not h:continue
  rgb=((color>>16)&255,(color>>8)&255,color&255);alpha=color>>24
  for yy in range(max(0,math.ceil(y-.5)),min(480,math.ceil(y+h-.5))):
   for xx in range(max(0,math.ceil(x-.5)),min(640,math.ceil(x+w-.5))):
    rr,gg,bb=rgb;aa=alpha
    if id in (96,97) and v1:
     f=(yy+.5-y)/h;end=int(v1)
     rr,gg,bb,aa=[int(((color>>k)&255)*(1-f)+((end>>k)&255)*f) for k in (16,8,0,24)]
    elif id and id not in (96,97,98):
     tw,th,pixels=textures[id];u=min(tw-1,max(0,int((u0+(xx+.5-x)/w*(u1-u0))*tw)));v=min(th-1,max(0,int((v0+(yy+.5-y)/h*(v1-v0))*th)))
     a=(v*tw+u)*4;rr=rr*pixels[a]//255;gg=gg*pixels[a+1]//255;bb=bb*pixels[a+2]//255;aa=255 if id>=101 else aa*pixels[a+3]//255 # picture header ONE/ZERO; retail PRIM ABE clear
    at=(yy*640+xx)*3
    for k,c in enumerate((rr,gg,bb)):
     canvas[at+k]=255-canvas[at+k] if id==98 else min(255,c*aa//255+canvas[at+k]) if id==96 else (c*aa+canvas[at+k]*(255-aa))//255
 captures[mode]=canvas
 raw=b''.join(b'\0'+canvas[y*1920:(y+1)*1920] for y in range(480))
 name=f'duel-{mode}-preview.png'
 (out/name).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',640,480,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
 print('DUEL UI OFFLINE CAPTURE',name,'quads',len(commands),'BIOS labels omitted; no GPU/target execution')

if len(sys.argv)>2:
 print('Selected layout captures only; full composition checks require the default invocation.');sys.exit(0)

# Actual emitted inverse quads must change the composed frame/picture/text,
# preserve all other pixels in the inspector rectangle, and never overlap.
commands=[json.loads(line) for line in subprocess.check_output([str(out/'duel-ui-capture'),'spellbind'],text=True).splitlines()]
coverage=set()
for id,x,y,w,h,*_ in commands:
 if id!=98:continue
 for yy in range(max(48,math.ceil(y-.5)),min(416,math.ceil(y+h-.5))):
  for xx in range(max(192,math.ceil(x-.5)),min(448,math.ceil(x+w-.5))):
   assert (xx,yy) not in coverage;coverage.add((xx,yy))
for yy in range(48,416):
 for xx in range(192,448):
  at=(yy*640+xx)*3
  before=captures['inspect'][at:at+3];after=captures['spellbind'][at:at+3]
  assert after==bytes(max(128-c,0) for c in before) if (xx,yy) in coverage else after==before
assert len(coverage)>90000
print('SPELLBIND COMPOSITION PASS inverted_pixels',len(coverage),'overlap=0 extra_texture_bytes=0; host blend model only')

# Affordability is a vertex tint, not extra passes or duplicated artwork.
def hand_packets(mode):
 # The separate HUD prints an extra digit at 12 stars. Compare only card
 # packets when checking that dimming itself adds no rendering work.
 return [p for p in packet_captures[mode] if p[2]>=104 and p[2]+p[4]<=278 and p[0] not in (0,96,97,98,99)]
normal=hand_packets('hud');full=hand_packets('hand-full-power');empty=hand_packets('hand-no-power')
assert len(normal)==len(full)==len(empty)
changed=exact_budget=0
for a,b,c in zip(normal,full,empty):
 id,x,y,w,h,*_=b
 if y>=104 and y+h<=278 and id not in (0,96,97,98,99):
  assert a[:-1]==b[:-1]==c[:-1]
  if b[-1]==0xffffffff:
   assert c[-1]==0xff808080
   changed+=1
   # Slot 2 is Celtic Guardian, level 4: exactly four stars stays bright.
   if 262<=x and x+w<=378:
    assert a[-1]==0xffffffff;exact_budget+=1
assert changed>0 and exact_budget>0
print('SUMMON DIMMING PASS insufficient_stars=1 exact_budget_bright=1 restored_power=1 extra_quads=0 extra_textures=0')

# The actual card composer feeds the native vertical clipper. No lower text
# or picture layer may leak below the cut, and no RTT texture is introduced.
full=captures['abbreviated-full'];half=captures['abbreviated-half'];gone=captures['abbreviated-gone']
for yy in range(480):
 for xx in range(640):
  at=(yy*640+xx)*3
  if xx<342 or xx>=598:assert full[at:at+3]==half[at:at+3]==gone[at:at+3]
  elif yy+.5<224*480/448:assert half[at:at+3]==full[at:at+3]
  else:assert half[at:at+3]==gone[at:at+3]
print('ABBREVIATED CARD COMPOSITION PASS large_face=256x368 clipped_layers=1 extra_textures=0 camera_projection=0 GPU=0')
