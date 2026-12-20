/* Host sanitizers and the target self-test share the recovered scalar ABI.
 * Frame acknowledgments here are a renderer model, not GPU execution. */
#include "tutorial.h"
#include "duel_ui.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)) {printf("DUEL FAIL line=%d step=%x frontier=%x %s\n",__LINE__,tutorial_step(),tutorial_state()->blocked,#x);return 1;}} while(0)
int duel_core_selftest(void) {
 duel_setup_t setup;
 for(unsigned lesson=0;lesson<3;++lesson) {
  CHECK(duel_setup_practice(&setup,lesson)&&duel_core_start(&setup));
  for(unsigned side=0;side<2;++side) {
   CHECK(SzDuel_GetDeckCount(side)==40&&SzDuel_GetHandCount(side)==0&&SzDuel_GetGraveCount(side)==0);
   CHECK(SzDuel_GetLP(side)==4000&&SzDuel_GetSummonPower(side)==4&&SzDuel_InqHandPhase(side));
   for(unsigned i=0;i<40;++i)CHECK(SzDuel_DrawDeck(side)==(gSzData_ConstDeck[17+2*lesson+side][i+1]&4095));
   CHECK(SzDuel_GetDeckCount(side)==0&&SzDuel_DrawDeck(side)==CARD_NONE);
   CHECK(!SzDuel_SetDeck(side,-1,0)&&!SzDuel_SetDeck(side,40,0)&&!SzDuel_SetDeck(side,0,CARD_REJECTED));
  }
 }
 CHECK(duel_setup_practice(&setup,0)&&duel_core_start(&setup));CHECK(duel_draw_hand(0,setup.leader[0]));
 CHECK(SzDuel_GetDeckCount(0)==35&&SzDuel_GetHandCount(0)==5&&SzDuel_AddHand(0,60)==-1);
 for(unsigned i=0;i<5;++i)CHECK(SzDuel_InqHand(0,i)==(gSzData_ConstDeck[17][i+1]&4095));
 CHECK(SzDuel_SetHandTag(0,0,1)&&SzDuel_SetHandTag(0,2,2)&&SzDuel_SetHandTag(0,4,3));
 CHECK(SzDuel_SetHandTag(0,2,0));CHECK((SzDuel_InqHand(0,4)>>12)==2);
 CHECK(SzDuel_ClearHandTag(0));CHECK(SzDuel_DelHand(0,2)&&!SzDuel_DelHand(0,2));
 CHECK(duel_draw_hand(0,setup.leader[0]));CHECK(SzDuel_GetDeckCount(0)==34&&SzDuel_InqHand(0,4)==(gSzData_ConstDeck[17][6]&4095));
 CHECK(SzDuel_AddGrave(0,CARD_REJECTED)==-1&&SzDuel_AddGrave(0,-1)==-1);
 for(unsigned i=0;i<120;++i)CHECK(SzDuel_AddGrave(0,i)==(int)i);
 CHECK(SzDuel_AddGrave(0,0)==-1&&SzDuel_GetGraveCount(0)==120);
 CHECK(SzDuel_DelGrave(0,4));SzDuel_PackGrave(0);CHECK(SzDuel_InqGrave(0,4)==5&&SzDuel_GetGraveCount(0)==119);
 CHECK(SzDuel_CalcLP(0,DUEL_CALC_SUB,5000)&&SzDuel_GetLP(0)==0);
 CHECK(SzDuel_CalcLP(0,DUEL_CALC_SET,12000)&&SzDuel_GetLP(0)==9999);
 CHECK(SzDuel_CalcSummonPower(0,DUEL_CALC_ADD,20)&&SzDuel_GetSummonPower(0)==12);
 CHECK(!SzDuel_CalcLP(0,9,100)&&SzDuel_GetLP(0)==9999);
 CHECK(SzDuel_GetLP(1)==4000&&SzDuel_GetSummonPower(1)==4&&SzDuel_GetDeckCount(1)==40);
#ifndef __DREAMCAST__
 CHECK(duel_core_start(&setup));
 SzDuel_SetDestinyFlag(0,2);
 CHECK(duel_draw_hand(0,setup.leader[0]));
 unsigned destiny=SzDuel_InqHand(0,4);
 CHECK((destiny==700||destiny==699||destiny==429)&&SzDuel_GetDeckCount(0)==36);
 CHECK(SzDuel_InqDestinyFlag(0)==0x82&&SzDuel_DelHand(0,4));
 CHECK(duel_draw_hand(0,setup.leader[0])&&SzDuel_GetDeckCount(0)==35);
 /* Exercise both owner slots and validate the boundary between retail and
  * editable maps. An invalid source must leave the destination untouched. */
 dotr_profile_init(1);
 for(unsigned stage=0;stage<DUEL_MAP_COUNT;++stage) {
  u8 map[DUEL_BOARD_CELLS];CHECK(duel_read_map(stage,map));
  for(unsigned cell=0;cell<DUEL_BOARD_CELLS;++cell)CHECK(map[cell]<10);
 }
 ((u8 *)SzData_GetData(1))[0xfea3+4*49+48]=9;
 u8 edited[DUEL_BOARD_CELLS];CHECK(duel_read_map(55,edited)&&edited[48]==9);
 CHECK(!duel_read_map(56,edited)&&edited[48]==9);
 SzData_SetRoseFlag(1);
 CHECK(duel_read_map(50,edited)&&edited[48]==9);
 SzData_SetupFromConstDeck(0,17);SzData_SetupFromConstDeck(1,18);
 const unsigned players[]={100,1101};const u16 life[]={4500,6000};const u8 charge[]={4,6};
 CHECK(duel_setup_profiles(&setup,22,1,players,life,charge));
 CHECK(setup.leader[0]==60&&setup.leader[1]==0&&setup.first_side==1);
 CHECK(duel_core_start(&setup));
 CHECK(SzDuel_GetTurnFirst()==1&&SzDuel_GetTurnOwner()==1&&SzDuel_GetTurnCount()==0);
 CHECK(SzDuel_GetPlayer(0)==100&&SzDuel_GetPlayer(1)==101);
 CHECK(SzDuel_GetLP(0)==4500&&SzDuel_GetLP(1)==6000&&SzDuel_GetSummonCharge(1)==6);
 unsigned inventory[CARD_COUNT]={0};bool reordered=false;
 for(unsigned slot=0;slot<40;++slot) {
  CHECK(SzDuel_InqDeck(0,slot)==setup.deck[0][slot]);
  ++inventory[setup.deck[1][slot]];
 }
 for(unsigned slot=0;slot<40;++slot) {
  unsigned card=SzDuel_InqDeck(1,slot);
  CHECK(card<CARD_COUNT&&inventory[card]);--inventory[card];
  reordered|=card!=setup.deck[1][slot];
 }
 CHECK(reordered);
 DuelStateBytes snapshot=duelState;setup.deck[1][39]=CARD_NONE;
 CHECK(!duel_core_start(&setup)&&memcmp(&snapshot,&duelState,sizeof(snapshot))==0);
 puts("DOTR PROFILE DUEL SETUP PASS both_profiles=1 map_count=56 selected_first_side=1 ordered_and_shuffled_decks=1 invalid_setup_atomic=1");
#endif
 puts("DOTR DUEL CORE PASS fixed_decks=6 hand_tags=1 grave_capacity=120 scalar_ABI=1");return 0;
}
static void rendered_tick(unsigned keys) {
 duel_hud_t before=tutorial_state()->hud;
 tutorial_frame_submitted(tutorial_frame_token());tutorial_tick(keys);
 const duel_hud_t *hud=&tutorial_state()->hud;
 assert(hud->slide<=128);
 if(hud->side!=before.side||hud->turn!=before.turn)assert(hud->slide==128);
 duel_ui_state_t live=duel_ui_state(),shown=duel_ui_presented_state();
 assert(live.side==(unsigned)SzDuel_GetTurnOwner());
 assert(shown.side==hud->side&&shown.turn==hud->turn&&shown.hud_offset==hud->slide);
}
static void scripted_end_turn(void) {
#ifndef __DREAMCAST__
 extern unsigned test_turn_sound_count(void);
 unsigned sounds=test_turn_sound_count(),owner=SzDuel_GetTurnOwner();
#endif
 while(tutorial_state()->turn_camera)rendered_tick(0);
#ifndef __DREAMCAST__
 assert(test_turn_sound_count()==sounds); /* camera continuation cannot replay it */
#endif
 u16 step=0x31,timer=7;memcpy(duelState.b+0x1a2,&step,2);memcpy(duelState.b+0x1a4,&timer,2);rendered_tick(0);
#ifndef __DREAMCAST__
 assert(test_turn_sound_count()==sounds+(owner!=(unsigned)SzDuel_GetTurnOwner()));
#endif
}
static void scripted_posture(unsigned action_step) {
 while(practice_camera_moving(&tutorial_state()->camera))rendered_tick(0);
 u16 step=action_step,timer=13;memcpy(duelState.b+0x1a2,&step,2);memcpy(duelState.b+0x1a4,&timer,2);rendered_tick(0);
}
static void posture_fixture(void) {
 tutorial_init(0);SzDuel_AddUnit(0,3,5,626,0);SzDuel_SetPlayerCur(0,3,5);
 scripted_posture(0x84); /* the recovered confirm action selects this unit */
}
static int movement_selftest(void) {
 static const int delta[4][2]={{0,-1},{-1,0},{1,0},{0,1}};
 for(unsigned d=0;d<4;++d) {
  /* Origin3,4 leaves all four neighbours clear of the deck leader. */
  tutorial_init(0);SzDuel_AddUnit(0,3,4,626,0);SzDuel_SetPlayerCur(0,3,4);
  scripted_posture(0x84);
  CHECK(SzDuel_SetPlayerCur(0,3+delta[d][0],4+delta[d][1]));
  scripted_posture(0x84);
  const tutorial_state_t *s=tutorial_state();const tutorial_unit_t *u=&s->units[0][1];
  CHECK(s->control==TUTORIAL_COMMIT_MOVE&&u->x==3&&u->z==4&&!u->move_x&&!u->move_z);
  unsigned step=tutorial_step();
  for(unsigned tick=1;tick<=10;++tick) {
   tutorial_unit_t frozen=*u;unsigned revision=s->revision;
   tutorial_tick(0x40);CHECK(!memcmp(&frozen,u,sizeof(frozen))&&revision==s->revision);
   rendered_tick(0x40);CHECK(tutorial_step()==step);
   if(tick<10)CHECK(s->control==TUTORIAL_COMMIT_MOVE&&u->x==3&&u->z==4&&u->move_x==(int)tick*5*delta[d][0]&&u->move_z==(int)tick*5*delta[d][1]);
   else CHECK(s->control==TUTORIAL_BOARD&&u->x==3+delta[d][0]&&u->z==4+delta[d][1]&&!u->move_x&&!u->move_z&&(u->flags&1));
  }
 }
 puts("DOTR MOVEMENT PASS directions=4 source_step=5 origin_occupancy_until_commit=1 stale_frame_held=1 script_held=1");return 0;
}
static int posture_selftest(void) {
 tutorial_init(0);SzDuel_AddUnit(0,3,5,626,0);
 const tutorial_unit_t *animated=&tutorial_state()->units[0][1];
 SzDuel_SetUnitStatus(0,1,2,1);SzDuel_SetUnitStatus(0,1,3,1);
 for(unsigned i=1;i<=8;++i) {tutorial_animate(1);CHECK(animated->open_rate==(i<8?i*32:255)&&animated->defense_rate==animated->open_rate);}
 tutorial_animate(1);CHECK(animated->open_rate==255&&!tutorial_model_reveal(animated,1));
 SzDuel_SetUnitStatus(0,1,4,1);tutorial_animate(1);
 CHECK(tutorial_model_reveal(animated,1)==.0625f);
 SzDuel_SetUnitStatus(0,1,4,0);
 SzDuel_SetUnitStatus(0,1,2,1);
 SzDuel_SetUnitStatus(0,1,2,0);SzDuel_SetUnitStatus(0,1,3,0);
 for(unsigned i=1;i<=8;++i) {tutorial_animate(1);CHECK(animated->open_rate==(i<8?255-i*32:0)&&animated->defense_rate==animated->open_rate);}
 tutorial_animate(1);CHECK(!animated->open_rate);

 posture_fixture();CHECK(tutorial_state()->control==TUTORIAL_MOVE);
 const tutorial_unit_t *u=&tutorial_state()->units[0][1];
 scripted_posture(0x71);CHECK((u->flags&8)&&!(u->flags&1));
 scripted_posture(0x77);CHECK(!(u->flags&8)&&DUEL_PLAYER(0)->cursorZ==4);
 scripted_posture(0x78);CHECK(DUEL_PLAYER(0)->cursorZ==5);
 scripted_posture(0x71);scripted_posture(0x7d);scripted_posture(0x84);
 CHECK(!tutorial_state()->blocked&&tutorial_state()->control==TUTORIAL_BOARD&&(u->flags&61)==61&&u->x==3&&u->z==5);
 /* A committed face-up monster can change stance but cannot hide again. */
 posture_fixture();SzDuel_SetUnitStatus(0,1,4,1);scripted_posture(0x7e);CHECK((u->flags&20)==20&&!tutorial_state()->blocked);
 /* Binding applied after pickup must also block the in-progress controls. */
 for(unsigned i=0;i<3;++i) {
  static const unsigned steps[]={0x71,0x77,0x84},keys[]={8,0x1000,0x40};
  posture_fixture();Ta_SetUnitCurseRest(0,1,2);tutorial_frame_submitted(tutorial_frame_token());tutorial_unit_t saved=*u;
  scripted_posture(steps[i]);CHECK(tutorial_state()->blocked==keys[i]&&tutorial_step()==steps[i]);
  CHECK(memcmp(u,&saved,sizeof(saved))==0&&DUEL_PLAYER(0)->cursorX==3&&DUEL_PLAYER(0)->cursorZ==5);
 }
 tutorial_init(0);SzDuel_AddUnit(0,3,5,626,0);SzDuel_SetPlayerCur(0,3,5);Ta_SetUnitCurseRest(0,1,1);
 scripted_posture(0x84);CHECK(tutorial_state()->blocked==0x40&&tutorial_state()->control==TUTORIAL_BOARD);
 puts("DOTR POSTURE PASS moving_forces_attack=1 in_place_commit_consumes_move=1 faceup_lock=1 bound_pickup_move_posture_commit_rejected=1");return 0;
}
static int spellbind_selftest(void) {
 tutorial_init(0);SzDuel_AddUnit(0,3,4,156,0);Ta_SetUnitCurseRest(0,1,1);
 const tutorial_unit_t *u=&tutorial_state()->units[0][1];CHECK(u->curse==1&&u->curse_new);
 unsigned pose=u->motion_frame;tutorial_animate(30);CHECK(u->motion_frame==pose&&tutorial_state()->units[0][0].motion_frame==30);
 scripted_end_turn();CHECK(!tutorial_state()->blocked&&SzDuel_GetTurnOwner()==1&&u->curse==1&&!u->curse_new);
 scripted_end_turn();CHECK(SzDuel_GetTurnOwner()==0&&u->curse==1&&(u->flags&1));
 scripted_end_turn();CHECK(SzDuel_GetTurnOwner()==1&&!u->curse);
 scripted_end_turn();CHECK(SzDuel_GetTurnOwner()==0&&!u->curse&&!(u->flags&1));
 Ta_SetUnitCurseRest(0,1,255);Ta_SetUnitCurseRest(0,1,1);CHECK(u->curse==255);
 for(unsigned i=0;i<6;++i)scripted_end_turn();
 CHECK(u->curse==255&&!tutorial_state()->blocked);
 Ta_SetUnitCurseRest(0,1,0);CHECK(u->curse==0);
 tutorial_animate(1);CHECK(u->motion_frame==pose+1);
 /* Controlled units require their effect handler; no partial turn advance. */
 SzDuel_SetUnitStatus(0,1,1,1);unsigned owner=SzDuel_GetTurnOwner(),turn=SzDuel_GetTurnCount();
 scripted_end_turn();CHECK(tutorial_state()->blocked==0x800&&SzDuel_GetTurnOwner()==(s32)owner&&SzDuel_GetTurnCount()==(s32)turn);
 puts("DOTR SPELLBIND PASS fresh_turn_protected=1 blocks_next_own_turn=1 longer_bind_preserved=1 persistent_255=1 explicit_clear=1 unsupported_turn_atomic=1");return 0;
}
static void force_step(unsigned step) {
 while(practice_camera_moving(&tutorial_state()->camera))rendered_tick(0);
 u16 value=step;memcpy(duelState.b+0x1a2,&value,2);
 value=61;memcpy(duelState.b+0x1a4,&value,2);
}
static int spell_info_selftest(void) {
 tutorial_init(0);SzDuel_AddUnit(0,2,6,683,0);SzDuel_SetPlayerCur(0,2,6);
 force_step(0x8a);rendered_tick(0);
 CHECK(tutorial_state()->control==TUTORIAL_INFO&&tutorial_state()->info_card==683);
 for(unsigned page=1;page<=4;++page) {
  force_step(0x8b);rendered_tick(0);
  CHECK(tutorial_state()->info_page==page%4);
  CHECK(DUEL_PLAYER(0)->cursorX==2&&DUEL_PLAYER(0)->cursorZ==6);
 }
 force_step(0x8d);rendered_tick(0);
 CHECK(tutorial_state()->control==TUTORIAL_BOARD);
 CHECK(tutorial_state()->units[0][6].active&&tutorial_state()->units[0][6].card==683);
 puts("DOTR SPELL INFO PASS four_page_wrap=1 cursor_preserved=1 cancel_returns_board=1 spell_slot=6");return 0;
}
static int full_board_hand_selftest(void) {
 SzData_SetupFromConstDeck(0,21);SzData_SetupFromConstDeck(1,22);
 SzGame_SetMenuNum(3,34);SzGame_SetMenuNum(4,34);tutorial_init(2);
 tutorial_unit_t units[2][11];bool started=false,retired=false,transit=false;
#ifndef __DREAMCAST__
 extern unsigned test_card_sound_count(unsigned);
 unsigned prior_cue=test_card_sound_count(64);
#endif
 for(unsigned f=0;f<10000&&!tutorial_state()->blocked&&tutorial_step()<0x11;++f) {
  rendered_tick(0x40);const tutorial_state_t *s=tutorial_state();
  if(s->control==TUTORIAL_PLACE&&s->card_deploy_full&&s->card_ticks>0) {
   CHECK(SzDuel_GetGraveCount(0)==0&&SzDuel_GetHandCount(0)==5);
   transit=true;
  }
  if(s->control!=TUTORIAL_HAND_DESTROY)continue;
  CHECK(s->hand_destroy_card==156&&SzDuel_GetSummonPower(0)==0);
  if(!started) {memcpy(units,s->units,sizeof(units));started=true;}
  CHECK(!memcmp(units,s->units,sizeof(units)));
  if(s->hand_destroy_ticks==HAND_DESTROY_TICKS-1) {
   for(unsigned n=0;n<5;++n)tutorial_tick(0);
   CHECK(s->hand_destroy_ticks==HAND_DESTROY_TICKS-1&&SzDuel_GetGraveCount(0)==0);
  }
  if(s->hand_destroy_ticks==1)CHECK(SzDuel_GetGraveCount(0)==0&&SzDuel_GetHandCount(0)==4);
  if(s->hand_destroy_ticks==HAND_DESTROY_TICKS) {
   CHECK(SzDuel_GetGraveCount(0)==1&&SzDuel_InqGrave(0,0)==156);
   CHECK(SzDuel_GetHandCount(0)==4&&!SzDuel_InqHandPhase(0));retired=true;
  }
 }
 CHECK(transit&&started&&retired&&!tutorial_state()->blocked&&tutorial_step()==0x11&&tutorial_state()->hand_destroyed==1);
#ifndef __DREAMCAST__
 CHECK(test_card_sound_count(64)==prior_cue+1);
#endif
 for(unsigned i=1;i<6;++i)CHECK(tutorial_state()->units[0][i].active);
 puts("DOTR FULL BOARD HAND PASS original_five_preserved=1 new_card_destroyed=156 grave_once=1 power_spent=4 stale_frame_held=1");return 0;
}
static int move_range_selftest(void) {
 tutorial_init(0);tutorial_state_t *s=(tutorial_state_t *)tutorial_state();
 s->control=TUTORIAL_MOVE;s->selected_unit=0;s->origin_x=3;s->origin_z=6;
 unsigned count=0;for(int z=0;z<7;++z)for(int x=0;x<7;++x)count+=tutorial_move_square(x,z);
 CHECK(count==4&&!tutorial_move_square(-1,6)&&!tutorial_move_square(3,4));
 s->terrain[5*7+3]=8;CHECK(!tutorial_move_square(3,5));s->terrain[5*7+3]=7;
 SzDuel_AddUnit(1,3,5,21,0);CHECK(!tutorial_move_square(3,5));
 SzDuel_AddUnit(0,3,4,156,0);s->selected_unit=1;s->origin_z=4;CHECK(tutorial_move_square(3,5));
 s->units[0][1].curse=1;CHECK(!tutorial_move_square(3,5));
 s->units[0][1].curse=0;s->control=TUTORIAL_BOARD;CHECK(!tutorial_move_square(3,5));
 puts("DOTR MOVE RANGE PASS bounds=1 one_step=1 walls=1 leader_enemy=1 monster_attack=1 spellbind=1 inactive=1");return 0;
}
static int summon_range_selftest(void) {
 tutorial_init(0);SzDuel_MoveUnit(0,0,3,3);
 unsigned n=0;for(int z=0;z<7;++z)for(int x=0;x<7;++x)n+=tutorial_summon_square(0,x,z);
 CHECK(n==8&&!tutorial_summon_square(0,-1,3)&&!tutorial_summon_square(0,3,3));
 SzDuel_AddUnit(0,2,2,156,0);CHECK(tutorial_summon_square(0,2,2));
 SzDuel_AddUnit(1,4,4,156,0);CHECK(!tutorial_summon_square(0,4,4));
 SzDuel_SetUnitStatus(0,1,1,1);SzDuel_SetUnitStatus(1,1,1,1);
 CHECK(!tutorial_summon_square(0,2,2)&&tutorial_summon_square(0,4,4));
 SzDuel_SetField(3,2,8);CHECK(!tutorial_summon_square(0,3,2));
 tutorial_init(0);SzDuel_MoveUnit(0,0,0,6);n=0;
 for(int z=0;z<7;++z)for(int x=0;x<7;++x)n+=tutorial_summon_square(0,x,z);
 CHECK(n==3);puts("DOTR SUMMON RANGE PASS eight_neighbors=1 friendly_overlap=1 controller=1 labyrinth=1 corner=3");return 0;
}
static unsigned card_exp(unsigned side,unsigned card) {
 u16 value;memcpy(&value,(u8 *)SzData_GetData(side)+card*0x4c+0x4a,2);return value;
}
static int magic_overrun_selftest(void) {
 SzData_SetupFromConstDeck(0,21);SzData_SetupFromConstDeck(1,22);
 SzGame_SetMenuNum(3,34);SzGame_SetMenuNum(4,34);tutorial_init(2);
 unsigned completed=0,starts=0,experience=0,grave=0,life[2]={0,0},face=0;
 for(unsigned f=0;f<12000&&!tutorial_state()->blocked&&tutorial_step()<0x43;++f) {
  const tutorial_state_t *s=tutorial_state();
  if(tutorial_step()==0x39||tutorial_step()==0x41)experience=card_exp(0,156);
  rendered_tick(0x40);
  if(s->control==TUTORIAL_OVERRUN&&!s->overrun_moving) {
   if(!s->overrun_ticks) {
    ++starts;CHECK(s->overrun_side==0&&s->overrun_attacker==1&&s->overrun_target==6);
    CHECK(card_exp(0,156)==experience+6);experience=card_exp(0,156);
    grave=SzDuel_GetGraveCount(1);life[0]=SzDuel_GetLP(0);life[1]=SzDuel_GetLP(1);
    face=s->units[0][1].flags&4;
   }
   CHECK(s->units[1][6].active&&s->units[0][1].x==3&&s->units[0][1].z==4);
   CHECK(SzDuel_GetGraveCount(1)==(s32)grave&&card_exp(0,156)==experience);
   if(s->overrun_ticks==16) {
    for(unsigned n=0;n<5;++n)tutorial_tick(0);
    CHECK(s->overrun_ticks==16&&s->units[1][6].active); /* no submitted frame */
   }
  }
  if(s->overruns!=completed) {
   CHECK(s->overruns==++completed&&s->overrun_ticks==17&&s->control==TUTORIAL_BOARD);
   CHECK(!s->units[1][6].active&&SzDuel_GetGraveCount(1)==(s32)(grave+1));
   CHECK(SzDuel_InqGrave(1,grave)==683&&SzDuel_GetLP(0)==(s32)life[0]&&SzDuel_GetLP(1)==(s32)life[1]);
   CHECK(s->units[0][1].x==3&&s->units[0][1].z==3&&(s->units[0][1].flags&1));
   CHECK((s->units[0][1].flags&4)==face&&card_exp(0,156)==experience&&!s->battles&&!s->spells);
  }
 }
 CHECK(!tutorial_state()->blocked&&tutorial_step()==0x43&&completed==2&&starts==2);
 /* Insufficient grave capacity and an additional unported board spell must
  * leave the script, experience, and both units unchanged. */
 for(unsigned scenario=0;scenario<2;++scenario) {
  tutorial_init(2);SzDuel_AddUnit(0,3,4,156,0);SzDuel_AddUnit(1,3,3,683,0);SzDuel_SetPlayerCur(0,3,4);
  force_step(0x37);rendered_tick(0);force_step(0x38);rendered_tick(0);
  while(practice_camera_moving(&tutorial_state()->camera))rendered_tick(0);
  CHECK(!tutorial_state()->blocked);
  if(scenario==0)for(unsigned i=0;i<120;++i)CHECK(SzDuel_AddGrave(1,683)>=0);
  else SzDuel_AddUnit(1,2,3,683,0);
  tutorial_frame_submitted(tutorial_frame_token());
  experience=card_exp(0,156);tutorial_unit_t saved[2][11];memcpy(saved,tutorial_state()->units,sizeof(saved));
  force_step(0x39);rendered_tick(0);
  CHECK(tutorial_state()->blocked==0x40&&tutorial_step()==0x39&&card_exp(0,156)==experience);
  CHECK(!memcmp(saved,tutorial_state()->units,sizeof(saved))&&!tutorial_state()->overruns);
 }
 puts("DOTR MAGIC OVERRUN PASS lesson_three=0x43 faceup_and_facedown=1 grave_once=1 no_LP_damage=1 exp_plus6_once=1 source_wait17=1 stale_frame_held=1 admission_atomic=1");return 0;
}
static int lesson_two_selftest(void) {
 static const u16 expected[3][6]={{754,762,795},{752,773,778,791,795},{754,755,770,782,794,795}};
 static const unsigned cards[]={60,156,346},counts[]={3,5,6};u16 equips[12];
 for(unsigned i=0;i<3;++i) {
  CHECK(duel_card_enchants(cards[i],equips)==counts[i]);
  CHECK(!memcmp(equips,expected[i],counts[i]*sizeof(*equips)));
 }
 CHECK(!duel_card_enchants(683,equips)&&!duel_card_leader_ability(671,0,4));
 tutorial_init(0);SzDuel_AddUnit(1,2,6,156,0);SzDuel_SetPlayerCur(0,2,6);
 force_step(0x8a);rendered_tick(0);
 CHECK(tutorial_state()->blocked==0x10&&tutorial_state()->control==TUTORIAL_BOARD);
 tutorial_init(0);SzDuel_AddUnit(1,2,6,156,0);SzDuel_SetUnitStatus(1,1,4,1);SzDuel_SetPlayerCur(0,2,6);
 force_step(0x8a);rendered_tick(0);
 CHECK(!tutorial_state()->blocked&&tutorial_state()->info_card==156&&tutorial_state()->info_side==1);
 tutorial_init(1);SzDuel_AddUnit(1,3,3,346,0);
 const tutorial_unit_t *u=&tutorial_state()->units[1][1];
 CHECK(SzDuel_SetUnitCtlGoal(1,1,0)&&SzDuel_SetUnitCtlRate(1,1,-1,0));
 CHECK(u->active&&!u->visible&&u->card==346);
 unsigned token=tutorial_frame_token();tutorial_frame_submitted(token);
 CHECK(SzDuel_SetUnitCtlGoal(1,1,(s8)128)&&SzDuel_SetUnitCtlRate(1,1,1,128));
 tutorial_frame_submitted(token);CHECK(!SzEffect_IsModelStandby2(0x101));
 tutorial_frame_submitted(tutorial_frame_token());CHECK(u->visible&&SzEffect_IsModelStandby2(0x101));
 tutorial_unit_t saved=*u;
 CHECK(!SzDuel_SetUnitCtlRate(1,1,1,64)&&tutorial_state()->blocked==0x10004);
 CHECK(!memcmp(u,&saved,sizeof(saved)));
 SzData_SetupFromConstDeck(0,19);SzData_SetupFromConstDeck(1,20);
 SzGame_SetMenuNum(3,33);SzGame_SetMenuNum(4,33);tutorial_init(1);
 bool damage=false,hidden=false,walls=false,info=false,exodia=false;
 for(unsigned f=0;f<30000&&!tutorial_state()->blocked&&!tutorial_state()->complete;++f) {
  tutorial_animate(1);rendered_tick(f%12==0?0x40:0);const tutorial_state_t *s=tutorial_state();
  if(s->control==TUTORIAL_INFO&&s->info_card==346&&s->info_page==1)info=true;
  if(s->control==TUTORIAL_EXODIA) {
   CHECK(s->exodia.shown&&s->exodia.side==0);
   if(s->exodia.tick==EXODIA_FIRST_PULSE) {
    unsigned revision=s->revision;
    tutorial_tick(0);CHECK(s->revision==revision&&s->exodia.tick==EXODIA_FIRST_PULSE);
    exodia=true;
   }
  }
  for(unsigned i=1;i<6;++i)if(s->units[1][i].active&&!s->units[1][i].visible)hidden=true;
  if(s->terrain[6*7+3]==8)walls=true;
  if(s->control==TUTORIAL_BATTLE&&s->battle_cards[1]==346) {
   CHECK(s->battle_effect_damage[0]==500&&s->battle_effect_damage[1]==0);
   CHECK(SzDuel_GetLP(0)==(!s->battle_effect_applied?500:0));
   CHECK(SzDuel_GetLP(1)==(!s->battle_lp_applied?500:0));
   CHECK(SzDuel_GetGraveCount(1)==(!s->battle_resolved?0:1));
   if(s->battle_post_ticks==C509_DAMAGE_TICK-1) {
    for(unsigned n=0;n<5;++n)tutorial_tick(0); /* no submitted frame */
    CHECK(s->battle_post_ticks==C509_DAMAGE_TICK-1&&SzDuel_GetLP(0)==500);damage=true;
   }
  }
 }
 CHECK(damage&&hidden&&walls&&info&&exodia);
 CHECK(tutorial_state()->complete&&!tutorial_state()->blocked&&tutorial_step()==0x40);
 CHECK(tutorial_state()->battles==2&&SzDuel_GetLP(0)==4000&&SzDuel_GetLP(1)==4000);
 CHECK(SzDuel_GetTurnCount()==1&&SzDuel_GetTurnOwner()==0&&SzDuel_GetGraveCount(1)==1);
 for(unsigned i=0;i<49;++i)CHECK(tutorial_state()->terrain[i]==7);
 for(unsigned i=1;i<6;++i)CHECK(!tutorial_state()->units[1][i].active);
 CHECK(tutorial_state()->units[0][1].card==57&&tutorial_state()->units[0][4].card==54);
 tutorial_state_t frozen=*tutorial_state();DuelStateBytes core=duelState;
 for(unsigned i=0;i<60;++i)rendered_tick(0x40);
 CHECK(!memcmp(&core,&duelState,sizeof(core))&&tutorial_state()->revision==frozen.revision);
 puts("DOTR LESSON TWO PASS completion=0x40 destruction_500_once=1 stale_frame_held=1 hidden_units=1 labyrinth=1 card_info=1 equip_lists=3");
 return 0;
}
static int camera_selftest(void) {
 tutorial_init(0);practice_camera_pose_t saved;func_0027FAB0(&saved);
 CHECK(!memcmp(&saved,&tutorial_state()->camera.current,32)&&saved.polar[0]==450);
 /* Exact unit identity even when the same card appears on both sides. */
 SzDuel_AddUnit(0,2,5,156,0);SzDuel_AddUnit(1,4,1,156,0);
 func_00172510(0x9c);CHECK(tutorial_state()->focus_side==0&&tutorial_state()->camera.to.target[0]<0);
 func_00172510(3);CHECK(tutorial_state()->focus_side==1&&tutorial_state()->camera.to.target[0]>0);
 func_00172510(0x3c);CHECK(fabsf(shz_fmodf(6.2831855f+tutorial_state()->camera.to.polar[1],6.2831855f)-0xc7ff*PRACTICE_ANGLE)<.000001f);
 func_00172510(0);CHECK(tutorial_state()->focus_side==1&&tutorial_state()->focus_card==tutorial_state()->units[1][0].card);
 CHECK(fabsf(tutorial_state()->camera.to.polar[0]-(63.0f+62.98055648803711f))<.00001f);
 func_0027FA30(&saved,0);rendered_tick(0);CHECK(!memcmp(saved.target,tutorial_state()->camera.current.target,16)&&fabsf(saved.polar[0]-tutorial_state()->camera.current.polar[0])<.0001f&&fabsf(saved.polar[1]-tutorial_state()->camera.current.polar[1])<.000001f&&saved.polar[2]==tutorial_state()->camera.current.polar[2]);
 TaView_ReqStdCompleteView(30);
 unsigned held_step=tutorial_step();
 for(unsigned i=1;i<=30;++i) {
  unsigned revision=tutorial_frame_token();rendered_tick(0);
  CHECK(fabsf(tutorial_state()->camera.current.polar[0]-(450+50*(float)i/30))<.0001f);
  CHECK(tutorial_step()==held_step);
  practice_camera_t frozen=tutorial_state()->camera;
  duel_hud_t frozen_hud=tutorial_state()->hud;
  tutorial_frame_submitted(revision);tutorial_tick(0);
  CHECK(!memcmp(&frozen,&tutorial_state()->camera,sizeof(frozen)));
  CHECK(!memcmp(&frozen_hud,&tutorial_state()->hud,sizeof(frozen_hud)));
 }
 CHECK(!practice_camera_moving(&tutorial_state()->camera)&&tutorial_step()==held_step);
 rendered_tick(0);rendered_tick(0);CHECK(tutorial_state()->message_open);
 func_0027FA30(&saved,4);for(unsigned i=0;i<4;++i)rendered_tick(0);
 CHECK(!memcmp(saved.target,tutorial_state()->camera.current.target,16)&&fabsf(saved.polar[0]-tutorial_state()->camera.current.polar[0])<.0001f&&fabsf(saved.polar[1]-tutorial_state()->camera.current.polar[1])<.000001f&&saved.polar[2]==tutorial_state()->camera.current.polar[2]);
 TaView_ReqHalfFarView(30);CHECK(tutorial_state()->camera.current.polar[0]==900&&tutorial_state()->camera.duration==30);
 rendered_tick(0);CHECK(tutorial_state()->camera.current.polar[0]==900);
 practice_camera_t arc={.current=saved};practice_camera_pose_t back=saved;back.polar[1]+=32768*PRACTICE_ANGLE;
 practice_camera_request(&arc,back,2);CHECK(arc.to.polar[1]<arc.from.polar[1]);
 CHECK(practice_camera_step(&arc)&&practice_camera_step(&arc)&&!practice_camera_step(&arc));
 /* Source InitTurn uses the next cursor, its saved orbit and 32 updates. */
 tutorial_init(0);scripted_end_turn();
 CHECK(SzDuel_GetTurnOwner()==1&&tutorial_state()->turn_camera);
 CHECK(tutorial_state()->camera.duration==32);
 CHECK(tutorial_state()->camera.to.target[2]==-150&&tutorial_state()->camera.to.target[1]==40);
 CHECK(tutorial_state()->camera.to.polar[0]==200);
 for(unsigned i=0;i<32;++i)rendered_tick(0);
 CHECK(!tutorial_state()->turn_camera);
 CHECK(fabsf(tutorial_state()->camera.current.polar[1]-0xc000*PRACTICE_ANGLE)<.000001f);
 CHECK(SzDuel_SetPlayerCur(1,2,1));
 CHECK(tutorial_state()->camera.current.target[0]==-50&&tutorial_state()->camera.current.target[2]==-100);
 puts("DOTR CAMERA PASS snapshot_bytes=32 exact_unit_identity=1 timed_restore=1 half_far_duration=1 stale_frame_held=1 script_waits_for_camera_retirement=1");return 0;
}
#ifndef __DREAMCAST__
static void camera_trace(const tutorial_state_t *s) {
 const char *path=getenv("DOTR_CAMERA_TRACE");if(!path)return;
 static practice_camera_pose_t last;static FILE *f;
 if(!memcmp(&last,&s->camera.current,sizeof(last)))return;
 if(!f){f=fopen(path,"w");assert(f);}last=s->camera.current;
 fprintf(f,"%u",tutorial_step());for(unsigned i=0;i<4;++i)fprintf(f," %.9g",last.target[i]);
 for(unsigned i=0;i<4;++i)fprintf(f," %.9g",last.polar[i]);fputc('\n',f);fflush(f);
}
#endif
static unsigned deployed_units(unsigned side) {
 unsigned count=0;for(unsigned i=0;i<11;++i)count+=tutorial_state()->units[side][i].active;return count;
}
static int hand_arrival_selftest(void) {
 /* Retained cards rise together; exactly five updates per newly drawn card. */
 for(unsigned retained=0;retained<=5;++retained) {
  hand_arrival_t h=hand_arrival_begin(retained,5);unsigned sounds=0;
  for(unsigned tick=1;tick<=8+5*(5-retained);++tick) {
   sounds+=hand_arrival_step(&h);
   CHECK(h.rise==(tick<8?tick*16:128));
   CHECK(h.next==retained+(tick>8?(tick-8)/5:0));
   CHECK(hand_arrival_ready(&h)==(tick==8+5*(5-retained)));
  }
  CHECK(sounds==5-retained&&!hand_arrival_step(&h));
 }
 tutorial_init(0);
 for(unsigned f=0;f<3000&&tutorial_state()->control!=TUTORIAL_HAND&&!tutorial_state()->blocked;++f)rendered_tick(f%12==0?0x40:0);
 const tutorial_state_t *s=tutorial_state();CHECK(s->control==TUTORIAL_HAND&&!s->hand_arrival.rise&&!s->hand_arrival.next);
 unsigned step=tutorial_step(),hand=SzDuel_GetHandCount(0),deck=SzDuel_GetDeckCount(0);
#ifndef __DREAMCAST__
 extern unsigned test_draw_sound_count(void);unsigned sounds=test_draw_sound_count();
#endif
 for(unsigned i=0;i<24;++i) {
  rendered_tick(0x40);CHECK(tutorial_step()==step&&s->control==TUTORIAL_HAND);
  CHECK(SzDuel_GetHandCount(0)==(s32)hand&&SzDuel_GetDeckCount(0)==(s32)deck);
  hand_arrival_t frozen=s->hand_arrival;unsigned revision=s->revision;
  tutorial_tick(0x40);CHECK(!memcmp(&frozen,&s->hand_arrival,sizeof(frozen))&&s->revision==revision);
 }
 CHECK(hand_arrival_ready(&s->hand_arrival));
#ifndef __DREAMCAST__
 CHECK(test_draw_sound_count()==sounds+5);
#endif
 for(unsigned f=0;f<3000&&!(s->control==TUTORIAL_PLACE&&s->card_ticks==15)&&!s->blocked;++f)rendered_tick(f%12==0?0x40:0);
 CHECK(s->control==TUTORIAL_PLACE&&s->card_ticks==15&&!s->card_deploy);
 /* The source lesson explains the centered card before requesting placement.
  * Without another confirmation, it must not silently deploy or spend power. */
 unsigned power=SzDuel_GetSummonPower(0);
 for(unsigned i=0;i<30;++i)rendered_tick(0);
 CHECK(s->control==TUTORIAL_PLACE&&s->card_ticks==15&&!s->card_deploy);
 CHECK(SzDuel_GetHandCount(0)==(s32)hand&&SzDuel_GetSummonPower(0)==(s32)power);
 puts("DOTR HAND ARRIVAL PASS retained0to5=1 draw_each5=1 sounds_once=1 input_held=1 stale_frame_held=1 centered_card_waits=1 inventory_unchanged=1");return 0;
}
int tutorial_selftest(void) {
 CHECK(movement_selftest()==0);
 CHECK(hand_arrival_selftest()==0);
 CHECK(camera_selftest()==0);
 tutorial_init(0);unsigned token=tutorial_frame_token();
 tutorial_tick(0x40);CHECK(tutorial_step()==0); /* no submitted frame */
 tutorial_frame_submitted(token-1);tutorial_tick(0x40);CHECK(tutorial_step()==0);
 rendered_tick(0);CHECK(tutorial_step()==2);
 tutorial_frame_submitted(token);tutorial_tick(0x40);CHECK(tutorial_step()==2);
 bool hand=false,place=false,summon=false,moved=false;unsigned battles=0,blur_seen=0;
 bool capture_landed=false,capture_moving=false,capture_committed=false;
 bool spell_view=false,spell_popup=false,spell_return=false,spell_finished=false;
 unsigned spell_hud=0;
 practice_camera_pose_t spell_original={0};
 bool deploying=false;unsigned deployments=0,deploy_hand=0,deploy_units=0,deploy_side=0;
 unsigned surrender_open_mask=0,surrender_close_mask=0;bool surrender_yes_seen=false,surrender_cancel_seen=false;
 for(unsigned f=0;f<30000&&!tutorial_state()->blocked;++f) {
  tutorial_animate(1);rendered_tick(f%12==0?0x40:0);
  const tutorial_state_t *s=tutorial_state();
  if(s->control==TUTORIAL_SURRENDER) {
   CHECK(s->surrender_slide<=64&&s->surrender_slide%8==0);
   if(s->surrender_closing) {
    CHECK(!s->surrender_choice);surrender_close_mask|=1u<<(s->surrender_slide/8-1);surrender_cancel_seen=true;
   } else surrender_open_mask|=1u<<(s->surrender_slide/8);
   surrender_yes_seen|=s->surrender_choice!=0;
   unsigned slide=s->surrender_slide,revision=s->revision,step=tutorial_step();
   tutorial_tick(0); /* A dropped display must not consume the dialog slide. */
   CHECK(s->surrender_slide==slide&&s->revision==revision&&tutorial_step()==step);
  }
  if(s->control==TUTORIAL_PLACE&&s->card_deploy) {
   if(!deploying) {
    deploying=true;deploy_side=SzDuel_GetTurnOwner();deploy_hand=SzDuel_GetHandCount(deploy_side);
    deploy_units=deployed_units(deploy_side);CHECK(!s->card_ticks);
   }
   CHECK(s->card_ticks<30&&SzDuel_GetHandCount(deploy_side)==(s32)deploy_hand);
   CHECK(deployed_units(deploy_side)==deploy_units);
   unsigned tick=s->card_ticks,revision=s->revision;tutorial_tick(0);
   CHECK(s->card_ticks==tick&&s->revision==revision);
  } else if(deploying) {
   CHECK(s->control==TUTORIAL_BOARD&&s->card_ticks==30);
   CHECK(SzDuel_GetHandCount(deploy_side)==(s32)deploy_hand-1);
   CHECK(deployed_units(deploy_side)==deploy_units+1);
   deploying=false;++deployments;
  }
  if(s->control==TUTORIAL_SPELL) {
   CHECK(s->hud.slide>=spell_hud);spell_hud=s->hud.slide;
   if(s->spell_phase==5&&s->activation.tick>=16)CHECK(s->hud.slide==128);
   if(s->spell_phase>=4) {
    CHECK(s->units[s->spell_side][s->spell_slot].active&&s->units[s->spell_side][s->spell_slot].card==683);
    CHECK(!s->units[0][1].curse); /* Rules must not run during the activation card. */
   } else if(!spell_view) {spell_original=s->camera.from;spell_view=true;CHECK(s->camera.duration==32);}
   if(s->spell_phase==1) {CHECK(s->message_open&&s->message==0x108&&!s->message_kind);spell_popup=true;}
   if(s->spell_phase==3) {CHECK(!s->message_open&&s->camera.duration==32);spell_return=true;}
   unsigned tick=s->spell_ticks,revision=s->revision;practice_camera_t camera=s->camera;
   tutorial_tick(0); /* render acknowledgement is still required */
   CHECK(s->spell_ticks==tick&&s->revision==revision&&!memcmp(&camera,&s->camera,sizeof(camera)));
  } else if(s->spells&&!spell_finished) {
   CHECK(spell_view&&spell_popup&&spell_return&&!s->message_open);
   CHECK(DUEL_STATE->f67.windowsDraw==!!SzDuel_GetWindowDisp());
   for(unsigned i=0;i<3;++i) {
    CHECK(fabsf(s->camera.current.target[i]-spell_original.target[i])<.001f);
    CHECK(fabsf(s->camera.current.polar[i]-spell_original.polar[i])<.001f);
   }
   spell_finished=true;
  }
  CHECK(s->blur_level==0||s->blur_level==4||s->blur_level==6);
  blur_seen|=1u<<s->blur_level;
  if(s->control!=TUTORIAL_BATTLE)CHECK(!s->blur_level);
#ifndef __DREAMCAST__
  camera_trace(s);
#endif
  if(s->battles!=battles) {
   static const unsigned expected[8][4]={{4000,3800,0,1},{4000,3800,0,2},{3900,3800,1,2},{4000,4000,2,3},{4000,4000,2,4},{3400,4000,2,4},{4000,4000,2,4},{4000,2400,2,4}};
   CHECK(s->battles==battles+1&&battles<8);
   CHECK(SzDuel_GetLP(0)==(s32)expected[battles][0]&&SzDuel_GetLP(1)==(s32)expected[battles][1]);
   CHECK(SzDuel_GetGraveCount(0)==(s32)expected[battles][2]&&SzDuel_GetGraveCount(1)==(s32)expected[battles][3]);
   if(s->battle_capture_pending) {
    const tutorial_unit_t *a=&s->units[s->battle_side][s->battle_attacker];
    CHECK(a->active&&!a->move_x&&!a->move_z);
    CHECK(a->x!=s->battle_post_x||a->z!=s->battle_post_z);
    capture_landed=true;
   }
   ++battles;
  }
  if(s->control==TUTORIAL_BATTLE&&s->battle_resolved&&s->battle.destroy_defend&&!s->battle.destroy_attack) {
   const tutorial_unit_t *a=&s->units[s->battle_side][s->battle_attacker];
   if(s->battle_capture_pending&&(a->move_x||a->move_z)) {
    CHECK(a->x!=s->battle_post_x||a->z!=s->battle_post_z);
    capture_moving=true;
   }
   if(!s->battle_capture_pending) {
    CHECK(a->x==s->battle_post_x&&a->z==s->battle_post_z&&!a->move_x&&!a->move_z);
    capture_committed=true;
   }
  }
  if(s->control==TUTORIAL_BATTLE&&s->battle_ticks==0) {
   DuelStateBytes paused=duelState;unsigned step=tutorial_step();
   for(unsigned n=0;n<5;++n)tutorial_tick(0); /* no new submitted frame */
   CHECK(s->battle_ticks==0&&tutorial_step()==step&&memcmp(&paused,&duelState,sizeof(paused))==0);
  }
  if(tutorial_step()==0x25)CHECK(SzDuel_GetTurnOwner()==1&&SzDuel_GetTurnCount()==1&&SzDuel_GetSummonPower(1)==4);
  if(tutorial_step()==0x32)CHECK(SzDuel_GetTurnOwner()==0&&SzDuel_GetTurnCount()==2&&SzDuel_GetSummonPower(0)==3&&SzDuel_GetSummonPower(1)==1);

  if(tutorial_step()>=0x70&&tutorial_step()<=0x85) {
   const tutorial_unit_t *u=&s->units[0][2];unsigned step=tutorial_step();
   CHECK(u->active&&u->card==626&&u->x==3&&u->z==5);
   if(step==0x72||step==0x74||step==0x77||step==0x7a||step==0x83||step==0x84)CHECK(u->flags&8);
   if(step==0x73||step==0x75||step==0x78||step==0x79||step==0x7b||step==0x7c)CHECK(!(u->flags&8));
   if(step==0x7e||step==0x80||step==0x84)CHECK(u->flags&4);
   if(step==0x7f||step==0x81)CHECK(!(u->flags&4));
   if(step==0x85)CHECK(s->control==TUTORIAL_BOARD&&(u->flags&61)==61);
  }
  if(tutorial_step()<0x25&&s->control==TUTORIAL_HAND) {hand=true;CHECK(SzDuel_GetDeckCount(0)==35&&SzDuel_GetHandCount(0)==5);}
  if(tutorial_step()<0x25&&s->control==TUTORIAL_PLACE) {place=true;CHECK(SzDuel_InqHand(0,s->hand_slot)==156);}
  if(tutorial_step()<0x25&&s->units[0][1].active) {
   summon=true;CHECK(s->units[0][1].card==156&&SzDuel_GetHandCount(0)==4&&!SzDuel_InqHandPhase(0));
   CHECK(SzDuel_GetSummonPower(0)==4-(SzDuel_GetCardConstInfo(156)->lvAttr>>4));
   if(s->units[0][1].z==4) {moved=true;CHECK(s->units[0][1].x==3&&(s->units[0][1].flags&1));}
  }
 }

 CHECK(hand&&place&&summon&&moved&&deployments&&!deploying);
 CHECK(capture_landed&&capture_moving&&capture_committed);
 CHECK(surrender_open_mask==511&&surrender_close_mask==255&&surrender_yes_seen&&surrender_cancel_seen);
 CHECK(!tutorial_state()->surrender_slide&&!tutorial_state()->surrender_closing);
 CHECK(blur_seen==((1u<<0)|(1u<<4)|(1u<<6))&&!tutorial_state()->blur_level);
 CHECK(tutorial_state()->spells==1&&spell_finished);
 CHECK(SzDuel_GetGraveCount(0)==3);
 CHECK(tutorial_state()->info_card==683&&tutorial_state()->info_page==1&&tutorial_state()->control==TUTORIAL_BOARD);
 CHECK(!tutorial_state()->blocked&&tutorial_step()==0x9e&&battles==8&&tutorial_state()->complete);
 CHECK(SzDuel_GetTurnOwner()==0&&SzDuel_GetLP(0)==800&&SzDuel_GetLP(1)==2400);
 DuelStateBytes frozen=duelState;
 for(unsigned i=0;i<60;++i)rendered_tick(0x40);
 CHECK(memcmp(&frozen,&duelState,sizeof(frozen))==0); /* no synthetic completion */
 tutorial_init(0);rendered_tick(0x800);CHECK(tutorial_state()->exit_requested);
 /* A script can make several changes before discovering an unported provider.
  * Revert the entire operation, including message/camera/controller state. */
 tutorial_init(0);SzDuel_AddUnit(0,2,4,156,0);SzDuel_AddUnit(0,3,3,156,0);u16 step=0x38;memcpy(duelState.b+0x1a2,&step,2);func_0027F890(128,-1,0);
 tutorial_frame_submitted(tutorial_frame_token());
 frozen=duelState;tutorial_unit_t saved[2][11];memcpy(saved,tutorial_state()->units,sizeof(saved));
 rendered_tick(0);CHECK(tutorial_state()->blocked==0x10001&&tutorial_step()==0x38);
 CHECK(memcmp(&frozen,&duelState,sizeof(frozen))==0&&memcmp(saved,tutorial_state()->units,sizeof(saved))==0);
 unsigned missing_model=0;
 while(missing_model<683&&(missing_model==CARD_REJECTED||tutorial_has_model(missing_model)))++missing_model;
 if(missing_model<683) {
  tutorial_init(0);SzDuel_AddUnit(0,3,4,missing_model,0);
  CHECK(tutorial_state()->blocked==0x20000u+missing_model&&!tutorial_state()->units[0][1].active);
 }
 tutorial_init(0);SzDuel_AddUnit(0,3,4,156,0);
 CHECK(!SzEffect_IsModelStandby2(1));tutorial_frame_submitted(tutorial_frame_token());CHECK(SzEffect_IsModelStandby2(1));
 unsigned old=tutorial_frame_token();CHECK(SzDuel_MoveUnit(0,1,3,3));tutorial_frame_submitted(old);CHECK(!SzEffect_IsModelStandby2(1));
 tutorial_frame_submitted(tutorial_frame_token());CHECK(SzEffect_IsModelStandby2(1));
 CHECK(full_board_hand_selftest()==0);CHECK(summon_range_selftest()==0);CHECK(move_range_selftest()==0);CHECK(magic_overrun_selftest()==0);CHECK(lesson_two_selftest()==0);CHECK(spell_info_selftest()==0);CHECK(posture_selftest()==0);CHECK(spellbind_selftest()==0);tutorial_init(0);puts("DOTR TUTORIAL PASS opening_hand=1 summon_156=1 neutral_move=1 turns=2 battles=8 posture_sequence=1 spell_activation=1 lesson_one_complete=1 stale_frame_rejected=1");return duel_ui_selftest();
}
int duel_ui_selftest(void) {
 tutorial_init(0);duel_ui_state_t v=duel_ui_state();
 CHECK(v.card==60&&v.leader&&!v.hidden&&v.attack==0&&v.defense==0&&v.players[0].deck==40&&v.players[1].deck==40);
 CHECK(!v.players[0].human&&!v.players[1].human&&!v.players[0].hide_counts&&!v.players[1].hide_counts);
 SzDuel_SetPlayer(0,100);SzDuel_SetPlayer(1,7);v=duel_ui_state();
 CHECK(v.players[0].human&&!v.players[1].human&&!v.players[0].hide_counts&&v.players[1].hide_counts);
 SzDuel_SetPlayer(0,7);SzDuel_SetPlayer(1,100);v=duel_ui_state();
 CHECK(!v.players[0].human&&v.players[1].human&&v.players[0].hide_counts&&!v.players[1].hide_counts);
 tutorial_init(0);v=duel_ui_state();
 CHECK(v.players[0].lp==4000&&v.players[1].power==4&&v.players[0].hand==0&&v.players[0].grave==0);
 SzDuel_CalcLP(1,DUEL_CALC_SUB,800);duel_draw_hand(0,60);SzDuel_AddGrave(1,321);
 v=duel_ui_state();CHECK(v.players[1].lp==3200&&v.players[0].deck==35&&v.players[0].hand==5&&v.players[1].grave==1);
 SzDuel_AddUnit(1,3,3,156,0);SzDuel_SetPlayerCur(0,3,3);
 v=duel_ui_state();CHECK(v.command_guide==0);
 CHECK(v.hidden&&v.card==CARD_NONE&&v.card_side==1&&v.players[1].monsters==1);
 SzDuel_SetUnitStatus(1,1,2,1);v=duel_ui_state();CHECK(v.level==4&&v.summon_cost==4);CHECK(v.command_guide==11);CHECK(!v.hidden&&v.card==156&&!v.leader&&v.attack==1400&&v.defense==1200);Ta_SetUnitCurseRest(1,1,2);v=duel_ui_state();CHECK(v.bind==2);Ta_SetUnitCurseRest(1,1,255);v=duel_ui_state();CHECK(v.bind==255);Ta_SetUnitCurseRest(1,1,0);v=duel_ui_state();CHECK(v.bind==0);
 SzDuel_SetPlayerCur(0,2,3);v=duel_ui_state();CHECK(!v.hidden&&v.card==CARD_NONE&&v.field==7&&v.bind==0);
 tutorial_init(0);SzDuel_SetWindowDisp(1);SzDuel_SetWindowDraw(1);
 SzDuel_AddUnit(0,3,4,156,0);SzDuel_SetUnitStatus(0,1,4,1);SzDuel_SetField(3,4,3);
 SzDuel_AddUnit(1,3,3,21,0);SzDuel_SetPlayerCur(0,3,4);
 scripted_posture(0x84);CHECK(tutorial_state()->control==TUTORIAL_MOVE);
 SzDuel_SetPlayerCur(0,3,3);
 for(unsigned i=0;i<16;++i)rendered_tick(0);
 v=duel_ui_presented_state();
 CHECK(v.banner.card==156&&v.banner.attack==1900&&v.banner.terrain_grade==1&&v.banner.move_range==2);
 CHECK(v.comparison_slide==128&&v.comparison.hidden&&v.comparison.card==CARD_NONE);
 SzDuel_SetUnitStatus(1,1,4,1);
 v=duel_ui_presented_state();CHECK(v.comparison.card==21&&!v.comparison.hidden&&v.comparison.side==1);
 SzDuel_SetPlayerCur(0,2,4);
 for(unsigned i=0;i<8;++i)rendered_tick(0);
 CHECK(duel_ui_presented_state().comparison_slide==0);
 tutorial_init(0);puts("DOTR DUEL UI PASS live_counters=1 opponent_hidden=1 reveal=1 empty_square=1 comparison_slide=1 terrain_and_move_badges=1");return 0;
}
