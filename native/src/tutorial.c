/* Native providers for recovered tutorial controllers. An unadmitted control
 * is a held frontier, never a successful move/battle/lesson result. */
#include "tutorial.h"
#include "practice.h"
#include "practice_catalog.h"
#include "practice_assets.h"
#include "practice_placement.h"
#include "fusion_motion.h"
#include "effect_cues.h"
#include "campaign_deck.h"
#include <string.h>
#include <stdlib.h>
static tutorial_state_t t;
static abbreviated_player_t battle_presentation;
const abbreviated_player_t *tutorial_battle_presentation(void) {return &battle_presentation;}
static unsigned epoch;
const tutorial_state_t *tutorial_state(void) {return &t;}
/* lSzDuel_DoUnitRequest advances openRate and defenseRate by32, clamped
 * to0..255. Presentation consumes the same30Hz clock as skeletal motion. */
static unsigned posture_rate(unsigned rate,bool raised,unsigned ticks) {
 unsigned step=ticks*32;
 return raised?(rate+step<255?rate+step:255):(rate>step?rate-step:0);
}
void tutorial_animate(unsigned ticks) {
 for(unsigned side=0;side<2;++side)for(unsigned i=0;i<11;++i) {
  tutorial_unit_t *u=&t.units[side][i];
  if(!u->active||!u->visible)continue;
  bool busy=t.control==TUTORIAL_BATTLE&&battle_presentation.sequence.camera_stage>=2&&battle_presentation.sequence.phase>=1&&
   ((side==t.battle_side&&i==t.battle_attacker)||(side!=t.battle_side&&i==t.battle_defender));
  if(!busy) {
   u->open_rate=posture_rate(u->open_rate,(u->flags&4)!=0,ticks);
   u->defense_rate=posture_rate(u->defense_rate,(u->flags&8)!=0,ticks);
   unsigned step=ticks*8;
   if(u->flags&16)u->model_rate=u->model_rate+step<128?u->model_rate+step:128;
   else u->model_rate=u->model_rate>step?u->model_rate-step:0;
  }
  if(i<6&&!tutorial_unit_bind(u))u->motion_frame+=ticks;
 }
}

unsigned tutorial_step(void) {u16 step;memcpy(&step,duelState.b+0x1a2,2);return step;}
bool tutorial_has_model(unsigned card) {if(card>=683)return false;for(unsigned i=0;i<sizeof(practice_cards)/sizeof(*practice_cards);++i)if(practice_cards[i]==card)return true;return false;}
static bool tutorial_card_available(unsigned card) {
 if(t.live)return card<CARD_COUNT&&card!=CARD_REJECTED;
 return tutorial_has_model(card)||card==683||
     (t.lesson==3&&(card==752||card==766||card==801||card==827||card==837));
}
static bool coord(int x,int z) {return x>=0&&x<7&&z>=0&&z<7;}
static tutorial_unit_t *unit(int side,int slot) {return side>=0&&side<2&&slot>=0&&slot<11?&t.units[side][slot]:NULL;}
static tutorial_unit_t *at(int x,int z) {
 for(unsigned s=0;s<2;++s)for(unsigned i=0;i<11;++i)if(t.units[s][i].active&&t.units[s][i].x==x&&t.units[s][i].z==z)return &t.units[s][i];
 return NULL;
}
static bool leader_ability(unsigned side,unsigned ability) {
 const tutorial_unit_t *leader=&t.units[side][0];
 return leader->active&&(SzGame_GetMenuNum(28)&(1u<<side))&&duel_card_leader_ability(leader->card,side,ability);
}
static unsigned leader_kind(unsigned side) {return SzDuel_GetCardConstInfo(t.units[side][0].card)->kind&31u;}
static bool leader_range(unsigned side,unsigned x,unsigned z) {
 const tutorial_unit_t *u=&t.units[side][0];
 int range=leader_ability(side,9)?2:1;
 return u->active&&abs((int)x-u->x)<=range&&abs((int)z-u->z)<=range;
}
static bool leader_support(unsigned side,unsigned card,unsigned ability,unsigned x,unsigned z) {
 return card<683&&leader_ability(side,ability)&&leader_range(side,x,z)&&
     (SzDuel_GetCardConstInfo(card)->kind&31u)==leader_kind(side);
}
unsigned tutorial_summon_cost(unsigned side,unsigned id) {
 const CardConstInfo *c=SzDuel_GetCardConstInfo(id);
 if(!c)return 255;
 int cost=c->lvAttr>>4;
 if(t.live&&(c->kind>>5)==0&&leader_ability(side,8)&&(c->kind&31u)==leader_kind(side)) {
  unsigned leader_level=SzDuel_GetCardConstInfo(t.units[side][0].card)->lvAttr>>4;
  switch(c->kind&31u) {
  case 0:case 6:case 12:case 14:cost-=leader_level>6?2:1;break;
  case 4:case 13:cost-=leader_level>5?2:1;break;
  case 20:--cost;break;
  }
 }
 return cost>0?cost:0;
}
int tutorial_leader_stat_bonus(unsigned side,unsigned card,unsigned x,unsigned z) {
 if(!t.live||card>=683)return 0;
 static const u32 weakens[32]={
  [1]=1u<<7,[2]=1u<<3,[3]=3,[5]=1u<<12,[6]=(1u<<9)|(1u<<12),[7]=1u<<1,[9]=1u<<13,
  [11]=3u<<5,[12]=1u<<15,[15]=(1u<<2)|(1u<<14),[16]=(1u<<14)|(1u<<17),[17]=1u<<4};
 int result=0;
 if(leader_support(side,card,10,x,z)) {
  unsigned level=SzDuel_GetCardConstInfo(t.units[side][0].card)->lvAttr>>4;
  result=level<5?level*100:500;
 }
 unsigned enemy=side^1,kind=SzDuel_GetCardConstInfo(card)->kind&31u;
 if(leader_ability(enemy,14)&&leader_range(enemy,x,z)&&(weakens[leader_kind(enemy)]&(1u<<kind))) {
  unsigned level=SzDuel_GetCardConstInfo(t.units[enemy][0].card)->lvAttr>>4;
  result-=level<5?level*100:500;
 }
 return result;
}
int tutorial_unit_stat_bonus(const tutorial_state_t *state,const tutorial_unit_t *u) {
 unsigned side=(uintptr_t)u<(uintptr_t)&state->units[1][0]?0:1;
 side^=(u->flags&2)!=0;
 return duel_terrain_bonus(u->card,state->terrain[u->z*7+u->x])+u->equip_bonus+u->stat_modifier+
     tutorial_leader_stat_bonus(side,u->card,u->x,u->z);
}
/* Ta_Do_MoveEfc and Ta_Do_EndPhase share the same race and range filters. */
static void leader_unit_effects(unsigned side,unsigned owner,unsigned slot,bool reveal) {
 if(!t.live)return;
 static const u32 bind[32]={[8]=1u<<2,[11]=1u<<16,[17]=3u<<5,[19]=1};
 static const u32 destroy[32]={[8]=1u<<7,[11]=1u<<9,[17]=(1u<<2)|(1u<<19),[18]=1u<<10,[19]=1u<<18};
 tutorial_unit_t *u=&t.units[owner][slot];
 if(!u->active||(owner^((u->flags&2)!=0))==side)return;
 bool in_range=leader_range(side,u->x,u->z);
 unsigned kind=leader_kind(side);
 unsigned race=slot<6?1u<<(SzDuel_GetCardConstInfo(u->card)->kind&31u):0;
 if(in_range&&(destroy[kind]&race)&&leader_ability(side,16)&&SzDuel_GetGraveCount(owner)<120) {
  SzDuel_AddGrave(owner,u->card);SzData_CalcExp(owner,u->card,0,-4);SzDuel_DelUnit(owner,slot);
  return;
 }
 u->leader_bound=in_range&&(bind[kind]&race)&&leader_ability(side,15);
 if(in_range&&reveal&&leader_ability(side,13)&&!(u->flags&4)&&!u->leader_bound)
  SzDuel_SetUnitStatus(owner,slot,4,1);
}
static void leader_range_effects(unsigned side) {
 for(unsigned owner=0;owner<2;++owner)for(unsigned slot=1;slot<11;++slot)
  leader_unit_effects(side,owner,slot,true);
}
static void leader_change_terrain(unsigned side,unsigned x,unsigned z) {
 if(!t.live||!leader_ability(side,7))return;
 unsigned field=7;
 switch(leader_kind(side)) {
 case 1:case 7:field=5;break;
 case 9:field=0;break;
 case 10:field=1;break;
 case 16:field=4;break;
 case 20:field=9;break;
 }
 SzDuel_SetField(x,z,field);
}
/* lSzDuel_CalcMapSummonEnable: eight neighbors, no labyrinth, no enemy
 * controller. A friendly occupied square is eligible for hand combination. */
bool tutorial_summon_square(unsigned side,int x,int z) {
 if(side>1||!coord(x,z))return false;
 const tutorial_unit_t *leader=&t.units[side][0];
 if(!leader->active||(x==leader->x&&z==leader->z)||abs(x-(int)leader->x)>1||abs(z-(int)leader->z)>1||t.terrain[z*7+x]==8)return false;
 tutorial_unit_t *u=at(x,z);if(!u)return true;
 unsigned owner=0;for(unsigned i=0;i<11;++i)if(u==&t.units[1][i])owner=1;
 return (owner^((u->flags&2)!=0))==side;
}
/* GetMoveRange gives two squares to an open monster on favored terrain.
 * The recursive map search stops at occupied and impassable intermediate cells. */
