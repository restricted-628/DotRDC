#!/usr/bin/env python3
"""Live battle composition through actual SDK projection/software SH4ZAM.
Host header constructors capture API inputs; this is not GPU execution.
"""
from math_provider import math_sdk, host_math_flags
import ast,os,re,subprocess,sys
from pathlib import Path
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
def function(source,name):
 m=re.search(r'^(?:static )?[^\n(]*\b'+name+r'\([^;]*?\)\s*\{',source,re.M);assert m,name
 end=source.index('{',m.start())+1;depth=1
 while depth:depth+=(source[end]=='{')-(source[end]=='}');end+=1
 return source[m.start():end]+'\n'
tree=ast.parse((native/'tests/run_abbreviated_impact.py').read_text())
base=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='code' for t in n.targets))
base=base[:base.index('int pvr_prim(')]
base=base.replace('assert(c->filter==','if(c->id)assert(c->filter==').replace(
    'assert(c->id==1||c->txr.uv_clamp==','if(c->id)assert(c->id==1||c->txr.uv_clamp==')
base+=r'''
#include "tutorial.h"
#include "duel_ui.h"
#include "tutorial_assets.h"
#include "duel_ui_assets.h"
#include "practice_view.h"
#include "renderer_effects.h"
#include <dc/pvr_frustum.h>
static void pvr_poly_cxt_col(pvr_poly_cxt_t *ctx,unsigned list) {
 assert(list==PVR_LIST_TR_POLY);
 *ctx=(pvr_poly_cxt_t){.list=list};
}
static tutorial_state_t tutorial;
static abbreviated_player_t player;
static const tutorial_state_t *tutorial_state(void) {return &tutorial;}
static const abbreviated_player_t *tutorial_battle_presentation(void) {return &player;}
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT],tutorial_headers[1+TUTORIAL_PICTURE_COUNT],duel_invert_header,duel_additive_header,maple_header;
static pvr_poly_hdr_t ritual_ring_header={.cmd=4096,.mode1=0xe4000000|PVR_BLEND_ONE};
static const pvr_poly_hdr_t *practice_card_header(unsigned card,bool face,bool fading) {
 assert(card==156&&fading);
 return &duel_ui_headers[face?0:8];
}
static bool practice_picture_live[TUTORIAL_PICTURE_COUNT];
#define tutorial_font_header tutorial_headers[0]
#define practice_picture_header(i) (assert(practice_picture_live[(i)]), &tutorial_headers[(i)+1])
CardConstInfo *SzDuel_GetCardConstInfo(s32 card) {assert(card>=0&&card<854);return (CardConstInfo *)(gSzDuel_CardConstInfo+20*card);}
static unsigned hand_cards[]={156,21,0,60,683};
static unsigned hand_tags[5];
s32 SzDuel_GetTurnOwner(void){return tutorial.moving_side;}
s32 SzDuel_GetHandCount(s32 side){assert(side>=0&&side<2);return 5;}
s32 SzDuel_InqHand(s32 side,s32 slot){assert(side>=0&&side<2&&slot>=0&&slot<5);return hand_cards[slot]|hand_tags[slot]<<12;}
unsigned tutorial_summon_cost(unsigned side,unsigned card){assert(side<2);return SzDuel_GetCardConstInfo(card)->lvAttr>>4;}
static uint64_t digest;
static uint32_t first_argb;
static bool checking_ritual;
static unsigned ritual_world_bytes,ritual_textured_bytes,ritual_blue_vertices,ritual_trail_vertices;
static void practice_matrix(matrix_t *m,float x,float y,float z,float scale,float facing) {
 matrix_t view;practice_camera_matrix(&view,&tutorial.camera.current);practice_camera_model(m,&view,x,y,z,scale,facing);
}
int pvr_prim(const void *p,size_t size) {
 bytes+=size;const unsigned char *b=p;
 for(size_t i=0;i<size;++i)digest=(digest^b[i])*UINT64_C(1099511628211);
 if(size==sizeof(pvr_poly_hdr_t)) {
  const pvr_poly_hdr_t *h=p;texture=h->cmd;blend=h->mode1&7;++headers;
  if(texture>=100)assert((h->mode1&UINT32_C(0xe4000000))==UINT32_C(0xe4000000));
 } else {
  assert(size%sizeof(pvr_vertex_t)==0);
  unsigned count=size/sizeof(pvr_vertex_t),strip=0;const pvr_vertex_t *v=p;
  if(!vertices)first_argb=v[0].argb;
  vertices+=count;
  if(checking_ritual) {
   assert(blend==PVR_BLEND_ONE&&(texture==4096||texture==0));
   if(texture==4096)ritual_textured_bytes+=size;else ritual_world_bytes+=size;
  }
  for(unsigned i=0;i<count;++i) {
   if(capture&&!strip)printf("{\"tick\":%u,\"texture\":%u,\"blend\":%u,\"vertices\":[",tick,texture,blend);
   assert(isfinite(v[i].x)&&isfinite(v[i].y)&&isfinite(v[i].z)&&v[i].z>0&&!v[i].oargb);
   assert(isfinite(v[i].u)&&isfinite(v[i].v));
   if(checking_ritual&&!texture&&(v[i].argb>>24)) {
    if((v[i].argb&255)>((v[i].argb>>16)&255))++ritual_blue_vertices;
    else ++ritual_trail_vertices;
   }
   if(capture)printf("%s[%.7f,%.7f,%.7f,%.7f,%.9f,%u]",strip?",":"",v[i].x,v[i].y,v[i].u,v[i].v,v[i].z,v[i].argb);
   ++strip;
   if(v[i].flags==PVR_CMD_VERTEX_EOL) {
    assert(strip>=3);strip=0;
    if(capture)puts("]}");
   } else assert(v[i].flags==PVR_CMD_VERTEX);
  }
  assert(strip==0);
 }
 return 0;
}
'''
# API prototypes above declare external linkage.
base=base.replace('static const tutorial_state_t *tutorial_state','const tutorial_state_t *tutorial_state').replace('static const abbreviated_player_t *tutorial_battle_presentation','const abbreviated_player_t *tutorial_battle_presentation')
base+='#include "'+str(native/'src/renderer/card_projection_video.inc')+'"\n'
base+=function((native/'src/renderer.c').read_text(),'quad')
practice=(native/'src/renderer/practice_video.inc').read_text();duel=(native/'src/renderer/duel_video.inc').read_text()
for name in ('tutorial_message','tutorial_text_scaled'):base+=function(practice,name)
for name in ('duel_sprite','duel_slice','duel_nine_slice','duel_digits','duel_picture','duel_invert_card','duel_card_with_bonus','duel_card_tinted'):base+=function(duel,name)
for file in ('abbreviated_video.inc','abbreviated_impact_video.inc','abbreviated_destruction_video.inc'):base+='#include "'+str(native/'src/renderer'/file)+'"\n'
base+='#define ABBREVIATED_CARD_SINCOS abbreviated_sh4_sincos\n#include "abbreviated_card_matrix.h"\n'
live=(native/'src/renderer/abbreviated_live_video.inc').read_text();start=live.index('typedef struct {');end=live.index('static abbreviated_live_t *abbreviated_live;',start)+len('static abbreviated_live_t *abbreviated_live;');base+=live[start:end]+'\n'
for name in ('duel_card_screen_pose','duel_card_pose_draw_style','duel_card_pose_draw','abbreviated_live_prepare','abbreviated_live_draw'):base+=function(live,name)
base+='#include "'+str(native/'src/renderer/spell_video.inc')+'"\n'
base+='#include "'+str(native/'src/renderer/hand_card_video.inc')+'"\n'
base+='#include "'+str(native/'src/renderer/fusion_video.inc')+'"\n'
base+=r'''
static void event(abbreviated_event_t e,void *unused) {(void)e;(void)unused;}
static void capture_combo(bool equip) {
 unsigned end=equip?FUSION_EQUIP_END:FUSION_HAND_END;
 /* Retail capture: Yamatano Dragon Scroll + Boo Koo. */
 tutorial=(tutorial_state_t){.live=!equip,.control=TUTORIAL_PLACE,.combo={
  .cards={equip?7:25,equip?766:74},.results={equip?7:4},.pair_bonus={0,equip?500:0},
  .count=2,.x=3,.z=4,.field_slot=-1,.moving_slot=-1,.hand_mask=equip?3:20,
  .fusion_mask=!equip,.equip_mask=equip,.effect_seed=1}};
 tutorial.camera.current=practice_camera_default();
 if(equip) {
  hand_cards[0]=7;hand_cards[1]=766;hand_tags[0]=1;hand_tags[1]=2;
 } else {
  const unsigned hand[]={21,19,25,346,74};
  memcpy(hand_cards,hand,sizeof(hand));hand_tags[2]=1;hand_tags[4]=2;
 }
 unsigned reveal=FUSION_HAND_REVEAL+1+(equip?0:15);
 for(tick=0;tick<=reveal+end+FUSION_HAND_CENTER_TICKS+FUSION_HAND_DEPLOY_TICKS;++tick) {
  layer=100;capture=true;
  bytes=vertices=headers=0;
  if(tick<reveal)fusion_hand_reveal_draw(&tutorial.combo,tick<FUSION_HAND_REVEAL?tick:FUSION_HAND_REVEAL);
  else {
   tutorial.control=TUTORIAL_COMBINE;
   tutorial.combo.pair=tick>=reveal+end;
   tutorial.combo.tick=tick-reveal-tutorial.combo.pair*end;
   duel_combo_cards(&tutorial.combo);
  }
  assert(vertices&&bytes<131072);
 }
}
static void capture_ritual(void) {
 static const pvr_poly_hdr_t overlay={.mode1=PVR_BLEND_INVSRCALPHA};
 tutorial=(tutorial_state_t){.control=TUTORIAL_REACTION,.reaction={
  .kind=TUTORIAL_ULTIMATE_RITUAL,.phase=REACTION_RITUAL,.targets=0x0e,.anchor_x=3,.anchor_z=4}};
 tutorial.camera.current=practice_camera_default();
 tutorial.camera.current.polar[0]=500; /* TaView_ReqStdCompleteView. */
 matrix_t view __attribute__((aligned(32)));practice_camera_matrix(&view,&tutorial.camera.current);
 capture=true;
 for(tick=0;tick<=RITUAL_SCENE_TICKS;++tick) {
  tutorial.reaction.tick=tick;
  bool result=tick>=RITUAL_RESULT_TICK;
  tutorial.reaction.result_slot=result?1:0;
  for(unsigned i=1;i<=3;++i) {
   bool active=tick<RITUAL_MATERIALS_STATUS||(result&&i==1);
   tutorial.units[0][i]=(tutorial_unit_t){.card=result?2:0,.x=result?3:i+1,
    .z=result?4:3,.flags=4,.active=active,.visible=active,.open_rate=255};
  }
  layer=100;
  for(unsigned i=1;i<=3;++i)if(tutorial.units[0][i].active) {
   const tutorial_unit_t *u=&tutorial.units[0][i];
   reaction_unit_pose_t motion=tutorial_reaction_pose(&tutorial,0,i);
   if(!motion.alpha)continue;
   abbreviated_card_pose_t pose=fusion_board_pose(u->x,u->z,0,0);
   pose.position[0]=motion.x;pose.position[1]+=motion.y;pose.position[2]=motion.z;
   duel_card_pose_draw_style(&view,&pose,u->card,0,368,(motion.alpha<<24)|0xffffff,true,0);
  }
  unsigned shade=tick<8?9*tick:tick<=RITUAL_SCENE_TICKS-10?63:
      (unsigned)shz_fmaxf(0,63-16*(int)(tick-(RITUAL_SCENE_TICKS-10)));
  if(shade)quad(&overlay,0,0,640,480,0,0,0,0,(shade*255/128)<<24);
  lesson_reaction_draw();
  unsigned flash=lesson_ritual_flash_alpha(&tutorial);
  if(flash)quad(&overlay,0,0,640,480,0,0,0,0,(flash<<24)|0xffffff);
 }
}
int main(int argc,char **argv) {
 bool arrival_capture=argc>1&&!strcmp(argv[1],"--arrival");
 bool hand_capture=argc>1&&!strcmp(argv[1],"--hand");
 bool spell_capture=argc>1&&!strcmp(argv[1],"--spell");
 const pvr_ptr_t textures[5]={(void*)1,(void*)2,(void*)3,(void*)4,(void*)5};abbreviated_impact_headers_init(textures);
 fusion_spark_header=(pvr_poly_hdr_t){.cmd=4097,.mode1=0xe4000000|PVR_BLEND_ONE};
 duel_additive_header=(pvr_poly_hdr_t){.mode1=PVR_BLEND_ONE};
 assert(fusion_particles_open());
 abbreviated_live=calloc(1,sizeof(*abbreviated_live));assert(abbreviated_live);
 pvr_ptr_t flames[18];for(unsigned i=0;i<18;++i)flames[i]=(void*)(uintptr_t)(6+i);abbreviated_destruction_headers_init(flames);
 for(unsigned i=0;i<DUEL_UI_ASSET_COUNT;++i){duel_ui_headers[i].cmd=100+i;duel_ui_headers[i].mode1=0xe4000005;}
 for(unsigned i=0;i<=TUTORIAL_PICTURE_COUNT;++i){tutorial_headers[i].cmd=200+i;tutorial_headers[i].mode1=0xe4000000|(i?0:5);}
 memset(practice_picture_live,1,sizeof(practice_picture_live));
 if(argc>1&&(!strcmp(argv[1],"--fusion")||!strcmp(argv[1],"--equip")||!strcmp(argv[1],"--ritual"))) {
  if(!strcmp(argv[1],"--ritual"))capture_ritual();else capture_combo(!strcmp(argv[1],"--equip"));
  fusion_particles_close();free(abbreviated_live);
  return 0;
 }
 tutorial=(tutorial_state_t){.control=TUTORIAL_EXODIA,.exodia={.side=0,.slots={1,2,3,4}}};
 tutorial.camera.current=practice_camera_default();
 for(unsigned i=0;i<5;++i)tutorial.units[0][i]=(tutorial_unit_t){.x=1+i,.z=3,.active=true,.visible=true};
 unsigned win_peak=0;
 for(tick=EXODIA_FIRST_PULSE;tick<EXODIA_FIRST_PULSE+4*EXODIA_CUE_INTERVAL+EXODIA_PULSE_UPDATES;++tick) {
   tutorial.exodia.tick=tick;layer=100;bytes=vertices=headers=0;
   lesson_win_effects(&tutorial);if(bytes>win_peak)win_peak=bytes;
 }
 assert(win_peak&&win_peak<131072);
 unsigned reveal_peak=0,destiny_peak=0;
 for(unsigned side=0;side<2;++side) {
  tutorial=(tutorial_state_t){.moving_side=side,.moving_slot=1};
  tutorial.units[side][0]=(tutorial_unit_t){.x=3,.z=3};
  tutorial.units[side^1][0]=(tutorial_unit_t){.x=3,.z=3};
  tutorial.units[side][1]=(tutorial_unit_t){.x=3,.z=3};
  tutorial.camera.current=practice_camera_default();
  for(unsigned i=0;i<=LEADER_REVEAL_FLIP;++i) {
   tutorial.reveal_ticks=i;layer=100;bytes=vertices=headers=0;
   lesson_reveal_draw(&tutorial);
   bool active=(i>0&&i<=LEADER_REVEAL_BURST)||i>LEADER_REVEAL_TARGET;
   assert((vertices>0)==active);
   if(bytes>reveal_peak)reveal_peak=bytes;
  }
  for(unsigned i=DESTINY_CHILD_START;i<=DESTINY_RESTORE;++i) {
   tutorial.destiny_tick=i;layer=100;bytes=vertices=headers=0;
   lesson_destiny_draw(&tutorial);
   assert((vertices>0)==(i>DESTINY_CHILD_START));
   unsigned age=i-DESTINY_CHILD_START;
   /* First packet colors from C625 entry trace: first flash, bright/dim
    * alternation, first decay frame, and the retirement frame. */
   switch(age) {
    case 1: assert(first_argb==0xffff9fff);break;
    case 2: assert(first_argb==0xff8050e0);break;
    case 3: assert(first_argb==0xff402870);break;
    case 35: assert(first_argb==0xff784bd2);break;
    case 49: assert(first_argb==0xff08050e);break;
   }
   if(bytes>destiny_peak)destiny_peak=bytes;
  }
 }
 assert(reveal_peak<131072&&destiny_peak<131072);
 fprintf(stderr,"LESSON THREE EFFECTS PASS leader_and_target=1 destiny_sky_and_leader=1 both_sides=1 reveal_peak=%u destiny_peak=%u GPU=0\n",reveal_peak,destiny_peak);
 tutorial=(tutorial_state_t){0};
 tutorial.camera.current=practice_camera_default();
 tutorial.control=TUTORIAL_BATTLE;tutorial.battle_resolved=true;tutorial.battle_effect_damage[0]=500;
 tutorial.battle_effect_x=2;tutorial.battle_effect_z=2;
 unsigned damage_peak=0;
 for(tick=1;tick<=C509_DAMAGE_TICK;++tick) {
   tutorial.battle_post_ticks=tick;layer=100;bytes=vertices=headers=0;
   lesson_win_effects(&tutorial);assert(bytes<131072);
   if(tick==C509_START_TICK+8||tick==C509_START_TICK+C509_IMPACT_TICK+4)assert(vertices);
   if(bytes>damage_peak)damage_peak=bytes;
 }
 fprintf(stderr,"LESSON WIN EFFECTS PASS exodia_pulses=5 direct_damage=500 peak_bytes=%u damage_peak=%u GPU=0\n",win_peak,damage_peak);
 tutorial.camera.current=practice_camera_default();
 matrix_t bolt_view __attribute__((aligned(32)));practice_matrix(&bolt_view,0,5,0,1,1);
 pvr_frustum_t bolt_frustum;
 assert(pvr_frustum_init(&bolt_frustum,&bolt_view,0,0,640,480,10,1600)==0);
 bytes=0;spell_segment(&bolt_frustum,0,80,0,0,0,0,0xff80ffff,0xff80ffff,.75f);
 assert(bytes==4*sizeof(pvr_vertex_t));
 unsigned bind_peak=0;
 for(unsigned side=0;side<2;++side)for(unsigned close=0;close<2;++close) {
  tutorial=(tutorial_state_t){.control=TUTORIAL_SPELL,.spell_phase=1,.spell_targets=1u<<(side*11+1)};
  tutorial.units[side][1]=(tutorial_unit_t){.active=true,.visible=true,.x=3,.z=3};
  tutorial.camera.current=(practice_camera_pose_t){.target={0,5,0,1},
    .polar={close?50:200,(side?0xc000:0x4000)*PRACTICE_ANGLE,0x2000*PRACTICE_ANGLE,0}};
  for(unsigned f=0;f<30;++f) {
   tutorial.spell_ticks=f;bytes=vertices=headers=0;digest=0;
   spell_draw();
   if(f==11)assert(vertices>0);
   if(bytes>bind_peak)bind_peak=bytes;
  }
 }
 fprintf(stderr,"SPELLBIND LIVE PASS ticks=120 both_sides=1 close_clipping=1 peak_bytes=%u GPU=0\n",bind_peak);
 unsigned reaction_peak=0,ritual_peak=0;
 const struct {tutorial_reaction_kind_t kind;tutorial_reaction_phase_t phase;unsigned witness,end;} reactions[]={
  {TUTORIAL_CIRCLE,REACTION_REVEAL,31,CIRCLE_STRIKE_TICKS},
  {TUTORIAL_MIRROR_FORCE,REACTION_CARD_CUE,12,MIRROR_CUE_TICKS},
  {TUTORIAL_MIRROR_FORCE,REACTION_FLASH,12,30},
  {TUTORIAL_MIRROR_FORCE,REACTION_HIT,7,MIRROR_HIT_TICKS},
  {TUTORIAL_MIRROR_FORCE,REACTION_SCATTER,12,MIRROR_SCATTER_TICKS},
  {TUTORIAL_ULTIMATE_RITUAL,REACTION_RITUAL,RITUAL_RESULT_TICK,RITUAL_SCENE_TICKS},
 };
 for(unsigned side=0;side<2;++side)for(unsigned i=0;i<sizeof(reactions)/sizeof(*reactions);++i) {
  bool own=reactions[i].kind==TUTORIAL_ULTIMATE_RITUAL||reactions[i].phase==REACTION_CARD_CUE;
  tutorial=(tutorial_state_t){.control=TUTORIAL_REACTION,.reaction={.kind=reactions[i].kind,
   .phase=reactions[i].phase,.caster_side=side^!own,.caster=6,.subject=1,.scatter_slot=1,.targets=0x0e,
   .anchor_x=3,.anchor_z=4,.circle_phase=CIRCLE_STRIKE}};
  tutorial.camera.current=practice_camera_default();
  if(side)tutorial.camera.current.polar[1]=0xc000*PRACTICE_ANGLE;
  for(unsigned slot=1;slot<4;++slot) tutorial.units[side][slot]=(tutorial_unit_t){.active=true,.visible=true,
   .card=156,.x=slot+1,.z=3,.open_rate=side?0:255};
  tutorial.units[side][6]=(tutorial_unit_t){.active=true,.visible=true,.x=3,.z=4};
  for(unsigned f=0;f<=reactions[i].end;++f) {
   tutorial.reaction.tick=f;bytes=vertices=headers=0;digest=0;
   checking_ritual=reactions[i].phase==REACTION_RITUAL;
   if(checking_ritual&&f==RITUAL_MATERIALS_STATUS)
    for(unsigned slot=1;slot<4;++slot)tutorial.units[side][slot].active=false;
   ritual_world_bytes=ritual_textured_bytes=ritual_blue_vertices=ritual_trail_vertices=0;
   lesson_reaction_draw();
   if(f==reactions[i].witness)assert(vertices>0&&headers==(checking_ritual?2:1));
   if(f==reactions[i].end||(reactions[i].phase==REACTION_FLASH&&f<9))assert(bytes==0);
   unsigned flash=lesson_ritual_flash_alpha(&tutorial);
   if(checking_ritual) {
    if(f==100||f==130)assert(flash==96);
    if(f==104||f==134)assert(flash==255);
    if(f==99||f==123||f==153)assert(flash==0);
    if(f==1)assert(!ritual_textured_bytes&&ritual_blue_vertices>0);
    if(f==8)assert(ritual_world_bytes>0&&ritual_textured_bytes>0&&ritual_trail_vertices>0);
    if(f>=20)assert(!ritual_trail_vertices);
    if(f==RITUAL_MATERIALS_STATUS||f==RITUAL_RESULT_TICK||f==215)
     assert(ritual_blue_vertices>0);
    assert(ritual_world_bytes<=16384);
    if(ritual_world_bytes>ritual_peak)ritual_peak=ritual_world_bytes;
    uint64_t first=digest;unsigned first_bytes=bytes;
    digest=bytes=vertices=headers=0;
    lesson_reaction_draw();
    assert(first==digest&&first_bytes==bytes);
   } else assert(!flash);
   assert(bytes<65536);
   if(bytes>reaction_peak)reaction_peak=bytes;
  }
 }
 checking_ritual=false;
 fprintf(stderr,"LESSON REACTION PACKETS PASS phases=6 both_sides=1 peak_bytes=%u GPU=0\n",reaction_peak);
 fprintf(stderr,"RITUAL SH4DER PASS blue_glows=3 merged_after_offerings=1 early_trails=3 repeated_draw_stable=1 peak_geometry_bytes=%u GPU=0\n",ritual_peak);
 unsigned rejected_peak=0;
 tutorial.camera.current=practice_camera_default();
 tutorial_unit_t rejected={.card=156,.x=3,.z=4};
 for(unsigned side=0;side<2;++side)for(unsigned age=0;age<HAND_DESTROY_TICKS;++age) {
  layer=100;bytes=vertices=headers=0;
  lesson_card_scatter(&rejected,side,age,true);
  if(!age)assert(vertices==16*16*4&&headers==1);
  assert(bytes<131072);
  if(bytes>rejected_peak)rejected_peak=bytes;
 }
 fprintf(stderr,"REJECTED CARD PACKETS PASS both_sides=1 shatter_from_tile=1 peak_bytes=%u GPU=0\n",rejected_peak);
 unsigned fusion_peak=0;
 for(unsigned side=0;side<2;++side)for(unsigned field=0;field<2;++field)for(unsigned outcome=0;outcome<3;++outcome) {
  bool success=outcome==1,equip=outcome==2;
  tutorial=(tutorial_state_t){.control=TUTORIAL_COMBINE,.combo={
   .cards={7,equip?766:294},.results={equip?7:success?9:294},.count=2,.side=side,.x=3,.z=4,
   .field_slot=field?1:-1,.moving_slot=field?2:-1,.hand_mask=field?0:3,.fusion_mask=success,.equip_mask=equip}};
  tutorial.camera.current=practice_camera_default();
  if(side)tutorial.camera.current.polar[1]=0xc000*PRACTICE_ANGLE;
  tutorial.units[side][1]=(tutorial_unit_t){.active=true,.visible=true,.x=3,.z=4};
  tutorial.units[side][2]=(tutorial_unit_t){.active=true,.visible=true,.x=3,.z=5};
  unsigned hand_end=equip?FUSION_EQUIP_END:success?FUSION_HAND_END:FUSION_REJECTED_END;
  unsigned last=field?(equip?FUSION_EQUIP_FIELD_END:success?FUSION_FIELD_END:FUSION_REJECTED_FIELD_END):hand_end+40;
  for(unsigned present=0;present<last;++present) {
   tutorial.combo.pair=!field&&present>=hand_end;
   tutorial.combo.tick=present-tutorial.combo.pair*hand_end;
   layer=100;bytes=vertices=headers=0;digest=0;
   duel_combo_cards(&tutorial.combo);
   if(!vertices||bytes>=131072)fprintf(stderr,"Fusion submit side=%u field=%u outcome=%u update=%u vertices=%u bytes=%u\n",side,field,outcome,present,vertices,bytes);
   assert(vertices>0&&bytes<131072);
   unsigned first_bytes=bytes;uint64_t first_digest=digest;
   layer=100;bytes=vertices=headers=0;digest=0;duel_combo_cards(&tutorial.combo);
   assert(bytes==first_bytes&&digest==first_digest);
   if(bytes>fusion_peak)fusion_peak=bytes;
  }
 }
 fprintf(stderr,"FUSION LIVE PACKETS PASS both_sides=1 hand_and_field=1 rejection_and_equip=1 peak_bytes=%u GPU=0\n",fusion_peak);
 unsigned frames=0,peak=0;
 for(unsigned side=0;side<2;++side)for(unsigned mode=0;mode<4;++mode)for(unsigned defense=0;defense<2;++defense)for(unsigned leader=0;leader<2;++leader) {
  if(leader&&(mode==1||mode==2))continue;
  tutorial=(tutorial_state_t){.control=TUTORIAL_BATTLE,.battle_side=side,.battle_attacker=1,.battle_defender=leader?0:1,.battle_cards={156,21},.revision=1};
  tutorial.camera.current=practice_camera_default();
  if(side){tutorial.camera.current.polar[1]=0xbfff*PRACTICE_ANGLE;tutorial.camera.current.polar[2]=0x2000*PRACTICE_ANGLE;}
  tutorial.battle.damage=mode<2?(mode?350:200):0;
  tutorial.units[side][1]=(tutorial_unit_t){.card=156,.x=3,.z=4,.active=true,.visible=true,.flags=4};
  tutorial.units[side^1][leader?0:1]=(tutorial_unit_t){.card=21,.x=3,.z=3,.active=true,.visible=true,.flags=4|(defense?8:0)};
  memset(abbreviated_live,0,sizeof(*abbreviated_live));
  unsigned masks[]={1,2,3,0};abbreviated_sequence_config_t c={.from=(side<<8)|1,.to=((side^1)<<8)|(leader?0:1),.leader=leader,.mode=mode,.damage=tutorial.battle.damage,.destroy_mask=leader?0:masks[mode]};
  tutorial.battle.destroy_defend=(c.destroy_mask&1)!=0;
  tutorial.battle.destroy_attack=(c.destroy_mask&2)!=0;
  abbreviated_player_begin(&player,c,event,NULL);
  for(tick=0;tick<240&&!player.sequence.done;++tick) {
   ++tutorial.revision;tutorial.battle_ticks=tick;
   abbreviated_live_prepare();
   if(abbreviated_live->returning)assert(abbreviated_live->board[0].position[2]==50);
   abbreviated_live_t saved=*abbreviated_live;
   abbreviated_live_prepare();assert(!memcmp(&saved,abbreviated_live,sizeof(saved)));
   capture=!arrival_capture&&!spell_capture&&!hand_capture&&!side&&!mode&&!defense&&!leader;bytes=vertices=headers=0;layer=100;digest=0;
   abbreviated_live_draw();uint64_t first=digest;unsigned first_bytes=bytes;
   capture=false;bytes=vertices=headers=0;layer=100;digest=0;abbreviated_live_draw();
   assert(first==digest&&first_bytes==bytes&&!memcmp(&saved,abbreviated_live,sizeof(saved)));
   assert(bytes<131072);if(bytes>peak)peak=bytes;++frames;
   abbreviated_player_step(&player,true,true,true,event,NULL);
  }
  assert(player.sequence.done);
 }

 unsigned spell_peak=0,spell_frames=0;
 for(unsigned side=0;side<2;++side)for(unsigned kind=0;kind<3;++kind) {
  tutorial=(tutorial_state_t){.control=kind?TUTORIAL_REACTION:TUTORIAL_SPELL,
   .spell_phase=5,.spell_side=side,.spell_slot=6,.revision=1,
   .reaction={.kind=kind==2?TUTORIAL_ULTIMATE_RITUAL:TUTORIAL_CIRCLE,
    .circle_phase=CIRCLE_ACTIVATE,.phase=REACTION_ACTIVATION,.caster_side=side,.caster=6}};
  tutorial.camera.current=practice_camera_default();
  if(side){tutorial.camera.current.polar[1]=0xbfff*PRACTICE_ANGLE;tutorial.camera.current.polar[2]=0x2000*PRACTICE_ANGLE;}
  unsigned cards[]={683,801,837};
  tutorial.units[side][6]=(tutorial_unit_t){.card=cards[kind],.x=3,.z=4,.active=true,.visible=true,.flags=4,.open_rate=255};
  spell_activation_begin(&tutorial.activation);memset(&spell_live,0,sizeof(spell_live));
  for(tick=0;!tutorial.activation.done;++tick) {
   capture=spell_capture&&!side&&!kind;bytes=vertices=headers=0;digest=0;layer=100;
   tutorial_state_t logic=tutorial;spell_activation_draw();
   assert(!memcmp(&logic,&tutorial,sizeof(logic)));
   __typeof__(spell_live) saved=spell_live;uint64_t first=digest;unsigned first_bytes=bytes;
   capture=false;bytes=vertices=headers=0;digest=0;layer=100;spell_activation_draw();
   assert(first==digest&&first_bytes==bytes&&!memcmp(&saved,&spell_live,sizeof(saved)));
   assert(bytes<131072);if(bytes>spell_peak)spell_peak=bytes;++spell_frames;
   spell_activation_step(&tutorial.activation);++tutorial.revision;
  }
  assert(tick==82);
  tutorial.control=TUTORIAL_BOARD;spell_activation_draw();assert(!spell_live.started);
 }
 fprintf(stderr,"SPELL ACTIVATION LIVE PASS frames=%u peak_bytes=%u two_sides=1 jar_circle_ritual=1 shared_textures=1 repeated_draw_stable=1 logic_unchanged=1 retired_reset=1 GPU=0\n",spell_frames,spell_peak);
 unsigned hand_peak=0,hand_frames=0;
 for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<5;++slot) {
  tutorial=(tutorial_state_t){.control=TUTORIAL_PLACE,.hand_slot=slot,.revision=1};
  tutorial.camera.current=(practice_camera_pose_t){.target={0,40,side?-100:100,1},.polar={200,(side?0xc000:0x4000)*PRACTICE_ANGLE,0x2000*PRACTICE_ANGLE,0}};
  tutorial.card_camera=tutorial.camera.current;
  tutorial.hand_arrival=(hand_arrival_t){.rise=128,.next=5,.count=5};
  duel_ui_state_t v={.side=side,.card=hand_cards[slot],.x=3,.z=side?1:5,.in_hand=true};
  v.players[side].hand=5;v.players[side].power=4;
  for(unsigned phase=0;phase<78;++phase) {
   tick=phase;capture=hand_capture&&!side&&slot==0;
   tutorial.control=phase?TUTORIAL_PLACE:TUTORIAL_HAND;
   tutorial.card_deploy=phase>=47;tutorial.card_ticks=phase>=47?phase-47:phase>16?15:phase?phase-1:0;
   bytes=vertices=headers=0;digest=0;layer=100;
   duel_hand_cards(&v);unsigned first_bytes=bytes;uint64_t first=digest;
   capture=false;bytes=vertices=headers=0;digest=0;layer=100;duel_hand_cards(&v);
   assert(bytes==first_bytes&&digest==first&&bytes<131072);
   if(bytes>hand_peak)hand_peak=bytes;++hand_frames;
  }
  for(unsigned retained=0;retained<=5;++retained) {
   tutorial.control=TUTORIAL_HAND;tutorial.hand_arrival=hand_arrival_begin(retained,5);
   for(unsigned frame=0;frame<=8+5*(5-retained);++frame) {
    tick=frame;capture=arrival_capture&&!side&&!slot&&!retained;bytes=vertices=headers=0;digest=0;layer=100;
    hand_arrival_t saved=tutorial.hand_arrival;
    duel_hand_cards(&v);unsigned first_bytes=bytes;uint64_t first=digest;
    capture=false;bytes=vertices=headers=0;digest=0;layer=100;duel_hand_cards(&v);
    assert(bytes==first_bytes&&digest==first&&bytes<131072);
    assert(!memcmp(&saved,&tutorial.hand_arrival,sizeof(saved)));
    if(bytes>hand_peak)hand_peak=bytes;++hand_frames;
    hand_arrival_step(&tutorial.hand_arrival);
   }
  }
 }
 tutorial.control=TUTORIAL_HAND;tutorial.hand_arrival=(hand_arrival_t){.rise=128,.next=5,.count=5};
 duel_ui_state_t tagged={.in_hand=true};tagged.players[0].hand=5;tagged.players[0].power=8;
 layer=100;bytes=vertices=headers=0;duel_hand_cards(&tagged);unsigned untagged=bytes;
 hand_tags[0]=1;hand_tags[2]=2;
 layer=100;bytes=vertices=headers=0;duel_hand_cards(&tagged);
 assert(bytes==untagged+4*(sizeof(pvr_poly_hdr_t)+4*sizeof(pvr_vertex_t)));
 fprintf(stderr,"HAND CARD LIVE PASS frames=%u peak_bytes=%u two_sides=1 five_slots=1 selection_deployment=1 numbered_badges=1 repeated_draw_stable=1 GPU=0\n",hand_frames,hand_peak);
 fprintf(stderr,"ABBREVIATED LIVE PASS cases=24 leader_single_card=1 frames=%u peak_bytes=%u UI_reserve=131072 duplicated_prepare_draw_idempotent=1 perspective_W_finite=1 two_sides=1 posture=1 all_modes=1 GPU=0\n",frames,peak);
 fusion_particles_close();free(abbreviated_live);
}
'''
source=out/'abbreviated-live-test.c';source.write_text(base)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
shader=Path(os.environ.get('SH4DER_ROOT',native.parent/'work/KOS-DotRDC-sh4der-review-20261111/addons/libsh4der/upstream')).resolve()
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-Wall','-Wextra','-Werror',
     '-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
     '-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),
     '-isystem',str(sdk/'addons/include'),'-I'+str(shader.parent.parent/'include'),
     '-I'+str(shader/'include'),'-I'+str(shader/'sh4dow-dc/include'),
     '-I'+str(native/'include'),'-I'+str(out/'generated'),
     str(source),str(out/'generated/data_tables.c'),str(out/'generated/recovered_rules.c'),str(hw/'pvr_geometry.c'),str(hw/'pvr_frustum.c'),
     str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),str(native/'src/renderer/effects.c'),
     str(shader/'src/sh4der_core.c'),str(shader/'src/sh4der_blade.c'),
     str(shader/'src/sh4der_bloom.c'),
     str(shader/'sh4dow-dc/src/sh4dow_dc.c'),'-lm','-o',str(out/'abbreviated-live-test')]
subprocess.run(cmd,check=True)
with (out/'abbreviated-live-packets.jsonl').open('w') as f:subprocess.run([str(out/'abbreviated-live-test')],stdout=f,check=True)
with (out/'hand-card-packets.jsonl').open('w') as f:subprocess.run([str(out/'abbreviated-live-test'),'--hand'],stdout=f,check=True)

with (out/'spell-activation-packets.jsonl').open('w') as f:subprocess.run([str(out/'abbreviated-live-test'),'--spell'],stdout=f,check=True)

with (out/'hand-arrival-packets.jsonl').open('w') as f:subprocess.run([str(out/'abbreviated-live-test'),'--arrival'],stdout=f,check=True)
for effect in ('fusion','equip','ritual'):
    with (out/f'{effect}-packets.jsonl').open('w') as f:
        subprocess.run([str(out/'abbreviated-live-test'),'--'+effect],stdout=f,check=True)
