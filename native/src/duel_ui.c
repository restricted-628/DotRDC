#include "duel_ui.h"
#include "fusion_motion.h"
#include "practice.h"
static void describe_card(duel_ui_banner_t *banner,unsigned card,unsigned side) {
 const CardConstInfo *c=SzDuel_GetCardConstInfo(card);
 banner->card=card;banner->side=side;banner->rank=SzData_GetRank(side,card);
 if(c->kind>>5)return;
 banner->attack=c->apWithFlags&8191;banner->defense=c->dpWithFlags&8191;
 banner->monster_effect=duel_monster_effects[card][0][0]!=UINT32_MAX||
                        duel_monster_effects[card][0][1]!=UINT32_MAX;
}
static duel_ui_banner_t square_banner(const tutorial_state_t *t,unsigned viewer,unsigned x,unsigned z) {
 duel_ui_banner_t banner={.card=CARD_NONE,.side=viewer};
 for(unsigned side=0;side<2;++side)for(unsigned i=0;i<11;++i) {
  const tutorial_unit_t *u=&t->units[side][i];
  if(!u->active||u->x!=x||u->z!=z)continue;
  unsigned controller=side^((u->flags&2)!=0);
  banner.side=side;banner.leader=i==0;
  banner.hidden=controller!=viewer&&i!=0&&!(u->flags&4);
  if(banner.hidden)return banner;
  describe_card(&banner,u->card,side);
  banner.bind=tutorial_unit_bind(u);
  banner.move_range=tutorial_unit_move_range(side,i);
  if(!i) {
   unsigned deck=SzDuel_GetDeckCount(side),flags=SzDuel_InqDestinyFlag(side);
   banner.summon_ready=viewer==controller&&SzDuel_InqHandPhase(side)&&(deck||SzDuel_GetHandCount(side));
   banner.destiny_ready=deck&&flags&&!(flags&0x80);
   if(SzGame_GetMenuNum(28)&(1u<<side))for(unsigned ability=4;ability<=16;++ability)
    if(duel_card_leader_ability(u->card,side,ability))banner.leader_abilities|=1u<<ability;
  } else if(i<6) {
   int bonus=duel_terrain_bonus(u->card,t->terrain[z*7+x]);
   banner.terrain_grade=bonus>0?1:bonus<0?2:0;
   int adjustment=tutorial_unit_stat_bonus(t,u);
   banner.attack=duel_field_stat(banner.attack,adjustment);
   banner.defense=duel_field_stat(banner.defense,adjustment);
  }
  return banner;
 }
 return banner;
}
/* lSzDuel_DrawWindow_CommandGuide_Pipe: retail state/variant selection,
 * translated to the committed native state (no PS2 packet interpretation). */