unsigned tutorial_unit_move_range(unsigned side,unsigned slot) {
    const tutorial_unit_t *moving=unit(side,slot);
    if(!moving||!moving->active)return 0;
    if(!slot)return leader_ability(side,4)?2:1;
    if(t.live&&leader_support(side^((moving->flags&2)!=0),moving->card,12,moving->x,moving->z))return 2;
    if(!(moving->flags&4))return 1;
    unsigned field=t.terrain[moving->z*7+moving->x];
    return duel_terrain_bonus(moving->card,field)>0?2:1;
}

/* Lesson 3 explicitly exercises Wall Shadow's ability to enter a bare
 * Labyrinth tile. Keep that permission local to movement. */
static bool can_enter_labyrinth(const tutorial_unit_t *unit) {
    if (unit==&t.units[0][0]||unit==&t.units[1][0]||unit->card >= 683) return false;
    unsigned effect = duel_monster_effects[unit->card][1][0] >> 8;
    return effect >= 8 && effect <= 10;
}

static bool move_waypoint(int ox,int oz,int x,int z,unsigned *first_x,unsigned *first_z) {
    *first_x=x;*first_z=z;
    if (abs(x-ox)+abs(z-oz)<=1) return true;
    if (x!=ox) {
        int mid_x=ox+(x>ox?1:-1);
        if (!at(mid_x,oz) && t.terrain[oz*7+mid_x]!=8) {
            *first_x=mid_x;*first_z=oz;return true;
        }
    }
    if (z!=oz) {
        int mid_z=oz+(z>oz?1:-1);
        if (!at(ox,mid_z) && t.terrain[mid_z*7+ox]!=8) {
            *first_x=ox;*first_z=mid_z;return true;
        }
    }
    return false;
}

bool tutorial_move_square(int x,int z) {
 if(t.control!=TUTORIAL_MOVE||!coord(x,z)||t.selected_unit>=11)return false;
 unsigned side=SzDuel_GetTurnOwner();const tutorial_unit_t *moving=&t.units[side][t.selected_unit];
 unsigned distance=abs(x-(int)t.origin_x)+abs(z-(int)t.origin_z),first_x,first_z;
 if(!moving->active||tutorial_unit_bind(moving)||distance>tutorial_unit_move_range(side,t.selected_unit)||
    !move_waypoint(t.origin_x,t.origin_z,x,z,&first_x,&first_z))return false;
 tutorial_unit_t *target=at(x,z);
 if(target==moving)return true;
 if(t.terrain[z*7+x]==8&&!target&&!can_enter_labyrinth(moving))return false;
 if(target&&t.selected_unit==0) {
  unsigned owner=0;for(unsigned i=0;i<11;++i)if(target==&t.units[1][i])owner=1;
  if((owner^((target->flags&2)!=0))!=side)return false;
 }
 return true;
}
static void changed(void) {t.revision=++epoch;}
static void hold(unsigned code) {if(!t.blocked) {platform_event("PRACTICE_FRONTIER",code);t.blocked=code;}}
static void prepare_destiny(unsigned side);
static bool start_duel(unsigned lesson, const duel_setup_t *setup,bool live) {
    if (lesson >= PRACTICE_LESSONS || !setup) return false;
    for (unsigned side = 0; side < 2; ++side) {
        if (live ? setup->leader[side]>=683||setup->leader[side]==CARD_REJECTED :
            !tutorial_has_model(setup->leader[side])) return false;
    }
    for (unsigned i = 0; i < DUEL_BOARD_CELLS; ++i) {
        if (setup->terrain[i] >= 10) return false;
    }
    if (!duel_core_start(setup)) return false;
    SzDuel_SetTurnCount(1);
    battle_presentation = (abbreviated_player_t){0};
    memset(&t, 0, sizeof(t));
    t.live=live;
    t.hidden_card=CARD_NONE;
    t.lesson = lesson;
    t.stage = setup->stage;
    t.blackout = 128;
    t.focus_card = CARD_NONE;
    t.camera.current = practice_camera_entry(SzDuel_GetTurnOwner());
    t.camera_unit = -1;
    t.entry_pending = true;
    memcpy(t.terrain, setup->terrain, sizeof(t.terrain));
    t.hud = (duel_hud_t){.slide = 128, .side = SzDuel_GetTurnOwner(), .turn = SzDuel_GetTurnCount()};
    for (unsigned side = 0; side < 2; ++side) {
        SzDuel_AddUnit(side, 3, side ? 0 : 6, setup->leader[side], 1);
    }
    prepare_destiny(setup->first_side);
    DUEL_PLAYER(0)->inputQue[0] = 0xffff;
    if(lesson==3)for(unsigned side=0;side<2;++side)SzDuel_CalcSummonPower(side,DUEL_CALC_SET,8);
    if(lesson==4)func_0027F5B0();
    changed();
    return true;
}
bool tutorial_start(unsigned lesson,const duel_setup_t *setup) {
    return start_duel(lesson,setup,false);
}
bool tutorial_start_campaign(const duel_setup_t *setup) {
    return start_duel(0,setup,true);
}
void tutorial_init(unsigned lesson) {
    duel_setup_t setup;
    if (!duel_setup_practice(&setup, lesson) || !tutorial_start(lesson, &setup)) abort();
    /* Direct script fixture starts after the resident entrance. */
    t.entry_pending = false;
    t.camera.current = practice_camera_default();
}
unsigned tutorial_frame_token(void) {return t.revision;}
void tutorial_frame_submitted(unsigned revision) {
 if(revision!=t.revision)return;
 t.presented=revision;t.ready=true;
 for(unsigned s=0;s<2;++s)for(unsigned i=0;i<11;++i) {
  tutorial_unit_t *u=&t.units[s][i];
  if(u->active&&tutorial_card_available(u->card))u->presented=u->revision;
 }
}
s32 tutorial_pad_check(s32 pad,s32 kind,s32 mask) {(void)kind;return pad==0?(s32)(t.input&(unsigned)mask):0;}
void tutorial_analog(s32 pad,s32 axis,s32 value) {
 assert(pad==0&&axis>=0&&axis<4&&value>=0&&value<=255);t.analog[axis]=value;
}
void SzDuel_OpenMsgPopup(s32 kind,s32 x,s32 y,s32 msg) {assert(msg>=0&&kind>=0&&kind<=1);t.message_kind=kind;t.message_x=x;t.message_y=y;t.message=msg;t.message_open=true;}
void SzDuel_CloseMsgPopup(void) {t.message_open=false;}
bool tutorial_popup_waits_for_input(void) {
 u16 message;memcpy(&message,duelState.b+0x160,sizeof(message));
 return t.message_open&&t.message_kind==1&&t.message_y==0&&message!=0xfffe;
}
void SzDuel_CloseHandCursor(void) {t.hint_open=false;}
s32 func_0027F630(void *ctl,s32 interval,s32 rotation,s32 x,s32 y) {
 /* The script owns this timer at +0x1a4 and resets it between cues. */
 assert(ctl&&interval>0&&interval<=255);u16 wait;memcpy(&wait,(u8 *)ctl+0x1a4,2);
 if(wait%(unsigned)interval==0)SzSound_PlaySE(0,19);
 t.hint_open=(wait++%(unsigned)interval)<((unsigned)interval>>1);
 if(wait>(unsigned)interval)wait=0;
 memcpy((u8 *)ctl+0x1a4,&wait,2);t.hint_ticks=wait;
 t.hint_x=x;t.hint_y=y;t.hint_rotation=rotation;return 0;
}
void TaTuto_DrawTrapArea(void *ctl,s32 interval,s32 x,s32 z) {
 assert(interval>0&&coord(x,z));
 u16 timer;memcpy(&timer,(u8 *)ctl+0x162,sizeof(timer));
 if(timer++%interval==0)t.trap_preview=1u+(unsigned)(z*7+x);
 if(timer>(unsigned)interval)timer=0;
 memcpy((u8 *)ctl+0x162,&timer,sizeof(timer));
}
s32 func_0027F890(s32 speed,s32 direction,s32 unused) {
 (void)unused;assert(speed>0);if(direction>0) {if(t.blackout==128)return 1;t.blackout=t.blackout+(unsigned)speed>128?128:t.blackout+speed;}
 else if(direction<0) {if(!t.blackout)return 1;t.blackout=t.blackout>(unsigned)speed?t.blackout-speed:0;}
 return 0;
}
s32 func_0027FA30(void *camera,s32 speed) {
 practice_camera_pose_t pose;memcpy(&pose,camera,sizeof(pose));
 practice_camera_request(&t.camera,pose,(unsigned)speed);t.focus_card=CARD_NONE;t.camera_unit=-1;return 0;
}
s32 func_0027FAB0(void *camera) {memcpy(camera,&t.camera.current,32);return 0;}
static void camera_model_center(float target[4],unsigned side,unsigned slot) {
 const tutorial_unit_t *u=&t.units[side][slot];
 unsigned id=0;while(practice_cards[id]!=u->card)++id;
 const unsigned short *track=practice_camera_tracks[id];assert(track[1]);
 unsigned frame=u->card==144?0:u->motion_frame%track[1];
 const float *center=practice_camera_centers[practice_camera_indices[track[0]+frame]];
 practice_placement_t placement=practice_model_placement(id,side,u->x,u->z);
 float facing=side?1:-1;
 target[0]=shz_fmaf(center[0],placement.scale*facing,placement.x+u->move_x);
 target[1]=shz_fmaf(center[1],placement.scale,placement.y);
 target[1]+=tutorial_unit_elevation(&t,u);
 target[2]=shz_fmaf(center[2],placement.scale*facing,placement.z+u->move_z);target[3]=1;
}
/* Source ReqFocusCamera uses animated DFS node1 and the authored RH0 radius.
 * The compact prepared track follows the same idle frames as native skinning. */
static void camera_focus_unit(unsigned side,unsigned slot,unsigned distance,unsigned yaw,unsigned pitch,unsigned frames,bool model) {
 tutorial_unit_t *u=unit(side,slot);if(!u||!u->active)return;
 /* Model yaw includes the side's base rotation, whereas Unit.nRotY is
  * relative to that base (InitCardInfo=0). The source subtracts only nRotY. */
 if(model&&!side)yaw=(yaw+0x8000)&0xffff;
 practice_camera_pose_t pose={.target={((int)u->x-3)*50.0f,0,((int)u->z-3)*50.0f,1},
  .polar={(float)distance,yaw*PRACTICE_ANGLE,pitch*PRACTICE_ANGLE,0}};
 t.camera_unit=-1;
 if(model&&tutorial_has_model(u->card)) {
  unsigned id=0;while(practice_cards[id]!=u->card)++id;
  camera_model_center(pose.target,side,slot);
  pose.polar[0]+=practice_placements[id].radius;
  if(u->card!=144)t.camera_unit=(side<<8)|slot;
 }
 t.focus_card=u->card;t.focus_side=side;practice_camera_request(&t.camera,pose,frames);
}
s32 func_00172510(s32 event) {
 switch(event) {
 case 0x3c:camera_focus_unit(0,0,63,0x47ff,0x1000,0,true);break;
 case 0:camera_focus_unit(1,0,63,0x47ff,0x1000,0,true);break;
 case 0x9c:camera_focus_unit(0,1,63,0xc7ff,0x1000,0,true);break;
 case 3:camera_focus_unit(1,1,63,0x47ff,0x1000,0,true);break;
 }
 return 0;
}
void TaTuto_FocusUnit_001745F0(s32 event) {
 if(event==0x3a)(void)func_00172510(0x3c);
 else if(event==0x9c)(void)func_00172510(event);
}
void TaTuto_FocusUnit_00175BA0(s32 event) {
 if(event==0x170||event==0x1d) {
  camera_focus_unit(event==0x1d,1,63,0x47ff,0x1000,8,true);
  /* Settle on the sampled focus point without dragging the camera through
   * every jump between the close-up model's prepared idle samples. */
  t.camera_unit=-1;
 }
 else if(event==0x9c)(void)func_00172510(event);
}
void TaView_ReqStdCompleteView(s32 frames) {
 practice_camera_pose_t pose={.target={0,0,0,1},.polar={500,(SzDuel_GetTurnOwner()?0xbfff:0x3fff)*PRACTICE_ANGLE,0x17ff*PRACTICE_ANGLE,0}};
 t.focus_card=CARD_NONE;t.camera_unit=-1;practice_camera_request(&t.camera,pose,(unsigned)frames);
}
void TaView_ReqHalfFarView(s32 frames) {
 t.camera_unit=-1;
 /* The original writes through GetLook before queueing the request: the
  * doubled distance is also the request's starting distance. */
 t.camera.current.polar[0]*=2;
 practice_camera_request(&t.camera,t.camera.current,(unsigned)frames);
}
/* SzDuel_InitTurn / lSzDuel_LockCamera use the saved per-side orbit,
 * targeting the cursor at its authored height. These are automatic cameras;
 * manual rotate/zoom controls remain separate and disabled. */
static practice_camera_pose_t cursor_camera(unsigned side,int x,int z) {
 const DuelPlayer *p=DUEL_PLAYER(side);
 return (practice_camera_pose_t){.target={(x-3)*50.0f,p->cursorHeight,(z-3)*50.0f,1},
  .polar={p->cameraOrbit[0],p->cameraOrbit[1]*PRACTICE_ANGLE,p->cameraOrbit[2]*PRACTICE_ANGLE,0}};
}
static void begin_turn_camera(bool side) {
 const DuelPlayer *p=DUEL_PLAYER(side);
 t.focus_card=CARD_NONE;t.camera_unit=-1;
 practice_camera_request(&t.camera,cursor_camera(side,p->cursorX,p->cursorZ),TUTORIAL_TURN_CAMERA_UPDATES);
 /* Main_LoopProc runs the camera request pass after the mode act. */
 practice_camera_step(&t.camera);
 t.turn_camera=true;
}
static void duel_entry_tick(void) {
 unsigned side=SzDuel_GetTurnOwner(),tick=++t.entry_tick;
 if(t.entry_fade)t.entry_fade-=TUTORIAL_ENTRY_FADE_MAX/TUTORIAL_TURN_CAMERA_UPDATES;
 /* Full-duel SzDuel_Act 3..18. Begin overhead, rise into view, move
  * toward the leader, then orbit the other way as both placements fire. */
 if(tick<=DUEL_ENTRY_PULLBACK)t.camera.current.polar[0]=shz_fminf(600,50+20*tick);
 unsigned heading=side?0xc000:0x4000;
 if(tick==DUEL_ENTRY_BOARD_UP+1)
  camera_focus_unit(side,0,150,heading,0x17ff,DUEL_ENTRY_CLOSE-DUEL_ENTRY_BOARD_UP,false);
 if(tick==DUEL_ENTRY_SUMMON) {
  camera_focus_unit(side,0,100,heading^0x8000,0x1800,30,false);
  SzSound_PlaySE(0,8);
 }
 if(tick>=DUEL_ENTRY_HOLD_END) {
  t.entry_tick=0;
  begin_turn_camera(side);
 }
 changed();
}
/* SzDuel_Act state 0x18 consumes the tutorial's virtual analog axes.
 * A scripted demonstration never changes the physical Maple mapping. */
static bool scripted_camera(unsigned side,unsigned keys) {
 DuelPlayer *p=DUEL_PLAYER(side);
 s32 *orbit=p->cameraOrbit;
 unsigned frames=8;
 bool moved=false;
 if(keys&0x200) {
  orbit[1]=side?0xc000:0x4000;orbit[2]=0x2000;frames=30;moved=true;
 } else {
  if(abs(t.analog[2]-128)>=48) {
   orbit[1]=(orbit[1]+(t.analog[2]>128?-0x1000:0x1000))&0xffff;moved=true;
  }
  if(abs(t.analog[3]-128)>=48) {
   int pitch=orbit[2]+(t.analog[3]>128?-0x800:0x800);
   orbit[2]=pitch<0x800?0x800:pitch>0x4000?0x4000:pitch;moved=true;
  }
 }
 if(keys&0x400) {
  orbit[0]=200;frames=30;moved=true;
 } else if(abs(t.analog[1]-128)>=48) {
  int distance=orbit[0]+(t.analog[1]>128?50:-50);
  orbit[0]=distance<50?50:distance>500?500:distance;moved=true;
 }
 if(!moved)return false;
 practice_camera_pose_t pose=t.camera.current;
 pose.polar[0]=orbit[0];pose.polar[1]=orbit[1]*PRACTICE_ANGLE;pose.polar[2]=orbit[2]*PRACTICE_ANGLE;
 t.focus_card=CARD_NONE;t.camera_unit=-1;
 practice_camera_request(&t.camera,pose,frames);return true;
}
static s32 move_cursor(unsigned side,int x,int z,unsigned frames) {
 if(side>1||!coord(x,z))return 0;
 DUEL_PLAYER(side)->cursorX=x;DUEL_PLAYER(side)->cursorZ=z;
 t.focus_card=CARD_NONE;t.camera_unit=-1;practice_camera_pose_t pose=cursor_camera(side,x,z);
 if(frames)practice_camera_request(&t.camera,pose,frames);
 else t.camera=(practice_camera_t){.current=pose};
 return 1;
}
s32 SzDuel_SetPlayerCur(s32 side,s32 x,s32 z) {
 return side>=0?move_cursor((unsigned)side,x,z,0):0;
}
void SzDuel_AddUnit(s32 side,s32 x,s32 z,s32 card,s32 leader) {
 if(side<0||side>1||!coord(x,z)||card<0||card>=CARD_COUNT||card==CARD_REJECTED||at(x,z)) {hold(0x10001);return;}
 if(!tutorial_card_available(card)) {hold(0x20000u+(unsigned)card);return;}
 unsigned start=leader?0:card<683?1:6,end=leader?1:start+5;
 for(unsigned i=start;i<end;++i)if(!t.units[side][i].active) {
  tutorial_unit_t *u=&t.units[side][i];*u=(tutorial_unit_t){.active=true,.visible=true,.visibility_goal=128,.card=card,.x=x,.z=z};changed();u->revision=t.revision;return;
 }
 hold(0x10002);
}
s32 SzDuel_DelUnit(s32 side,s32 slot) {tutorial_unit_t *u=unit(side,slot);if(!u||!u->active)return 0;memset(u,0,sizeof(*u));changed();return 1;}
void *SzDuel_MoveUnit(s32 side,s32 slot,s32 x,s32 z) {
 tutorial_unit_t *u=unit(side,slot);if(!u||!u->active||!coord(x,z)||(at(x,z)&&at(x,z)!=u))return NULL;u->x=x;u->z=z;u->move_x=u->move_z=0;changed();u->revision=t.revision;return u;
}
static void effect_sound(unsigned module,unsigned tick) {
 for(unsigned i=0;i<sizeof(effect_cues)/sizeof(*effect_cues);++i)
  if(effect_cues[i].module==module&&effect_cues[i].tick==tick)SzSound_PlaySE(1,effect_cues[i].sample);
}
static void activation_tick(void) {
 effect_sound(601,t.activation.tick);
 spell_activation_step(&t.activation);
}
static bool begin_hand_arrival(unsigned side) {
 unsigned retained=SzDuel_GetHandCount(side);
 bool full=duel_draw_hand(side,t.units[side][0].card);
 if(!full&&!t.live)return false;
 if(!SzDuel_GetHandCount(side)) {
  t.result=side?DUEL_PLAYER_WON:DUEL_OPPONENT_WON;return true;
 }
 t.hand_arrival=hand_arrival_begin(retained,SzDuel_GetHandCount(side));
 t.control=TUTORIAL_HAND;t.hand_slot=0;return true;
}
static void begin_destiny(unsigned side) {
 t.destiny_camera=t.camera.current;t.destiny_tick=0;t.control=TUTORIAL_DESTINY;
 t.camera_unit=-1;
 practice_camera_pose_t sky={.target={0,400,0,1},
  .polar={122,(side?0xd000:0x5000)*PRACTICE_ANGLE,-0x1000*PRACTICE_ANGLE,0}};
 practice_camera_request(&t.camera,sky,0);
 SzDuel_SetWindowDraw(0);
}
static void destiny_tick(void) {
 unsigned tick=++t.destiny_tick,side=SzDuel_GetTurnOwner();
 if(tick<DESTINY_CHILD_START)t.blackout=t.blackout>15?t.blackout-15:0;
 if(tick==DESTINY_CHILD_START)SzDuel_OpenMsgPopup(0,-120,80,0x115);
 if(tick==DESTINY_CHILD_START+1)SzSound_PlaySE(0,34);
 if(tick==DESTINY_CHILD_START+20) {
  camera_focus_unit(side,0,300,0xc7ff,0x2000,0,true);
  SzSound_PlaySE(0,37);SzSound_PlaySE(0,36);
 }
 if(tick==DESTINY_RESTORE) {
  SzDuel_CloseMsgPopup();t.camera_unit=-1;
  practice_camera_request(&t.camera,t.destiny_camera,16);
 }
 if(tick>DESTINY_RESTORE)t.blackout=t.blackout<113?t.blackout+15:128;
 if(tick==DESTINY_DRAW) {
  SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
  if(!begin_hand_arrival(side))hold(0x10006);
 }
 changed();
}
#include "tutorial_reactions.inc"
/* Act37 moves presentation offsets by5 world units per accepted update.
 * Board occupancy stays at the origin until the endpoint is reached. Direct
 * script setup calls to SzDuel_MoveUnit intentionally remain instantaneous. */