static int command_guide(const tutorial_state_t *t,const duel_ui_state_t *v) {
 unsigned controller=v->card_side^((v->flags&2)!=0);
 switch(t->control) {
 case TUTORIAL_BOARD:
  if(v->card==CARD_NONE||v->hidden)return 0;
  if(controller!=v->side)return 11;
  if(v->leader) {
   if(SzDuel_InqHandPhase(v->side)&&v->players[v->side].deck+v->players[v->side].hand)
    return v->flags&1?3:1;
   if(v->players[v->side].hand)return v->flags&1?4:2;
  }
  return (v->flags&1)||v->bind?11:10;
 case TUTORIAL_MOVE: {
  const tutorial_unit_t *selected=&t->units[v->side][t->selected_unit];
  if(v->x==t->origin_x&&v->z==t->origin_z)
   return t->selected_unit?(selected->flags&16?13:12):5;
  /* The translucent preview follows the cursor while the unit stays put.
   * Find the destination occupant independently of the selected unit. */
  for(unsigned side=0;side<2;++side)for(unsigned i=0;i<11;++i) {
   const tutorial_unit_t *u=&t->units[side][i];
   if(u==selected||!u->active||u->x!=v->x||u->z!=v->z)continue;
   bool friendly=(side^((u->flags&2)!=0))==v->side;
   return t->selected_unit?(friendly?14:15):(friendly?6:5);
  }
  return 5;
 }
 case TUTORIAL_SUMMON_SQUARE:return tutorial_summon_square(v->side,v->x,v->z)?7:-1;
 case TUTORIAL_HAND:
 case TUTORIAL_HAND_REVIEW:return 8;
 case TUTORIAL_PLACE:
  return t->combo.preview&&(t->card_ticks<FUSION_HAND_REVEAL||t->combo.preview_return)?-1:9;
 case TUTORIAL_SURRENDER:return 18;
 case TUTORIAL_INFO:return -1;
 default:return -1;
 }
}
static duel_ui_state_t state_for_side(unsigned side) {
 const tutorial_state_t *t=tutorial_state();duel_ui_state_t v={0};
 v.side=side;v.turn=SzDuel_GetTurnCount();v.phase=t->control;v.card=CARD_NONE;v.card_side=v.side;
 bool board_card=false;
 const DuelPlayer *p=DUEL_PLAYER(v.side);v.x=p->cursorX;v.z=p->cursorZ;v.field=t->terrain[v.z*7+v.x];
 bool human[2]={SzDuel_GetPlayer(0)>=100,SzDuel_GetPlayer(1)>=100};
 unsigned owner=SzDuel_GetTurnOwner();
 unsigned viewer=t->live?0:side;
 int stat_modifier=0;
 for(unsigned s=0;s<2;++s) {
  duel_ui_player_t *q=&v.players[s];q->lp=SzDuel_GetLP(s);q->power=SzDuel_GetSummonPower(s);q->deck=SzDuel_GetDeckCount(s);
  q->human=human[s];
  q->hide_counts=t->live?s==1:(human[0]||human[1])&&(human[owner]!=(owner==s));
  q->hand=SzDuel_GetHandCount(s);q->grave=SzDuel_GetGraveCount(s);q->leader=t->units[s][0].card;
  for(unsigned i=1;i<11;++i)if(t->units[s][i].active) {if(i<6)++q->monsters;else ++q->spells;}
  for(unsigned i=0;i<11;++i) {
   const tutorial_unit_t *u=&t->units[s][i];
   if(u->active&&u->x==v.x&&u->z==v.z) {
    v.hidden=s!=viewer&&i!=0&&!(u->flags&4);v.card=v.hidden?CARD_NONE:u->card;v.card_side=s;v.bind=tutorial_unit_bind(u);v.flags=u->flags;v.leader=i==0;board_card=true;
    stat_modifier=u->equip_bonus+u->stat_modifier+tutorial_leader_stat_bonus(s^((u->flags&2)!=0),u->card,v.x,v.z);
   }
  }
 }
 if(tutorial_control_has_hand(t->control)&&owner==side) {
  v.in_hand=true;v.hidden=t->live&&side!=viewer;
  v.card=v.hidden?CARD_NONE:SzDuel_InqHand(v.side,t->hand_slot)&4095;
  v.card_side=v.side;board_card=false;v.bind=0;v.flags=0;v.leader=false;
 }
 const practice_state_t *practice=practice_state();
 if(t->control==TUTORIAL_INFO) {
  v.card=t->info_card;v.card_side=t->info_side;v.hidden=false;
  v.in_hand=false;board_card=false;v.bind=0;v.flags=0;v.leader=false;
 }
 if(practice->grave) {
  v.card_side=practice->grave_side;
  v.card=practice_grave_card(v.card_side,practice->grave_start[v.card_side]+practice->grave_cursor[v.card_side]);
  v.hidden=false;v.in_hand=false;board_card=false;v.bind=0;v.flags=0;v.leader=false;
 }
 if(practice->inspect) {
  if(practice->inspect_from_hand) {v.card=SzDuel_InqHand(v.side,practice->inspect_hand_slot)&4095;board_card=false;}
  v.in_hand=false;
 }
 if(v.card!=CARD_NONE) {
  const CardConstInfo *c=SzDuel_GetCardConstInfo(v.card);
  v.level=c->lvAttr>>4;
  v.summon_cost=v.in_hand?tutorial_summon_cost(v.side,v.card):v.level;
  if(v.in_hand) {
   int tagged_cost=-1;
   for(int slot=0;slot<SzDuel_GetHandCount(v.side);++slot) {
    int raw=SzDuel_InqHand(v.side,slot);
    if(raw<4096)continue;
    int level=tutorial_summon_cost(v.side,raw&4095);
    if(level>tagged_cost)tagged_cost=level;
   }
   if(tagged_cost>=0)v.summon_cost=tagged_cost;
  }
  v.rank=SzData_GetRank(v.card_side,v.card);
  if((c->kind>>5)==0&&!v.leader) {
   int terrain_bonus=board_card?duel_terrain_bonus(v.card,v.field)+stat_modifier:0;
   v.attack=duel_field_stat(c->apWithFlags&8191,terrain_bonus);
   v.defense=duel_field_stat(c->dpWithFlags&8191,terrain_bonus);
  }
 }
 v.command_guide=practice->inspect?-1:practice->grave?17:command_guide(t,&v);
 return v;
}
/* Controls and inspection always see the live owner. Only the sliding HUD
 * uses the side/turn latched at its hidden endpoint. */
duel_ui_state_t duel_ui_state(void) {return state_for_side(SzDuel_GetTurnOwner());}
duel_ui_state_t duel_ui_presented_state(void) {
 const tutorial_state_t *t=tutorial_state();
 const duel_hud_t *hud=&t->hud;
 duel_ui_state_t v=state_for_side(hud->side);v.turn=hud->turn;v.hud_offset=hud->slide;
 v.comparison.card=CARD_NONE;
 unsigned viewer=t->live?0:v.side;
 if(v.in_hand) {
  v.banner=square_banner(t,viewer,v.x,v.z);
  if(v.card!=CARD_NONE) {
   describe_card(&v.comparison,v.card,v.card_side);
   if(t->control==TUTORIAL_HAND||t->control==TUTORIAL_HAND_REVIEW)v.comparison_slide=t->hand_arrival.rise;
   else if(!t->card_deploy&&t->card_ticks<8)v.comparison_slide=128-16*t->card_ticks;
  }
 } else {
  unsigned x=v.x,z=v.z;
  if(t->control==TUTORIAL_MOVE&&v.side==(unsigned)SzDuel_GetTurnOwner()) {x=t->origin_x;z=t->origin_z;}
  v.banner=square_banner(t,viewer,x,z);
  if(hud->comparison_slide) {
   v.comparison=square_banner(t,viewer,hud->comparison_x,hud->comparison_z);
   v.comparison_slide=hud->comparison_slide;
  }
 }
 return v;
}