static void begin_board_move(unsigned side,unsigned slot,unsigned x,unsigned z,bool crush) {
 t.moving_side=side;t.moving_slot=slot;t.moving_x=x;t.moving_z=z;
 if (!move_waypoint(t.origin_x,t.origin_z,x,z,&t.moving_next_x,&t.moving_next_z)) abort();
 t.moving_into_crush=crush;t.control=TUTORIAL_COMMIT_MOVE;
}
/* Ta_Do_CompMove returns opcode 0x70, selecting Ta_Eff_112 and C612.
 * This move path has one affected unit. The standby mask path is separate. */
static void begin_crush(tutorial_unit_t *u) {
 t.crush_camera=t.camera.current;t.crush_focus_card=t.focus_card;t.crush_focus_side=t.focus_side;
 t.crush_phase=t.crush_ticks=0;t.control=TUTORIAL_CRUSH;
 t.blackout=128;
 u->flags|=4u|16u;
 TaView_ReqStdCompleteView(30);
 SzDuel_SetWindowDraw(0);
}
static void crush_tick(void) {
 unsigned side=t.moving_side,slot=t.moving_slot;
 tutorial_unit_t *u=&t.units[side][slot];
 switch(t.crush_phase) {
 case 0:
  if(t.blackout>48) {
   t.blackout=t.blackout>63?t.blackout-15:48;
  } else if(u->open_rate==255&&++t.crush_ticks>=47) {
   camera_focus_unit(side,slot,100,0x47ff,0x2000,0,true);
   SzDuel_OpenMsgPopup(0,-120,80,276);
   t.crush_phase=1;t.crush_ticks=0;
  }
  break;
 case 1:
  effect_sound(612,++t.crush_ticks);
  if(t.crush_ticks==CRUSH_REMOVE_UPDATE) {
   unsigned card=u->card;
   SzData_CalcExp(side,card,0,-4);
   assert(SzDuel_AddGrave(side,card)>=0);
   SzDuel_DelUnit(side,slot);
   t.crush_phase=3;
   ++t.crush_destroyed;
   platform_event("PRACTICE_CRUSH_DESTROY",(side<<16)|card);
  }
  break;
 case 3:
  if(++t.crush_ticks==CRUSH_END_UPDATE) {
   SzDuel_CloseMsgPopup();
   t.camera_unit=-1;t.focus_card=t.crush_focus_card;t.focus_side=t.crush_focus_side;
   practice_camera_request(&t.camera,t.crush_camera,16);
   t.crush_phase=4;t.crush_ticks=0;
  }
  break;
 default:
  if(t.blackout<128)t.blackout=t.blackout<113?t.blackout+15:128;
  else if(t.crush_ticks++>16) {
   SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
   t.control=TUTORIAL_BOARD;
  }
  break;
 }
 changed();
}
static int move_offset(int value,int goal) {
 if(value<goal)return goal-value>5?value+5:goal;
 return value-goal>5?value-5:goal;
}
static bool move_unit_offset(tutorial_unit_t *u,unsigned x,unsigned z) {
 int dx=((int)x-u->x)*50,dz=((int)z-u->z)*50;
 u->move_x=move_offset(u->move_x,dx);u->move_z=move_offset(u->move_z,dz);
 return u->move_x==dx&&u->move_z==dz;
}
static bool campaign_trap_check(unsigned side,unsigned slot,unsigned x,unsigned z,bool attack);
static void find_hidden_card(unsigned x,unsigned z) {
 unsigned stage=t.stage,leader=t.units[0][0].card;
 if(!t.live||stage>=22||!leader_ability(0,1)||SzData_GetTreasureFlag(0,stage))return;
 int rank=SzData_GetRank(0,leader);
 bool york=practice_state()->origin==CAMPAIGN_MATCH&&practice_state()->campaign_side;
 if(york) {x=6-x;z=6-z;}
 unsigned card=SzData_SearchTreasure(stage,x,z,rank>=7?2:rank>=4?1:0);
 if(card==CARD_NONE||!SzData_AddBag(0,0,card))return;
 SzData_SetTreasureFlag(0,stage,1);
 t.hidden_card=card;SzSound_PlaySE(0,7);platform_event("CAMPAIGN_HIDDEN_CARD",card);
}
static void board_move_tick(void) {
 tutorial_unit_t *u=unit(t.moving_side,t.moving_slot);assert(u&&u->active);
 if(move_unit_offset(u,t.moving_next_x,t.moving_next_z)) {
  if (t.moving_next_x!=t.moving_x || t.moving_next_z!=t.moving_z) {
   t.moving_next_x=t.moving_x;t.moving_next_z=t.moving_z;
   changed();u->revision=t.revision;return;
  }
  assert(SzDuel_MoveUnit(t.moving_side,t.moving_slot,t.moving_x,t.moving_z));
  u->flags=(u->flags&~(8u|16u|32u))|((u->flags&4u)<<2)|1u;
  if(t.moving_side==0&&t.moving_slot==0)find_hidden_card(u->x,u->z);
  if(!t.moving_slot) {
   leader_change_terrain(t.moving_side,u->x,u->z);
   leader_range_effects(t.moving_side);
  }
  unsigned enemy=t.moving_side^1;
  if(t.moving_slot) {
   leader_unit_effects(enemy,t.moving_side,t.moving_slot,false);
   if(!u->active||u->leader_bound) {t.control=TUTORIAL_BOARD;changed();return;}
  }
  const tutorial_unit_t *leader=&t.units[enemy][0];
  int range=leader_ability(enemy,9)?2:1;
  /* Act37 commits the square before Chk_TrapA checks the destination
   * against the opponent's leader. Reuse the native card flip for 0x71. */
  bool reveal=t.moving_slot&&!(u->flags&4)&&leader_ability(enemy,13)&&
      abs((int)u->x-leader->x)<=range&&abs((int)u->z-leader->z)<=range;
  unsigned trap=t.moving_slot?lesson_circle(t.moving_side,u->x,u->z):0;
  if(campaign_trap_check(t.moving_side,t.moving_slot,u->x,u->z,false)) {}
  else if(trap)begin_reaction(TUTORIAL_CIRCLE,enemy,trap,t.moving_slot,0);
  else if(t.moving_into_crush)begin_crush(u);
  else if(reveal) {
   t.reveal_camera=t.camera.current;t.reveal_focus_card=t.focus_card;t.reveal_focus_side=t.focus_side;
   t.reveal_ticks=0;t.control=TUTORIAL_REVEAL;
   camera_focus_unit(enemy,0,300,0x47ff,0x2000,0,true);
   SzDuel_SetWindowDraw(0);
   SzDuel_OpenMsgPopup(0,-120,80,0x10e); /* Ta_Eff_113's leader ability announcement. */
  } else t.control=TUTORIAL_BOARD;
 }
 changed();u->revision=t.revision;
}
s32 SzDuel_SetUnitStatus(s32 side,s32 slot,s32 flag,s32 on) {
 tutorial_unit_t *u=unit(side,slot);if(!u||!u->active||flag<0||flag>5)return 0;
 unsigned mask=1u<<flag;if(flag==4)mask|=4;if(flag==5)mask|=8;
 if(on)u->flags|=mask;else u->flags&=~mask;changed();u->revision=t.revision;return 1;
}
s32 SzDuel_SetField(s32 x,s32 z,s32 field) {
 if(!coord(x,z)||field<0||field>9)return 0;
 t.terrain[z*7+x]=field;changed();return 1;
}
void SzDuel_SetIgnoreJudge(s32 on) {t.ignore_judge=on!=0;}
s32 SzEffect_IsModelStandby2(s32 id) {tutorial_unit_t *u=unit(id>>8,id&255);return u&&u->active&&u->revision==u->presented;}
void SzDuel_SetUnitCurseRest(s32 side,s32 slot,s32 turns) {tutorial_unit_t *u=unit(side,slot);if(u&&u->active) {u->curse=turns;changed();u->revision=t.revision;}}
void Ta_SetUnitCurseRest(s32 side,s32 slot,s32 turns) {
 tutorial_unit_t *u=unit(side,slot);if(!u||!u->active)return;
 u8 value=(u8)turns;
 if(!value)u->curse=0;
 else if(u->curse<=value) {u->curse=value;u->curse_new=1;}
 changed();u->revision=t.revision;
}
s32 SzDuel_SetUnitCtlGoal(s32 side,s32 slot,s8 goal) {
 tutorial_unit_t *u=unit(side,slot);if(!u||!u->active)return 0;
 unsigned value=(u8)goal;if(value!=0&&value!=128) {hold(0x10003);return 0;}
 u->visibility_goal=value;changed();u->revision=t.revision;return 1;
}
s32 SzDuel_SetUnitCtlRate(s32 side,s32 slot,s32 dir,s32 rate) {
 tutorial_unit_t *u=unit(side,slot);if(!u||!u->active)return 0;
 /* Practice changes these settled endpoints underneath its black fade.
  * Intermediate card/model fades need separate animation providers. */
 if(!((dir==-1&&rate==0)||(dir==1&&rate==128))) {hold(0x10004);return 0;}
 u->visible=rate!=0;changed();u->revision=t.revision;return 1;
}
#include "tutorial_rules.inc"
#include "tutorial_join.inc"
static void open_options(bool manual) {
 t.option_bits=(SzData_GetOption(0,1)?2:0)|(SzData_GetOption(0,2)?4:0);
 t.option_slide=448;t.option_row=0;t.option_closing=false;t.option_manual=manual;
 t.control=TUTORIAL_OPTIONS;SzSound_PlaySE(0,4);
}
static bool control(unsigned keys) {
 unsigned side=SzDuel_GetTurnOwner();DuelPlayer *p=DUEL_PLAYER(side);
 if(!keys)return true;
 if(t.lesson>=3&&(practice_state()->scripted_grave||(t.control==TUTORIAL_BOARD&&keys==8)))
  return practice_script_grave(keys);
 if(t.control==TUTORIAL_OPTIONS) {
  unsigned bit=2u<<t.option_row;
  if(keys==DOTR_UP||keys==DOTR_DOWN) {t.option_row^=1;SzSound_PlaySE(0,3);return true;}
  if(keys==DOTR_LEFT||keys==DOTR_RIGHT) {
   unsigned old=t.option_bits;
   if(keys==DOTR_LEFT)t.option_bits|=bit;else t.option_bits&=~bit;
   if(t.option_bits!=old)SzSound_PlaySE(0,3);
   return true;
  }
  if(keys==DOTR_CANCEL||keys==DOTR_CONFIRM||keys==DOTR_SUMMON) {
   if(keys!=DOTR_CANCEL)for(unsigned s=0;s<2;++s)for(unsigned i=1;i<=2;++i)
    SzData_SetOption(s,i,(t.option_bits>>i)&1);
   t.option_closing=true;return true;
  }
  return false;
 }
 if(t.lesson==4&&t.control==TUTORIAL_BOARD&&keys==4) {
  open_options(false);return true;
 }
 if(t.lesson==4&&t.control==TUTORIAL_BOARD&&keys==1) {
  SzDuel_SetWindowDisp(!SzDuel_GetWindowDisp());SzDuel_SetWindowDraw(SzDuel_GetWindowDisp());return true;
 }
 if(t.control==TUTORIAL_SURRENDER) {
  if(keys==DOTR_LEFT||keys==DOTR_RIGHT) {t.surrender_choice=keys==DOTR_LEFT;return true;}
  if(keys==DOTR_CANCEL) {t.surrender_choice=0;t.surrender_closing=true;return true;}
  if(t.live&&(keys==DOTR_CONFIRM||keys==DOTR_SUMMON)&&t.surrender_choice) {
   t.result=DUEL_OPPONENT_WON;t.control=TUTORIAL_BOARD;return true;
  }
  if((keys==DOTR_CONFIRM||keys==DOTR_SUMMON)&&!t.surrender_choice) {t.surrender_closing=true;return true;}
  return false;
 }
 if(t.control==TUTORIAL_BOARD&&keys==DOTR_SURRENDER) {
  /* Board state18 queues23; the next tick falls through23 to24 and
   * applies the first step8. Do not start its animation on the input tick. */
  t.surrender_choice=0;t.surrender_slide=0;t.surrender_closing=false;
  SzSound_PlaySE(0,4);
  t.control=TUTORIAL_SURRENDER;return true;
 }
 /* SzDuel_Act 0x20..0x22: four pages, vertical wrap, cancel returns
  * to the unchanged board cursor. Spell pages 2/3 are empty in retail. */
 if(t.control==TUTORIAL_INFO) {
  if(keys==DOTR_UP||keys==DOTR_DOWN) {t.info_page=(t.info_page+(keys==DOTR_UP?3:1))%4;SzSound_PlaySE(0,19);return true;}
  if(keys==DOTR_CANCEL) {t.control=t.info_return;SzSound_PlaySE(0,17);return true;}
  return false;
 }
 if((t.control==TUTORIAL_HAND||t.control==TUTORIAL_HAND_REVIEW)&&keys==DOTR_INSPECT) {
  int raw=SzDuel_InqHand(side,t.hand_slot);
  if(raw<0||!tutorial_card_available(raw&4095))return false;
  t.info_card=raw&4095;t.info_side=side;t.info_page=0;t.info_return=t.control;
  t.control=TUTORIAL_INFO;SzSound_PlaySE(0,16);return true;
 }
 if(t.control==TUTORIAL_BOARD&&keys==DOTR_INSPECT) {
  tutorial_unit_t *u=at(p->cursorX,p->cursorZ);
  if(!u||!tutorial_card_available(u->card))return false;
  unsigned owner=0;for(unsigned i=0;i<11;++i)if(u==&t.units[1][i])owner=1;
  if(owner!=side&&!(u->flags&4)&&u!=&t.units[owner][0])return false;
  t.info_side=owner;
  t.info_card=u->card;t.info_page=0;t.info_return=TUTORIAL_BOARD;
  t.control=TUTORIAL_INFO;SzSound_PlaySE(0,16);return true;
 }
 if(t.control==TUTORIAL_BOARD&&keys==DOTR_START)return end_turn();
 /* The idle board has no B action. Lesson 3 may emit a final cancel
  * after its hand and summon cursor have already closed. */
 if(t.control==TUTORIAL_BOARD&&keys==DOTR_CANCEL)return true;
 if(t.control==TUTORIAL_BOARD&&(keys&(DOTR_UP|DOTR_DOWN|DOTR_LEFT|DOTR_RIGHT))) {
  int x=p->cursorX,z=p->cursorZ,flip=side?-1:1;
  if(keys&DOTR_LEFT)x-=flip;else if(keys&DOTR_RIGHT)x+=flip;else if(keys&DOTR_UP)z-=flip;else if(keys&DOTR_DOWN)z+=flip;
  return move_cursor(side,x,z,8)!=0;
 }
 if(t.control==TUTORIAL_SUMMON_SQUARE&&keys==DOTR_CANCEL) {
  if(!move_cursor(side,t.origin_x,t.origin_z,8))return false;
  t.control=TUTORIAL_BOARD;return true;
 }
 if(t.control==TUTORIAL_BOARD && keys==DOTR_SUMMON) {
  tutorial_unit_t *u=at(p->cursorX,p->cursorZ);
  if(u!=&t.units[side][0])return false;
  if(!SzDuel_InqHandPhase(side)) {
   unsigned count=SzDuel_GetHandCount(side);
   if(!count)return false;
   t.hand_arrival=hand_arrival_begin(count,count);t.hand_slot=0;t.control=TUTORIAL_HAND_REVIEW;
   return true;
  }
  t.origin_x=p->cursorX;t.origin_z=p->cursorZ;t.control=TUTORIAL_SUMMON_SQUARE;return true;
 }
 if(t.control==TUTORIAL_BOARD && keys==DOTR_CONFIRM) {
  for(unsigned i=0;i<11;++i) {
   tutorial_unit_t *u=&t.units[side][i];
   if(u->active&&u->x==p->cursorX&&u->z==p->cursorZ&&!(u->flags&1)&&!tutorial_unit_bind(u)) {
    t.selected_unit=i;t.origin_x=u->x;t.origin_z=u->z;t.control=TUTORIAL_MOVE;return true;
   }
  }
  return false;
 }
 /* SzDuel_Act 0x1d/0x1f/0x39: posture is provisional until confirmed;
  * moving clears defense, cancel restores the committed face/posture bits. */
 if(t.control==TUTORIAL_MOVE) {
  tutorial_unit_t *u=&t.units[side][t.selected_unit];
  if(!u->active)return false;
  if(keys==DOTR_CANCEL) {
   if(!move_cursor(side,t.origin_x,t.origin_z,8))return false;
   u->flags=(u->flags&~12u)|((u->flags&(16u|32u))>>2);
   changed();u->revision=t.revision;t.control=TUTORIAL_BOARD;return true;
  }
  if(tutorial_unit_bind(u))return false;
  if(keys==DOTR_FACE_DOWN||keys==DOTR_FACE_UP||keys==DOTR_ATTACK||keys==DOTR_DEFENSE) {
   if(!t.selected_unit||p->cursorX!=t.origin_x||p->cursorZ!=t.origin_z)return true;
   if(keys==DOTR_ATTACK)u->flags&=~8u;
   if(keys==DOTR_DEFENSE)u->flags|=8u;
   if(!(u->flags&16u)) {
    if(keys==DOTR_FACE_DOWN)u->flags&=~4u;
    if(keys==DOTR_FACE_UP)u->flags|=4u;
   }
   changed();u->revision=t.revision;return true;
  }
 }
 if(t.control==TUTORIAL_SUMMON_SQUARE||t.control==TUTORIAL_MOVE) {
  if(keys==DOTR_CONFIRM) {
   int distance=abs((int)p->cursorX-(int)t.origin_x)+abs((int)p->cursorZ-(int)t.origin_z);
   if(t.control==TUTORIAL_MOVE&&distance==0) {
    if(t.selected_unit>=6) {
     tutorial_unit_t *u=&t.units[side][t.selected_unit];
     if(u->flags&4) {
      unsigned ritual=ritual_result(u->card);
      if(ritual!=CARD_NONE&&(t.live||(t.lesson==3&&u->card==837)))
       return begin_ritual(side,t.selected_unit,ritual);
      return begin_spell(side,t.selected_unit);
     }
     u->flags|=1;t.control=TUTORIAL_BOARD;changed();return true;
    }
    if(!ordinary_board(NULL))return false; /* flip/act effects are not silently skipped */
    tutorial_unit_t *u=&t.units[side][t.selected_unit];
    if(t.live&&t.selected_unit&&(u->flags&12u)==((u->flags&48u)>>2)) {
     t.control=TUTORIAL_BOARD;return true;
    }
    u->flags=(u->flags&~(16u|32u))|((u->flags&12u)<<2)|1u;
    changed();u->revision=t.revision;t.control=TUTORIAL_BOARD;return true;
   }
   if(t.control==TUTORIAL_MOVE?!tutorial_move_square(p->cursorX,p->cursorZ):!tutorial_summon_square(side,p->cursorX,p->cursorZ))return false;
   tutorial_unit_t *target=at(p->cursorX,p->cursorZ);
   if(target&&t.control==TUTORIAL_MOVE) {
    if(!t.selected_unit)return begin_leader_overrun(side,target);
    if((t.live||t.lesson==3)&&begin_field_combo(side,t.selected_unit,target))return true;
    if(campaign_trap_check(side,t.selected_unit,p->cursorX,p->cursorZ,true))return true;
    if(t.live)for(unsigned id=6;id<11;++id)
     if(t.units[side^1][id].active&&t.units[side^1][id].card==827&&begin_mirror_force(side,id,t.selected_unit))
      return true;
    if(t.lesson==3) {
     unsigned enemy=side^1;
     for(unsigned slot=0;slot<11;++slot)if(target==&t.units[enemy][slot]) {
      unsigned trap=lesson_circle(side,p->cursorX,p->cursorZ);
      if(trap) {
       if(!ordinary_board(NULL)||SzDuel_GetGraveCount(enemy)>=120)return false;
       begin_reaction(TUTORIAL_CIRCLE,enemy,trap,t.selected_unit,0);
       return true;
      }
      for(unsigned id=6;id<11;++id)if(t.units[enemy][id].active&&t.units[enemy][id].card==827)
       return ordinary_board(NULL)&&begin_mirror_force(side,id,t.selected_unit);
      break;
     }
    }
    return begin_battle(side,t.selected_unit,target);
   }
   /* Empty-tile movement uses the current path and terrain permissions. */
   unsigned field=t.terrain[p->cursorZ*7+p->cursorX];
   if(t.control==TUTORIAL_MOVE) {
    tutorial_unit_t *u=&t.units[side][t.selected_unit];
    if(field==8&&!can_enter_labyrinth(u))return false;
    const CardConstInfo *card=SzDuel_GetCardConstInfo(u->card);
    bool crush=field==9&&t.selected_unit&&(card->kind>>5)==0&&(card->kind&31u)!=20&&
       duel_field_stat(card->apWithFlags&8191,duel_terrain_bonus(u->card,field))>=1500;
    if(crush&&SzDuel_GetGraveCount(side)>=120)return false;
    if(!ordinary_board(u)||tutorial_unit_bind(u))return false;
    if(t.selected_unit&&lesson_circle(side,p->cursorX,p->cursorZ)&&SzDuel_GetGraveCount(side^1)>=120)return false;
    begin_board_move(side,t.selected_unit,p->cursorX,p->cursorZ,crush);return true;
   }
   if(field==8||field==9)return false;
   unsigned destiny=SzDuel_InqDestinyFlag(side);
   if(destiny&&!(destiny&128)&&SzDuel_GetDeckCount(side)>0&&SzDuel_GetHandCount(side)<5) {
    begin_destiny(side);return true;
   }
   return begin_hand_arrival(side);
  }
  if(keys&(DOTR_UP|DOTR_DOWN|DOTR_LEFT|DOTR_RIGHT)) {
   int x=p->cursorX,z=p->cursorZ;
   int flip=side?-1:1;
   if(keys&DOTR_LEFT)x-=flip;else if(keys&DOTR_RIGHT)x+=flip;else if(keys&DOTR_UP)z-=flip;else if(keys&DOTR_DOWN)z+=flip;
   if(t.control==TUTORIAL_MOVE && (unsigned)(abs(x-(int)t.origin_x)+abs(z-(int)t.origin_z))>
        tutorial_unit_move_range(side,t.selected_unit))return false;
   if(!move_cursor(side,x,z,8))return false;
   if(t.control==TUTORIAL_MOVE) {
    tutorial_unit_t *u=&t.units[side][t.selected_unit];u->flags&=~8u;changed();u->revision=t.revision;
   }
   return true;
  }
 }
 /* SzDuel_Act 0x43 -> 0x40 -> 0x3e, then 0x3e -> 0x16.
  * Closing the hand retains cards already drawn and spends no stars. */
 if(t.control==TUTORIAL_HAND&&keys==DOTR_CANCEL) {
  t.control=TUTORIAL_SUMMON_SQUARE;return true;
 }
 /* 0x46 -> 0x45 -> 0x43 returns the choice to the same hand slot. */
 if(t.control==TUTORIAL_PLACE&&keys==DOTR_CANCEL) {
  if(t.combo.preview) {t.combo.preview_return=true;return true;}
  t.control=TUTORIAL_HAND;return true;
 }
 if(t.control==TUTORIAL_HAND_REVIEW) {
  if(keys==DOTR_CANCEL) {t.control=TUTORIAL_BOARD;return true;}
  /* Retail state 0x53 leaves the review open on vertical/tag inputs. */
  if(keys==DOTR_UP||keys==DOTR_DOWN||keys==DOTR_CONFIRM)return true;
 }
 if((t.control==TUTORIAL_HAND||t.control==TUTORIAL_HAND_REVIEW) && (keys==DOTR_RIGHT||keys==DOTR_LEFT)) {
  unsigned count=SzDuel_GetHandCount(side);if(!count)return false;
  t.hand_slot=(t.hand_slot+(keys==DOTR_RIGHT?1:count-1))%count;return true;
 }
 if(t.control==TUTORIAL_HAND&&(keys==DOTR_UP||keys==DOTR_DOWN)) {
  int count=SzDuel_GetHandCount(side),tags=0;
  for(int i=0;i<count;++i)tags+=SzDuel_InqHand(side,i)>=4096;
  int card=SzDuel_InqHand(side,t.hand_slot);
  if(card>=0&&(int)tutorial_summon_cost(side,card&4095)<=SzDuel_GetSummonPower(side)&&
     SzDuel_SetHandTag(side,t.hand_slot,keys==DOTR_UP?tags+1:0))SzSound_PlaySE(0,9);
  return true;
 }
 if((t.control==TUTORIAL_HAND||t.control==TUTORIAL_PLACE)&&keys==DOTR_CONFIRM) {
  int raw=SzDuel_InqHand(side,t.hand_slot);unsigned card=raw&4095;
  if(raw<0||!tutorial_card_available(card))return false;
  unsigned mask=0,level=hand_combo_cost(side,&mask);
  if(level>(unsigned)SzDuel_GetSummonPower(side))return false;
  if(t.control==TUTORIAL_HAND) {
   t.combo=(tutorial_combo_t){0};
   if((mask&(mask-1))||at(p->cursorX,p->cursorZ)) {
    t.combo=hand_combo_selection(side,mask);
    if(t.combo.count<2||(at(p->cursorX,p->cursorZ)&&t.combo.field_slot<0))return false;
    t.combo.preview=true;
   }
   t.control=TUTORIAL_PLACE;t.card_ticks=0;t.card_deploy=false;return true;
  }
  if(t.combo.preview)return begin_hand_combo(side,level);
  if(mask)for(unsigned i=0;i<5;++i)if(mask&(1u<<i)) {t.hand_slot=i;card=SzDuel_InqHand(side,i)&4095;break;}
  unsigned start=card<683?1:6;bool full=true;
  for(unsigned i=start;i<start+5;++i)if(!t.units[side][i].active)full=false;
  if(full&&SzDuel_GetGraveCount(side)>=120)return false;
  /* Source states4c/4d animate the confirmed hand card for30 updates.
   * State4f installs the unit;50 then removes the hand entry. Keep that
   * ownership order so no duplicate field card/model appears in flight. */
  SzDuel_CalcSummonPower(side,DUEL_CALC_SUB,level);
  SzSound_PlaySE(0,4);
  t.card_ticks=0;t.card_deploy=true;t.card_deploy_full=full;t.card_camera=t.camera.current;
  return true;
 }
 return false;
}
#include "campaign_ai.inc"
static void campaign_rewards(void) {
 for(unsigned i=0;i<120&&t.reward_count<16;++i) {
  int card=SzDuel_InqGrave(1,i);
  const CardConstInfo *c=SzDuel_GetCardConstInfo(card);
  if(c&&(c->dpWithFlags&0x2000))t.reward_pool[t.reward_count++]=card;
 }
 unsigned leader=t.units[1][0].card;
 if(t.reward_count<16&&(SzDuel_GetCardConstInfo(leader)->dpWithFlags&0x2000))
  t.reward_pool[t.reward_count++]=leader;
 if(!t.reward_count)return;
 while(t.reward_count<8)t.reward_pool[t.reward_count++]=820;
 static const unsigned center_types=(1u<<0)|(1u<<2)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<9)|
     (1u<<12)|(1u<<16)|(1u<<19)|(1u<<20);
 if(center_types&(1u<<leader_kind(0)))t.reward_lines=1;
 else {
  int rank=SzData_GetRank(0,t.units[0][0].card);
  static const int threshold[]={1,4,7,10,11};
  for(unsigned line=0;line<5;++line)if(rank>=threshold[line])t.reward_lines|=1u<<line;
 }
}
static unsigned reel_position(unsigned reel,unsigned tick) {
 return reel<t.reward_stopped?t.reward_stops[reel]:(tick/(reel+2)+reel*3)%t.reward_count;
}
unsigned tutorial_reel_card(unsigned reel,int row) {
 if(reel>=3||row<-1||row>1||!t.reward_count)return CARD_NONE;
 return t.reward_pool[(reel_position(reel,t.result_ticks)+t.reward_count+row)%t.reward_count];
}
static unsigned fever_bonus(unsigned match) {
 static const u16 special[][2]={{60,87},{837,83},{754,699},{716,715},{272,702},{539,700},{722,811},{61,733}};
 for(unsigned i=0;i<sizeof(special)/sizeof(*special);++i)if(match==special[i][0])return special[i][1];
 u16 pool[CARD_COUNT];unsigned count=0;
 for(unsigned id=0;id<CARD_COUNT;++id) {
  const CardConstInfo *c=SzDuel_GetCardConstInfo(id);
  if(!c||!(c->dpWithFlags&0x4000))continue;
  bool reserved=false;
  for(unsigned i=0;i<sizeof(special)/sizeof(*special);++i)reserved|=id==special[i][1];
  if(!reserved)pool[count++]=id;
 }
 return count?pool[func_0019A5C8()%count]:CARD_NONE;
}
static void slot_award(unsigned card) {
 if(card!=CARD_NONE&&card!=820&&SzData_AddBag(0,0,card))t.reward[t.reward_awarded++]=card;
}
static void finish_reels(void) {
 for(unsigned i=0;i<3;++i) {
  unsigned card=tutorial_reel_card(i,0);
  bool unique=true;
  for(unsigned j=0;j<i;++j)unique&=card!=tutorial_reel_card(j,0);
  if(unique)slot_award(card);
 }
 static const int rows[5][3]={{0,0,0},{1,1,1},{-1,-1,-1},{1,0,-1},{-1,0,1}};
 for(unsigned line=0;line<5;++line)if(t.reward_lines&(1u<<line)) {
  unsigned a=tutorial_reel_card(0,rows[line][0]);
  if(a!=820&&a==tutorial_reel_card(1,rows[line][1])&&a==tutorial_reel_card(2,rows[line][2]))slot_award(fever_bonus(a));
 }
}
static void tutorial_logic_tick(unsigned keys) {
 t.input=keys;++t.frame;if(!t.ready||t.presented!=t.revision||t.blocked||t.complete||t.exit_requested)return;
 /* Controller IDs 32..34 use SzDuel_Act states 0..2 and 0x15.
  * ModeAct has already released the resident fade before these run. */
 if(t.entry_pending) {
  t.entry_pending=false;
  t.entry_fade=TUTORIAL_ENTRY_FADE_MAX;
  if(t.live)t.entry_tick=1;
  else begin_turn_camera(SzDuel_GetTurnOwner());
  changed();return;
 }
 bool camera_busy=practice_camera_moving(&t.camera);
 if(t.camera_unit>=0&&camera_busy)
  camera_model_center(t.camera.to.target,(unsigned)t.camera_unit>>8,t.camera_unit&255);
 if(practice_camera_step(&t.camera))changed();
 if(t.entry_tick) {duel_entry_tick();return;}
 if(t.control==TUTORIAL_COMMIT_MOVE) {board_move_tick();return;}
 if(t.control==TUTORIAL_CRUSH) {crush_tick();return;}
 if(t.control==TUTORIAL_DESTINY) {destiny_tick();return;}
 if(t.control==TUTORIAL_REVEAL) {
  unsigned tick=++t.reveal_ticks;
  if(tick<=LEADER_REVEAL_BURST)effect_sound(613,tick);
  if(tick==LEADER_REVEAL_BURST+1)TaView_ReqStdCompleteView(16);
  if(tick>LEADER_REVEAL_TARGET&&tick<=LEADER_REVEAL_FLIP)effect_sound(513,tick-LEADER_REVEAL_TARGET);
  if(tick==LEADER_REVEAL_FLIP)
   SzDuel_SetUnitStatus(t.moving_side,t.moving_slot,4,1);
  if(tick==LEADER_REVEAL_RETURN) {
   SzDuel_CloseMsgPopup();t.camera_unit=-1;t.focus_card=t.reveal_focus_card;t.focus_side=t.reveal_focus_side;
   practice_camera_request(&t.camera,t.reveal_camera,16);
  }
  if(tick==LEADER_REVEAL_END) {
   SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
   t.control=TUTORIAL_BOARD;
  }
  changed();return;
 }
 /* The original polls the tutorial controller only in dialog state25.
  * States24/26 advance by8 toward64/0, including a fully closed frame. */
 if(t.control==TUTORIAL_SURRENDER) {
  if(t.surrender_closing) {
   t.surrender_slide=t.surrender_slide>8?t.surrender_slide-8:0;
   if(!t.surrender_slide) {t.surrender_closing=false;t.control=TUTORIAL_BOARD;}
   changed();return;
  }
  if(t.surrender_slide<64) {t.surrender_slide+=8;changed();return;}
 }
 if(t.control==TUTORIAL_OPTIONS) {
  if(t.option_closing) {
   t.option_slide+=64;
   if(t.option_slide>=512)t.control=TUTORIAL_BOARD;
   changed();return;
  }
  if(t.option_slide) {t.option_slide-=64;changed();return;}
  if(t.option_manual) {
   if(keys&&control(keys))changed();
   return;
  }
 }
 if(t.turn_camera) {
  if(t.entry_fade) {
   t.entry_fade-=TUTORIAL_ENTRY_FADE_MAX/TUTORIAL_TURN_CAMERA_UPDATES;
   if(!t.entry_fade)t.turn_camera=false;
   if(!camera_busy)changed();
   return; /* State 0x17 admits the first script poll on the next update. */
  }
  if(practice_camera_moving(&t.camera))return;
  if(t.turn_settle) {--t.turn_settle;return;}
  t.turn_camera=false;
 }
 if(t.exodia.pending) {begin_exodia();changed();return;}
 if(t.control==TUTORIAL_EXODIA) {exodia_tick();changed();return;}
 if((t.control==TUTORIAL_HAND||t.control==TUTORIAL_HAND_REVIEW)&&!hand_arrival_ready(&t.hand_arrival)) {
  /* Rise over four frames, then allow four displayed updates per card.
   * Start the first visible frame farther in so the slide remains brisk. */
  unsigned steps=t.hand_arrival.tick?1:2;
  for(unsigned i=0;i<steps;++i)if(hand_arrival_step(&t.hand_arrival))SzSound_PlaySE(0,7);
  changed();return;
 }
 if(t.control==TUTORIAL_PLACE&&t.combo.preview_return) {
  if(--t.card_ticks==0) {t.combo.preview=t.combo.preview_return=false;t.control=TUTORIAL_HAND;}
  changed();return;
 }
 if(t.control==TUTORIAL_PLACE&&t.combo.preview&&t.card_ticks<FUSION_HAND_REVEAL) {
  ++t.card_ticks;changed();return;
 }
 if(t.control==TUTORIAL_PLACE&&(t.card_deploy||t.card_ticks<15)) {
  unsigned endpoint=t.card_deploy?30:15;
  t.card_ticks=t.card_ticks+2<endpoint?t.card_ticks+2:endpoint;
  if(t.card_deploy&&t.card_ticks==30) {
   unsigned side=SzDuel_GetTurnOwner();const DuelPlayer *p=DUEL_PLAYER(side);
   int card=SzDuel_InqHand(side,t.hand_slot);assert(card>=0);
   if(t.card_deploy_full) {
    /* Act4e spawns C603 at the rejected card's landing point. Act50
     * packs the hand while the child still owns its copy of the card. */
    t.hand_destroy_card=card&4095;t.hand_destroy_ticks=0;t.control=TUTORIAL_HAND_DESTROY;
    t.card_deploy=t.card_deploy_full=false;changed();return;
   }
   SzDuel_AddUnit(side,p->cursorX,p->cursorZ,card&4095,0);assert(!t.blocked);
   tutorial_unit_t *summoned=at(p->cursorX,p->cursorZ);
   if(summoned)leader_unit_effects(side^1,side,summoned-t.units[side],true);
   assert(SzDuel_DelHand(side,t.hand_slot));SzDuel_PackHand(side);SzDuel_SetHandPhase(side,0);
   SzSound_PlaySE(0,8);t.card_deploy=false;t.control=TUTORIAL_BOARD;
  }
  changed();return;
 }
 if(t.control==TUTORIAL_SPELL) {spell_tick();return;}
 if(t.control==TUTORIAL_REACTION) {reaction_tick();return;}
 if(t.control==TUTORIAL_COMBINE) {hand_combo_tick();return;}
 if(t.control==TUTORIAL_OVERRUN) {overrun_tick();return;}
 if(t.control==TUTORIAL_HAND_DESTROY) {
  unsigned side=SzDuel_GetTurnOwner();
  effect_sound(603,++t.hand_destroy_ticks);
  if(t.hand_destroy_ticks==1) {
   assert(SzDuel_DelHand(side,t.hand_slot));SzDuel_PackHand(side);SzDuel_SetHandPhase(side,0);
  } else if(t.hand_destroy_ticks==HAND_DESTROY_TICKS) {
   assert(SzDuel_AddGrave(side,t.hand_destroy_card)>=0);
   SzData_CalcExp(side,t.hand_destroy_card,0,-4);
   ++t.hand_destroyed;
  } else if(t.hand_destroy_ticks>HAND_DESTROY_TICKS) {
   t.control=TUTORIAL_BOARD;
  }
  changed();return;
 }
 if(t.control==TUTORIAL_BATTLE) {
  battle_tick();return;
 }
 /* lSzDuel_GetControl only polls the tutorial after all camera requests
  * retire. Effect/hand/movement continuations above still own their clocks. */
 if(camera_busy)return;
 if(t.live) {
  if(t.hidden_card!=CARD_NONE) {
   if(keys&(DOTR_CONFIRM|DOTR_CANCEL|DOTR_START)) {t.hidden_card=CARD_NONE;changed();}
   return;
  }
  if(t.result==DUEL_UNDECIDED&&t.control==TUTORIAL_BOARD) {
   bool a=SzDuel_GetLP(0)>0,b=SzDuel_GetLP(1)>0;
   if(!a||!b)t.result=a?DUEL_PLAYER_WON:b?DUEL_OPPONENT_WON:DUEL_DRAW;
  }
  if(t.result!=DUEL_UNDECIDED) {
   if(!t.result_ticks++) {
    unsigned outcome=t.result;
    campaign_deck_record_duel();
    for(unsigned card=0;card<683;++card)if(card!=CARD_REJECTED) {
     int previous=SzData_GetRank(0,card),next=SzData_SetRank(0,card);
     if(previous!=next&&SzData_GetBagCount(0,card,-1)>0)
      t.rank_changes[t.rank_count++]=card|(previous>next?0x4000:0);
    }
    if(t.result==DUEL_PLAYER_WON)campaign_rewards();
    platform_event("CAMPAIGN_DUEL_RESULT",outcome);
    changed();
   }
   if(t.result_ticks>20&&(keys&(DOTR_CONFIRM|DOTR_CANCEL|DOTR_START))) {
    if(!t.result_acknowledged&&(t.rank_count||t.reward_count)) {
     t.result_acknowledged=true;SzSound_PlaySE(0,4);changed();
    } else if(t.rank_cursor<t.rank_count) {++t.rank_cursor;SzSound_PlaySE(0,4);changed();}
    else if(t.reward_count&&t.reward_stopped<3) {
     if(keys&DOTR_CONFIRM) {
      unsigned i=t.reward_stopped;
      t.reward_stops[i]=reel_position(i,t.result_ticks-1);
      if(++t.reward_stopped==3)finish_reels();
      SzSound_PlaySE(0,4);changed();
     }
    } else t.complete=true;
   }
   return;
  }
 }
 if(t.control==TUTORIAL_BOARD&&!t.message_open&&(keys&DOTR_OPTIONS)) {
  open_options(true);changed();return;
 }
 if(t.live) {
  if(SzDuel_GetTurnOwner()==1) {
   if(t.ai_wait) {--t.ai_wait;return;}
   campaign_ai_step();t.ai_wait=6;changed();return;
  }
  if(!keys)return;
  static const unsigned priority[]={DOTR_SURRENDER,DOTR_START,DOTR_CANCEL,DOTR_CONFIRM,DOTR_SUMMON,
   DOTR_INSPECT,DOTR_FACE_DOWN,DOTR_FACE_UP,DOTR_ATTACK,DOTR_DEFENSE,DOTR_UP,DOTR_DOWN,DOTR_LEFT,DOTR_RIGHT};
  for(unsigned i=0;i<sizeof(priority)/sizeof(*priority);++i)if(keys&priority[i]) {
   unsigned action=priority[i];
   if(control(action)) {
    if(action&(DOTR_UP|DOTR_DOWN|DOTR_LEFT|DOTR_RIGHT))SzSound_PlaySE(0,3);
    changed();
   } else if(action==DOTR_CONFIRM||action==DOTR_SUMMON)SzSound_PlaySE(0,6);
   break;
  }
  return;
 }
 DuelStateBytes before=duelState;tutorial_state_t old=t;
 sound_begin();
 DuelPlayer *p=DUEL_PLAYER(SzDuel_GetTurnOwner());int event=(p->cursorZ<<8)|p->cursorX;
 t.trap_preview=0;
 static s32 (*const controllers[])(s32,void *)={
  NULL,TaTuto_Lesson2,TaTuto_Lesson3,TaTuto_Lesson4,TaTuto_Lesson5
 };
 s32 action=t.lesson?controllers[t.lesson](event,duelState.b):TaTuto_Lesson1(event,duelState.b);
 if(action==-2) {sound_end(true);t.exit_requested=true;return;}
 if(action==-1) {
  static const unsigned final_step[] = {0x9e,0x40,0x120,0x142,0x45};
  if (tutorial_step() == final_step[t.lesson]) {t.complete=true;sound_end(true);changed();return;}
  hold(0x10005);
 } /* Completion awaits full engine admission. */
 bool orbit=t.lesson==4&&t.control==TUTORIAL_BOARD&&!practice_state()->scripted_grave&&
     (action==0||action==0x600)&&scripted_camera((unsigned)SzDuel_GetTurnOwner(),(unsigned)action);
 bool accepted=action<=0||orbit||control(action);
 if(t.blocked||!accepted) {
  unsigned frontier=t.blocked?t.blocked:(unsigned)action;
  sound_end(false);duelState=before;t=old;hold(frontier);return;
 }
 if(action>0) {
  if(action&(DOTR_UP|DOTR_DOWN|DOTR_LEFT|DOTR_RIGHT))SzSound_PlaySE(0,3);
  else if(action==DOTR_CONFIRM||action==DOTR_SUMMON)SzSound_PlaySE(0,4);
  else if(action==DOTR_CANCEL&&old.control!=TUTORIAL_BOARD)SzSound_PlaySE(0,5);
  else if(action&(DOTR_FACE_DOWN|DOTR_FACE_UP|DOTR_ATTACK|DOTR_DEFENSE))SzSound_PlaySE(0,9);
 }
 sound_end(true);
 changed();
}
void tutorial_tick(unsigned keys) {
 bool advance=t.ready&&t.presented==t.revision&&!t.blocked&&!t.complete&&!t.exit_requested;
 bool changing_turn=t.turn_camera;
 tutorial_logic_tick(keys);
 if(!advance||t.blocked||t.exit_requested)return;
 duel_hud_t before=t.hud;
 bool direction=DUEL_STATE->f67.windowsDraw;
 /* SzDuel_Act state15 keeps the windows moving offscreen during the
  * automatic turn camera. The hidden endpoint then latches the new side. */
 /* The admitted spell parent keeps its window-hide request active until
  * it retires, just as the battle sequence emits WINDOW0 each update. */
 bool requested=direction&&!changing_turn&&!t.turn_camera&&t.control!=TUTORIAL_SPELL&&
     t.control!=TUTORIAL_CRUSH&&t.control!=TUTORIAL_REVEAL&&t.control!=TUTORIAL_REACTION&&t.control!=TUTORIAL_EXODIA&&t.control!=TUTORIAL_DESTINY;
 bool hand=tutorial_control_has_hand(t.control);
 bool next=duel_hud_step(&t.hud,SzDuel_GetTurnOwner(),SzDuel_GetTurnCount(),
     requested,SzDuel_GetWindowDisp()!=0,DUEL_STATE->f67.windowsBusy,hand,false);
 DUEL_STATE->f67.windowsDraw=next;
 if(t.hud.slide==128) {
  t.hud.comparison_slide=0;
 } else if(!DUEL_STATE->f67.windowsBusy) {
  const DuelPlayer *p=DUEL_PLAYER(t.hud.side);
  unsigned x=p->cursorX,z=p->cursorZ;
  bool destination=t.control==TUTORIAL_MOVE&&t.hud.side==(unsigned)SzDuel_GetTurnOwner()&&
      (x!=t.origin_x||z!=t.origin_z)&&at(x,z)!=NULL;
  if(!t.hud.comparison_slide&&destination) {
   t.hud.comparison_x=x;t.hud.comparison_z=z;
  }
  /* SzDuel_DrawWindow_Pipe keeps the old target during its eight closing
   * updates and latches new target coordinates only at zero. */
  if(destination&&x==t.hud.comparison_x&&z==t.hud.comparison_z) {
   if(t.hud.comparison_slide<128)t.hud.comparison_slide+=16;
  } else if(t.hud.comparison_slide) {
   t.hud.comparison_slide-=16;
  }
 }
 if(memcmp(&before,&t.hud,sizeof(before))||direction!=next)changed();
}
