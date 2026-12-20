/* Admitted no-trigger paths of Ta_Do_EndPhase (0x2724f0),
 * Ta_Do_StandbyPhase (0x267c50), Battle (0x246810), Ta_Eff_BTL_001 and
 * Ta_DelUnit. These guards are prerequisites, not success stubs for effects. */
static bool ordinary_board(const tutorial_unit_t *moving) {
 if(t.live)return true;
 bool leaders_only=true;
 for(unsigned side=0;side<2;++side)for(unsigned slot=1;slot<11;++slot)
  if(t.units[side][slot].active)leaders_only=false;
 bool monster_move=moving&&moving!=&t.units[0][0]&&moving!=&t.units[1][0];
 for(unsigned s=0;s<2;++s) {
  const tutorial_unit_t *leader=&t.units[s][0];
  if(!leader->active)return false;
  if(SzGame_GetMenuNum(28)&(1u<<s)) {
   for(unsigned ability=4;ability<=16;++ability) {
    /* These abilities have no turn-phase targets with only leaders
     * present. A noncombat monster move can apply the forced reveal. */
    if((leaders_only||monster_move)&&(ability==4||ability==9||ability==10||ability==13||ability==14))continue;
    if(leader_ability(s,ability))return false;
   }
  }
  for(unsigned i=1;i<11;++i) {
   const tutorial_unit_t *u=&t.units[s][i];if(!u->active)continue;
   /* These set cards have no phase effects. Chk_TrapA and FinishMove
    * are checked separately at the point where a move or attack commits. */
   if(t.lesson==3&&(u->card==801||u->card==827||u->card==837)&&!(u->flags&2))continue;
   if(i>=6||u->card>=683||(u->flags&2))return false;
   for(unsigned e=0;e<5;++e) {
    const u32 *v=duel_monster_effects[u->card][e];
    if(v[0]==0xffffffff&&v[1]==0xffffffff)continue;
    /* Celtic Guardian's spell resistance has no branch in these no-spell
     * turn/battle paths. Do not apply that exception to a different effect. */
    if(u->card==156&&e==2&&v[0]==0x39fd&&v[1]==0)continue;
    /* The lesson-two destruction trigger is resolved after battle damage;
     * no other activation or natural-effect entry is admitted by this rule. */
    if(u->card==346&&e==4&&v[0]==0xdbd&&v[1]==0x101f4)continue;
    /* Open Flame Swordsman has already passed the flip-effect dispatch. */
    if(u->card==151&&e==0&&v[0]==0x1b5b&&v[1]==0x000a012c&&(u->flags&16))continue;
    /* Parrot Dragon's passive move flags are not a combat trigger. */
    if(u->card==144&&e==1&&v[0]==0x085b&&v[1]==0)continue;
    /* Wall Shadow's stat modifier is irrelevant to an empty-tile move. */
    if(u==moving&&u->card==368&&e==3&&v[0]==0x1265&&v[1]==0x03e803e8)continue;
    return false;
   }
  }
 }
 return true;
}
static void exodia_check(unsigned side) {
 const tutorial_unit_t *leader=&t.units[side][0];
 if((t.live?!leader_ability(side,2):t.lesson!=1)||t.exodia.shown||leader->card!=58)return;
 const unsigned parts[]={56,57,54,55};
 for(unsigned p=0;p<4;++p) {
  bool found=false;
  for(unsigned slot=1;slot<6&&!found;++slot) {
   const tutorial_unit_t *u=&t.units[side][slot];
   if(u->active&&u->visible&&u->card==parts[p]&&!(u->flags&3)&&(u->flags&16)&&!tutorial_unit_bind(u)&&
      abs((int)u->x-leader->x)<=1&&abs((int)u->z-leader->z)<=1) {
    t.exodia.slots[p]=slot;found=true;
   }
  }
  if(!found)return;
 }
 t.exodia.side=side;t.exodia.pending=true;
}
static void exodia_focus(unsigned slot,unsigned distance,unsigned updates,bool model) {
 unsigned side=t.exodia.side;
 camera_focus_unit(side,slot,distance,model?0x47ff:side?0xbfff:0x3fff,0x2000,updates,model);
}
static void begin_exodia(void) {
 t.control=TUTORIAL_EXODIA;t.exodia.camera=t.camera.current;
 t.exodia.pending=false;t.exodia.shown=true;t.exodia.tick=0;
 SzDuel_SetWindowDraw(0);SzDuel_CloseMsgPopup();
 platform_music(43,0);platform_music(43,1);
 exodia_focus(t.exodia.slots[0],50,0,true);
 platform_event("PRACTICE_EXODIA_BEGIN",t.exodia.side);
}
static void exodia_tick(void) {
 unsigned tick=++t.exodia.tick;
 if(tick<EXODIA_FIRST_PULSE&&tick%EXODIA_CUE_INTERVAL==0) {
  unsigned shot=tick/EXODIA_CUE_INTERVAL;
  if(shot<4)exodia_focus(t.exodia.slots[shot],50,0,true);
  else exodia_focus(0,200,0,true);
 }
 if(tick==4*EXODIA_CUE_INTERVAL+1) {
  SzSound_PlaySE(0,39);exodia_focus(0,50,8,true);
 }
 if(tick==EXODIA_FIRST_PULSE)exodia_focus(0,180,0,false);
 /* Ta_Eff_109 launches C620 for the limbs in reverse order, then the head.
  * The tutorial branch ends after these field effects and the board fade. */
 for(unsigned i=0;i<5;++i) {
  unsigned start=EXODIA_FIRST_PULSE+i*EXODIA_CUE_INTERVAL;
  if(tick==start+1)SzSound_PlaySE(1,84);
  if(tick==start+21)SzSound_PlaySE(1,85);
  if(tick==start+35)SzSound_PlaySE(1,86);
 }
 const unsigned last=EXODIA_FIRST_PULSE+4*EXODIA_CUE_INTERVAL+EXODIA_PULSE_UPDATES;
 if(tick>=last) {
  unsigned fade=tick-last;
  t.blackout=fade<EXODIA_FADE_UPDATES?128-fade*128/EXODIA_FADE_UPDATES:0;
  if(fade>=EXODIA_FADE_UPDATES) {
   t.camera_unit=-1;t.focus_card=CARD_NONE;
   practice_camera_request(&t.camera,t.exodia.camera,0);
   SzDuel_SetWindowDisp(0);SzDuel_CloseMsgPopup();t.control=TUTORIAL_BOARD;
   if(t.live)t.result=t.exodia.side?DUEL_OPPONENT_WON:DUEL_PLAYER_WON;
   platform_event("PRACTICE_EXODIA_END",t.exodia.side);
  }
 }
}
/* Ta_IsDestinyDraw gates the live duel before applying the board conditions. */
static void prepare_destiny(unsigned side) {
 if(!t.live||(SzDuel_InqDestinyFlag(side)&0x80))return;
 SzDuel_SetDestinyFlag(side,0);
 int player=SzDuel_GetPlayer(side),lp=SzDuel_GetLP(side),row=-1;
 if(lp>=1000||(player!=1&&player!=19&&player<100)||(player>=100&&!leader_ability(side,3)))return;
 if(player>=100) {
  int best=-1,best_def=-1,enemy_high=0,lab[2]={0},insects=0,spells=0;
  unsigned best_side=side;
  const tutorial_unit_t *strongest=NULL,*leader=&t.units[side][0];
  for(unsigned s=0;s<2;++s)for(unsigned i=1;i<11;++i) {
   const tutorial_unit_t *u=&t.units[s][i];if(!u->active)continue;
   unsigned owner=s^((u->flags&2)!=0);
   const CardConstInfo *c=SzDuel_GetCardConstInfo(u->card);
   if(i>=6) {if(owner!=side&&(c->kind>>5)==1)++spells;continue;}
   int bonus=tutorial_unit_stat_bonus(&t,u);
   int ap=duel_field_stat(c->apWithFlags&8191,bonus),dp=duel_field_stat(c->dpWithFlags&8191,bonus);
   if(ap>best||(ap==best&&dp>best_def)) {best=ap;best_def=dp;best_side=owner;strongest=u;}
   if(owner!=side) {
    if((c->kind&31u)==7)++insects;
    if(ap>=3000&&ap<=3999&&duel_terrain_bonus(u->card,t.terrain[u->z*7+u->x])<=0)++enemy_high;
   }
   unsigned effect=duel_monster_effects[u->card][1][0]>>8;
   if(effect>=8&&effect<=10)++lab[owner];
  }
  unsigned walls=0;for(unsigned i=0;i<49;++i)walls+=t.terrain[i]==8;
  if(strongest&&best_side!=side&&insects>=3&&(SzDuel_GetCardConstInfo(strongest->card)->kind&31u)==7&&
     abs((int)strongest->x-leader->x)+abs((int)strongest->z-leader->z)<=2)row=1;
  else if(leader_kind(side)==9&&enemy_high>=3)row=2;
  else if(walls>30&&!lab[side]&&lab[side^1]>=3)row=3;
  else if(strongest&&best_side!=side) {
   int hand_best=-1;
   for(int i=0;i<SzDuel_GetHandCount(side);++i) {
    const CardConstInfo *c=SzDuel_GetCardConstInfo(SzDuel_InqHand(side,i)&4095);
    if(c&&((int)c->apWithFlags&8191)>hand_best)hand_best=c->apWithFlags&8191;
   }
   if(best>hand_best&&SzDuel_GetLP(side^1)/2>best-hand_best)row=4;
  } else if(strongest&&spells>=4)row=5;
  if(row<0&&lp>249)return;
 }
 if(row<0)row=6+func_0019A5C8()%2;
 int rank=SzData_GetRank(side,t.units[side][0].card);
 SzDuel_SetDestinyFlag(side,row|((rank>8?rank-8:0)<<4));
}
static bool end_turn(void) {
 if(!ordinary_board(NULL))return false;
 unsigned side=SzDuel_GetTurnOwner();if(side>1)return false;
 unsigned next=side^1;
 /* Destiny draws and a surrounded leader dispatch separate result/effect
  * paths in retail. Hold them until those paths are implemented. */
 if(!t.live&&SzDuel_GetLP(next)<1000&&!SzDuel_InqDestinyFlag(next))return false;
 bool summon_square=false;const tutorial_unit_t *leader=&t.units[side][0];
 for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx) {
  int x=leader->x+dx,z=leader->z+dz;if((!dx&&!dz)||!coord(x,z))continue;
  if(t.live&&t.terrain[z*7+x]==8)continue;
  tutorial_unit_t *u=at(x,z);if(!u)summon_square=true;
  for(unsigned i=0;i<11;++i)if(u&&u==&t.units[side][i])summon_square=true;
 }
 if(!summon_square) {
  if(!t.live)return false;
  t.result=side?DUEL_PLAYER_WON:DUEL_OPPONENT_WON;return true;
 }
 /* The turn-limit duel-end result still needs its campaign/result handler. */
 if(side!=(unsigned)SzDuel_GetTurnFirst()&&SzDuel_GetTurnCount()>=100) {
  if(!t.live)return false;
  int a=SzDuel_GetLP(0),b=SzDuel_GetLP(1);
  t.result=a>b?DUEL_PLAYER_WON:b>a?DUEL_OPPONENT_WON:DUEL_DRAW;return true;
 }
 /* SzDuel_Act state13: the turn-pass cue is SYSTEM0 effect29, not
  * the menu confirmation. The sound transaction discards rejected turns. */
 SzSound_PlaySE(0,29);
 if(t.live&&leader_ability(side,5))SzDuel_CalcLP(side,DUEL_CALC_ADD,50);
 if(t.live)leader_range_effects(side);
 for(unsigned s=0;s<2;++s)for(unsigned i=1;i<11;++i) {
  tutorial_unit_t *u=&t.units[s][i];if(!u->active)continue;
  if(s==side&&u->curse&&u->curse<255&&!u->curse_new)--u->curse;
  u->curse_new=0;
 }
 DUEL_STATE->turnOwner=next;
 prepare_destiny(next);
 if(next==(unsigned)SzDuel_GetTurnFirst())SzDuel_SetTurnCount(SzDuel_GetTurnCount()+1);
 for(unsigned s=0;s<2;++s)for(unsigned i=0;i<11;++i) {
  tutorial_unit_t *u=&t.units[s][i];if(!u->active)continue;
  u->flags&=~3u;
  if(s!=next||tutorial_unit_bind(u))u->flags|=1;
 }
 if(SzDuel_GetTurnCount()>1)SzDuel_CalcSummonPower(next,DUEL_CALC_ADD,SzDuel_GetSummonCharge(next));
 SzDuel_SetHandPhase(next,1);begin_turn_camera(next);
 if(t.lesson==1)t.turn_settle=12;
 exodia_check(next);
 /* End-of-turn experience is applied only after every admission check. */
 for(unsigned i=1;i<6;++i)if(t.units[side][i].active)
  SzData_CalcExp(side,t.units[side][i].card,0,(t.units[side][i].flags&16)?4:2);
 platform_event(t.live?"CAMPAIGN_DUEL_TURN":"PRACTICE_TURN",(SzDuel_GetTurnCount()<<8)|next);return true;
}
/* Battle(target, mover) sends ordinary monster/magic and magic/magic
 * collisions to BTL_002. The flags select which unit it fades and deletes. */
static bool begin_overrun(unsigned side, unsigned attacker, tutorial_unit_t *target) {
    if (attacker == 0 || attacker >= 11 || !target) return false;
    unsigned other = side ^ 1, slot = 0;
    while (slot < 11 && target != &t.units[other][slot]) ++slot;
    tutorial_unit_t *mover = &t.units[side][attacker];
    if (slot == 0 || slot >= 11 || !target->active || !mover->active || tutorial_unit_bind(mover) ||
        (target->flags & 2) || (mover->flags & 2)) return false;
    bool attacker_magic = attacker >= 6 && (t.live||mover->card == 683);
    bool defender_magic = slot >= 6 && (t.live||target->card == 683);
    if ((!attacker_magic && attacker >= 6) || (!defender_magic && slot >= 6)) return false;
    if (!attacker_magic && !defender_magic) return false;
    bool attacker_loses = attacker_magic && !defender_magic;
    if (SzDuel_GetGraveCount(attacker_loses ? side : other) >= 120) return false;
    if (!attacker_magic) {
        target->active = false;
        bool ordinary = ordinary_board(NULL);
        target->active = true;
        if (!ordinary) return false;
        SzData_CalcExp(side, mover->card, 0, 6);
    }
    t.overrun_side = side;
    t.overrun_attacker = attacker;
    t.overrun_target = slot;
    t.overrun_ticks = 0;
    t.overrun_attacker_loses = attacker_loses;
    t.overrun_friendly = false;
    t.overrun_moving = false;
    t.control = TUTORIAL_OVERRUN;
    changed();
    return true;
}

/* SelfHeap emits BTL_002 with dwPar=0 when a leader moves onto its own
 * card. The destination card leaves play and makes room for the leader. */
static bool begin_leader_overrun(unsigned side,tutorial_unit_t *target) {
    if(SzDuel_GetGraveCount(side)>=120)return false;
    for(unsigned slot=1;slot<11;++slot)if(target==&t.units[side][slot]) {
        t.overrun_side=side;t.overrun_attacker=0;t.overrun_target=slot;
        t.overrun_ticks=0;t.overrun_attacker_loses=false;t.overrun_friendly=true;
        t.overrun_moving=false;
        t.control=TUTORIAL_OVERRUN;return true;
    }
    return false;
}
static void overrun_tick(void) {
    unsigned side = t.overrun_side, other = side ^ !t.overrun_friendly;
    tutorial_unit_t *target = &t.units[other][t.overrun_target];
    tutorial_unit_t *mover = &t.units[side][t.overrun_attacker];
    if(t.overrun_moving) {
        if(move_unit_offset(mover,t.moving_next_x,t.moving_next_z)) {
            if(t.moving_next_x!=t.moving_x||t.moving_next_z!=t.moving_z) {
                t.moving_next_x=t.moving_x;t.moving_next_z=t.moving_z;
            } else {
                if(!SzDuel_MoveUnit(side,t.overrun_attacker,t.moving_x,t.moving_z))abort();
                mover->flags=(mover->flags&~(8u|16u|32u))|((mover->flags&4u)<<2)|1u;
                t.overrun_moving=false;t.control=TUTORIAL_BOARD;
                ++t.overruns;
            }
        }
        changed();mover->revision=t.revision;return;
    }
    assert(target->active && mover->active);
    if (t.overrun_ticks++ >= 16) {
        unsigned x = target->x, z = target->z;
        unsigned loser_side = t.overrun_attacker_loses ? side : other;
        unsigned loser_slot = t.overrun_attacker_loses ? t.overrun_attacker : t.overrun_target;
        unsigned card = t.units[loser_side][loser_slot].card;
        SzData_CalcExp(loser_side, card, 0, -4);
        assert(SzDuel_AddGrave(loser_side, card) >= 0);
        SzDuel_DelUnit(loser_side, loser_slot);
        if(!t.overrun_attacker_loses&&(t.terrain[z*7+x]!=8||can_enter_labyrinth(mover))) {
            if(!move_waypoint(mover->x,mover->z,x,z,&t.moving_next_x,&t.moving_next_z))abort();
            t.moving_x=x;t.moving_z=z;t.overrun_moving=true;
        } else {t.control=TUTORIAL_BOARD;++t.overruns;}
        platform_event(t.overrun_friendly?"PRACTICE_LEADER_OVERRUN":"PRACTICE_MAGIC_OVERRUN",(loser_side<<16)|card);
    }
    changed();
}
static unsigned battle_saved_focus,battle_saved_side;
static practice_camera_pose_t battle_saved_camera;
static void battle_event(abbreviated_event_t e,void *unused) {
 (void)unused;
 switch(e.kind) {
 case ABBR_WINDOW:SzDuel_SetWindowDraw(e.a);break;
 case ABBR_CLOSE:SzDuel_CloseMsgPopup();break;
 case ABBR_SOUND:SzSound_PlaySE(e.a,e.b);break;
 case ABBR_FADE_BOARD:t.blackout=e.a;break;
 case ABBR_BLUR:assert(e.a>=0&&e.a<=7);t.blur_level=(unsigned)e.a;break;
 case ABBR_LP:
  assert(!t.battle_lp_applied);SzDuel_CalcLP(e.a,e.b,e.c);t.battle_lp_applied=true;break;
 case ABBR_LEADER_EXP:
  SzData_CalcExp(e.a>>8,t.units[e.a>>8][e.a&255].card,0,SzDuel_GetLP(e.b)>0?20:24);
  SzData_CalcExp(e.b,t.units[e.b][0].card,0,-8);break;
 case ABBR_CURSE:Ta_SetUnitCurseRest(e.a,e.b,e.c);break;
 case ABBR_POPUP:SzDuel_OpenMsgPopup(e.a,e.b,e.c,e.d);break;
 case ABBR_CAMERA: {
  tutorial_unit_t *u=unit(e.b>>8,e.b&255);assert(u&&u->active);
  bool model=SzEffect_IsModelStandby2(e.b)&&u->visible&&((e.b&255)==0||(u->flags&4));
  camera_focus_unit(e.b>>8,e.b&255,model?e.c:e.d,model?0x47ff:(SzDuel_GetTurnOwner()?0xbfff:0x3fff),model?0x2000:0x1000,e.a,model);break;
 }
 case ABBR_RESTORE:t.camera_unit=-1;t.focus_card=battle_saved_focus;t.focus_side=battle_saved_side;practice_camera_request(&t.camera,battle_saved_camera,e.a);break;
 case ABBR_SPAWN:if(e.a==500)t.battle_aux_unit=e.c;break;
 /* Model hiding and child ownership are represented by the presentation
  * state, not by borrowed PS2 effect slots. Assets load at the scene fence. */
 case ABBR_LOAD:case ABBR_BUSY:case ABBR_SLEEP:case ABBR_FADE_MONSTER:break;
 }
}
static bool begin_battle(unsigned side,unsigned attacker,tutorial_unit_t *defender) {
 if(defender&&(defender->card>=683||attacker>=6))return begin_overrun(side,attacker,defender);
 if(!ordinary_board(NULL)||attacker==0||!defender)return false;
 unsigned other=side^1,defslot=11;
 for(unsigned i=0;i<6;++i)if(defender==&t.units[other][i])defslot=i;
 if(defslot==11)return false;
 tutorial_unit_t *a=&t.units[side][attacker];
 if(tutorial_unit_bind(a))return false;
 duel_battle_result_t r=duel_battle_compare_modified(a->card,defender->card,(defender->flags&8)!=0,defslot==0,
     tutorial_unit_bind(a),tutorial_unit_bind(defender),t.terrain[defender->z*7+defender->x],
     a->equip_bonus+a->stat_modifier+tutorial_leader_stat_bonus(side,a->card,defender->x,defender->z),
     defender->equip_bonus+defender->stat_modifier+tutorial_leader_stat_bonus(other,defender->card,defender->x,defender->z));
 if(t.live&&defslot==0&&leader_ability(other,6))r.damage>>=1;
 if(!t.live&&!t.ignore_judge&&r.damage>=(unsigned)SzDuel_GetLP(r.damage_side?other:side))return false;
 if((r.destroy_attack&&SzDuel_GetGraveCount(side)>=120)||(r.destroy_defend&&SzDuel_GetGraveCount(other)>=120))return false;
 unsigned effect[2]={0,0};
 if(r.destroy_attack&&a->card==346)effect[other]+=500;
 if(r.destroy_defend&&defender->card==346)effect[side]+=500;
 if(!t.live&&!t.ignore_judge)for(unsigned owner=0;owner<2;++owner) {
  unsigned damage=r.damage&&owner==(r.damage_side?other:side)?r.damage:0;
  if(effect[owner]&&damage+effect[owner]>=(unsigned)SzDuel_GetLP(owner))return false;
 }
 t.battle_effect_damage[0]=effect[0];t.battle_effect_damage[1]=effect[1];
 const tutorial_unit_t *effect_source=effect[other]?a:defender;
 t.battle_effect_x=effect_source->x;t.battle_effect_z=effect_source->z;
 t.battle=r;t.battle_side=side;t.battle_attacker=attacker;t.battle_defender=defslot;
 t.battle_cards[0]=a->card;t.battle_cards[1]=defender->card;t.battle_ticks=0;
 a->flags=(a->flags&~(8u|32u))|20u;defender->flags|=20u;
 t.control=TUTORIAL_BATTLE;battle_saved_focus=t.focus_card;battle_saved_side=t.focus_side;battle_saved_camera=t.camera.current;
 t.battle_lp_applied=t.battle_resolved=t.battle_effect_applied=t.battle_capture_pending=false;t.battle_post_ticks=0;
 abbreviated_sequence_config_t config={.from=(side<<8)|attacker,.to=(other<<8)|defslot,
  .mode=abbreviated_mode(r.attack,r.defend,r.defense,r.leader,r.damage),.damage=r.damage,.leader=r.leader,
  .destroy_mask=(r.destroy_attack?2u:0u)|(r.destroy_defend?1u:0u),
  .bind_mask=(r.bind_attack?1u:0u)|(r.bind_defend?2u:0u)};
 abbreviated_player_begin(&battle_presentation,config,battle_event,NULL);
 changed();a->revision=defender->revision=t.revision;
 platform_event("PRACTICE_BATTLE_BEGIN",(a->card<<16)|defender->card);return true;
}
static void finish_battle(void) {
 unsigned side=t.battle_side,other=side^1,ai=t.battle_attacker,di=t.battle_defender;
 tutorial_unit_t *a=&t.units[side][ai],*d=&t.units[other][di];
 duel_battle_result_t *r=&t.battle;
 assert(a->active&&d->active);
 unsigned x=d->x,z=d->z;
 t.battle_post_x=x;t.battle_post_z=z;
 assert(!r->damage||t.battle_lp_applied);
 if(!r->leader) {
  unsigned al=SzDuel_GetCardConstInfo(a->card)->lvAttr>>4,dl=SzDuel_GetCardConstInfo(d->card)->lvAttr>>4;
  if(r->destroy_defend)SzData_CalcExp(side,a->card,0,r->destroy_attack||r->defense||!r->damage?(dl+2)*2:dl*4);
  if(r->destroy_attack)SzData_CalcExp(other,d->card,0,r->destroy_defend||!r->damage?(al+2)*2:al*4);
 }
 if(r->destroy_attack) {assert(SzDuel_AddGrave(side,a->card)>=0);SzData_CalcExp(side,a->card,0,-4);SzDuel_DelUnit(side,ai);}
 if(r->destroy_defend) {assert(SzDuel_AddGrave(other,d->card)>=0);SzData_CalcExp(other,d->card,0,-4);SzDuel_DelUnit(other,di);}
 if(a->active) {
  t.battle_capture_pending=r->destroy_defend&&(t.terrain[z*7+x]!=8||can_enter_labyrinth(a));
  if(t.battle_capture_pending&&!move_waypoint(a->x,a->z,x,z,&t.moving_next_x,&t.moving_next_z))abort();
  a->flags|=1;
  if(r->bind_attack) {a->curse=1;a->curse_new=1;}
 }
 if(d->active&&r->bind_defend) {d->curse=1;d->curse_new=1;}
 /* Combat that rebounds leaves the cursor with the attacker, not stranded
  * on the opposing occupied square. */
 DuelPlayer *p=DUEL_PLAYER(side);
 p->cursorX=a->active?a->x:t.origin_x;
 p->cursorZ=a->active?a->z:t.origin_z;
 ++t.battles;changed();
 if(a->active)a->revision=t.revision;
 if(d->active)d->revision=t.revision;
 platform_event("PRACTICE_BATTLE_END",(t.battles<<16)|r->damage);
}
static void battle_tick(void) {
 ++t.battle_ticks;
 if(!battle_presentation.sequence.done) {
  if(battle_presentation.auxiliary_ticks)effect_sound(500,30-battle_presentation.auxiliary_ticks);
  const abbreviated_sequence_t *sequence=&battle_presentation.sequence;
  unsigned focus=sequence->camera_stage?sequence->config.to:sequence->config.from;
  const tutorial_unit_t *subject=unit(focus>>8,focus&255);
  bool ready=SzEffect_IsModelStandby2(focus)&&
      (!(focus&255)||(subject->open_rate==255&&subject->visible));
  if(abbreviated_player_step(&battle_presentation,ready,true,SzDuel_GetWindowDisp()!=0,battle_event,NULL)) {changed();return;}
  finish_battle();t.battle_resolved=true;t.blackout=128;
  return; /* Submit the survivor at its original tile before starting movement. */
 }
 if(t.battle_capture_pending) {
  tutorial_unit_t *a=&t.units[t.battle_side][t.battle_attacker];
  if(move_unit_offset(a,t.moving_next_x,t.moving_next_z)) {
   if(t.moving_next_x!=t.battle_post_x||t.moving_next_z!=t.battle_post_z) {
    t.moving_next_x=t.battle_post_x;t.moving_next_z=t.battle_post_z;
   } else {
    if(!SzDuel_MoveUnit(t.battle_side,t.battle_attacker,t.battle_post_x,t.battle_post_z))abort();
    DuelPlayer *p=DUEL_PLAYER(t.battle_side);
    p->cursorX=a->x;p->cursorZ=a->z;t.battle_capture_pending=false;
   }
  }
  changed();a->revision=t.revision;return;
 }
 if(t.battle_effect_damage[0]||t.battle_effect_damage[1]) {
  /* Effect009 frames the destruction square before C509 travels to
   * the receiving leader. Resolve LP when the child retires. */
  unsigned tick=++t.battle_post_ticks;
  unsigned side=t.battle_effect_damage[0]?0:1;
  if(tick==1) {
   SzDuel_SetWindowDraw(0);
   t.camera_unit=-1;
   practice_camera_pose_t shot={
    .target={((int)t.battle_effect_x-3)*50.0f,0,((int)t.battle_effect_z-3)*50.0f,1},
    .polar={250,(SzDuel_GetTurnOwner()?0xbfff:0x3fff)*PRACTICE_ANGLE,0x1000*PRACTICE_ANGLE,0}};
   practice_camera_request(&t.camera,shot,0);
  }
  if(tick<C509_START_TICK)t.blackout=t.blackout>63?t.blackout-15:48;
  if(tick==C509_START_TICK) {
   SzDuel_OpenMsgPopup(0,-120,80,0x10b);
   camera_focus_unit(side,0,100,0x47ff,0x2000,22,true);
  }
  if(tick>=C509_START_TICK&&tick<C509_DAMAGE_TICK)effect_sound(509,tick-C509_START_TICK);
  if(tick==C509_DAMAGE_TICK) {
   for(unsigned side=0;side<2;++side)if(t.battle_effect_damage[side]) {
    SzDuel_CalcLP(side,DUEL_CALC_SUB,t.battle_effect_damage[side]);
   }
   t.battle_effect_applied=true;
   t.focus_card=battle_saved_focus;t.focus_side=battle_saved_side;t.camera_unit=-1;
   practice_camera_request(&t.camera,battle_saved_camera,16);
   SzDuel_CloseMsgPopup();
  }
  if(tick>C509_DAMAGE_TICK)t.blackout=t.blackout<113?t.blackout+15:128;
  if(tick<C509_DAMAGE_TICK+C509_RETURN_TICKS) {changed();return;}
  SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
 }
 t.control=TUTORIAL_BOARD;t.battle_ticks=0;changed();
}

/* Ta_Do_Magic opcode 0x17, card683's pinned {0x17c0,0xff}.
 * List membership is both sides, slots1..10, monster subtype0 (dragon).
 * This admission rejects unported reactive/leader effects before mutation. */
static practice_camera_pose_t spell_saved_camera;
static unsigned spell_saved_focus,spell_saved_side;
static bool campaign_spell_supported(unsigned card) {
 return card==683||(card>=689&&card<=698)||(card>=703&&card<=707)||(card>=709&&card<=712)||card==746;
}
static bool campaign_ai_cast(unsigned card) {
 if(card==705)return SzDuel_GetLP(1)<=3000;
 if(card==711||card==712)return true;
 if(card==689||card==690)return true;
 return false;
}
/* TaLogic006_IsHandPlay and TaLogic_GetMaxAPGraveCard: Necromancer
 * checks both graveyards, preferring its own on equal attack. */
static bool campaign_reborn_target(unsigned side,unsigned minimum,unsigned *owner,unsigned *entry) {
 bool room=false,found=false;
 for(unsigned slot=1;slot<6;++slot)room|=!t.units[side][slot].active;
 if(!room||SzDuel_GetGraveCount(side)>=120)return false;
 for(unsigned pass=0;pass<2;++pass) {
  unsigned grave=side^pass;
  for(unsigned i=0;i<120;++i) {
   unsigned card=SzDuel_InqGrave(grave,i);
   if(card>=683||!tutorial_card_available(card))continue;
   unsigned attack=SzDuel_GetCardConstInfo(card)->apWithFlags&8191;
   if(attack<minimum||(found&&attack==minimum))continue;
   found=true;minimum=attack;*owner=grave;*entry=i;
  }
 }
 return found;
}
static unsigned campaign_shift_target(unsigned side) {
 unsigned selected=0,best=0;
 for(unsigned slot=1;slot<6;++slot) {
  const tutorial_unit_t *u=&t.units[side][slot];
  if(!u->active||(u->flags&2))continue;
  const CardConstInfo *card=SzDuel_GetCardConstInfo(u->card);
  int bonus=duel_terrain_bonus(u->card,t.terrain[u->z*7+u->x])+tutorial_unit_stat_bonus(&t,u);
  unsigned score=(duel_field_stat(card->apWithFlags&8191,bonus)<<16)|
      duel_field_stat(card->dpWithFlags&8191,bonus);
  if(!selected||score>best) {selected=slot;best=score;}
 }
 return selected;
}
static void apply_campaign_spell(unsigned side,tutorial_unit_t *spell) {
 unsigned card=spell->card;
 unsigned x=spell->x,z=spell->z;
 static const unsigned healing[]={200,500,1000,2000,4000};
 static const unsigned damage[]={50,100,200,500};
 if(card>=703&&card<=707) {
  SzDuel_CalcLP(side,DUEL_CALC_ADD,healing[card-703]);
 } else if(card>=709&&card<=712) {
  SzDuel_CalcLP(side^1,DUEL_CALC_SUB,damage[card-709]);
 } else if(card==805||card==808||card==809||card==817||card==828) {
  unsigned enemy=side^1,slot=t.spell_targets;
  tutorial_unit_t *target=&t.units[enemy][slot];
  if(card==808||card==809) {
   assert(SzDuel_AddGrave(enemy,target->card)>=0);
   SzData_CalcExp(enemy,target->card,0,-4);
   SzDuel_DelUnit(enemy,slot);
  } else {
   if(card==817)target->flags|=8|32;
   if(card!=817)Ta_SetUnitCurseRest(enemy,slot,card==805?3:1);
   target->flags|=1;changed();target->revision=t.revision;
  }
 } else if(card==685) {
  unsigned owner=t.spell_targets>>8,entry=t.spell_targets&255;
  unsigned revived=SzDuel_InqGrave(owner,entry);
  assert(revived<683&&tutorial_card_available(revived));
  assert(SzDuel_DelGrave(owner,entry));
  SzDuel_PackGrave(owner);
  assert(SzDuel_AddGrave(side,card)>=0);
  SzDuel_DelUnit(side,t.spell_slot);
  SzDuel_AddUnit(side,x,z,revived,0);
  assert(!t.blocked);
  tutorial_unit_t *summoned=at(x,z);
  assert(summoned);
  summoned->flags|=4u|16u|1u;
  changed();summoned->revision=t.revision;
  ++t.spells;t.control=TUTORIAL_BOARD;SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
  platform_event("CAMPAIGN_DUEL_REVIVED",revived);
  return;
 } else if(card==698) {
  /* Ta_Do_Magic chooses an existing wall. Ta_Eff_003B moves that
   * wall onto the spell square and replaces its old tile with meadow. */
  unsigned walls[49],count=0;
  for(unsigned col=0;col<7;++col)for(unsigned row=0;row<7;++row)
   if(t.terrain[row*7+col]==8)walls[count++]=row*7+col;
  if(count) {
   unsigned old=walls[(unsigned)func_0019A5C8()%count];
   SzDuel_SetField(old%7,old/7,7);
   SzDuel_SetField(x,z,8);
  }
 } else if(card!=746) {
  unsigned field=card==697?8:card-689;
  /* Terrain spells encode a Manhattan radius (two), while Labyrinth
   * Wall affects only its own square. Other terrain preserves walls. */
  unsigned radius=card==697?0:2;
  for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x) {
   if((unsigned)(abs((int)x-spell->x)+abs((int)z-spell->z))<=radius&&
      (field==8||t.terrain[z*7+x]!=8))SzDuel_SetField(x,z,field);
  }
 }
 assert(SzDuel_AddGrave(side,card)>=0);
 SzDuel_DelUnit(side,t.spell_slot);
 if(card==746) {
  unsigned slot=campaign_shift_target(side);
  if(slot)assert(SzDuel_MoveUnit(side,slot,x,z));
 }
 ++t.spells;t.control=TUTORIAL_BOARD;SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
 platform_event("CAMPAIGN_DUEL_SPELL",card);
}
static void reveal_spell(unsigned side,unsigned slot,unsigned targets) {
 tutorial_unit_t *spell=&t.units[side][slot];
 t.spell_side=side;t.spell_slot=slot;t.spell_targets=targets;t.spell_ticks=0;t.spell_phase=4;
 t.control=TUTORIAL_SPELL;spell->flags|=4u|16u;
 spell_saved_camera=t.camera.current;spell_saved_focus=t.focus_card;spell_saved_side=t.focus_side;
 SzDuel_SetWindowDraw(0);spell_activation_begin(&t.activation);
}
static bool begin_campaign_reborn(unsigned side,unsigned slot,unsigned minimum) {
 unsigned owner,entry;
 const tutorial_unit_t *spell=&t.units[side][slot];
 if(!campaign_reborn_target(side,minimum,&owner,&entry)||t.terrain[spell->z*7+spell->x]>=8)return false;
 reveal_spell(side,slot,(owner<<8)|entry);
 return true;
}
static bool campaign_trap_check(unsigned side,unsigned slot,unsigned x,unsigned z,bool attack) {
 if(!t.live||slot==0||slot>=6||SzDuel_GetGraveCount(side^1)>=120)return false;
 unsigned enemy=side^1;
 tutorial_unit_t *mover=&t.units[side][slot];
 if(leader_support(side,mover->card,11,x,z))return false;
 for(unsigned i=6;i<11;++i) {
  const tutorial_unit_t *trap=&t.units[enemy][i];
  if(!trap->active)continue;
  int distance=abs((int)x-trap->x)+abs((int)z-trap->z);
  unsigned card=trap->card;
  unsigned atk=duel_field_stat(SzDuel_GetCardConstInfo(mover->card)->apWithFlags&8191,
      duel_terrain_bonus(mover->card,t.terrain[z*7+x])+mover->equip_bonus+mover->stat_modifier);
  if((distance<=1&&(card==805||(card==808&&atk<=1500)||(card==809&&atk<=2000)))||
     (attack&&distance<=1&&(card==817||card==828))) {
   if((card==808||card==809)&&SzDuel_GetGraveCount(side)>=120)continue;
   reveal_spell(enemy,i,slot);return true;
  }
 }
 return false;
}
static bool begin_spell(unsigned side,unsigned slot) {
 tutorial_unit_t *spell=&t.units[side][slot];
 if(slot<6||(!t.live&&spell->card!=683)||(t.live&&!campaign_spell_supported(spell->card))||
    SzDuel_GetGraveCount(side)>=120)return false;
 tutorial_unit_t saved=*spell;spell->active=false;
 bool ordinary=ordinary_board(NULL);*spell=saved;if(!ordinary)return false;
 unsigned targets=0;
 for(unsigned s=0;s<2;++s)for(unsigned i=1;i<6;++i) {
  const tutorial_unit_t *u=&t.units[s][i];
  if(u->active&&SzDuel_GetCardConstInfo(u->card)->kind==0)targets|=1u<<(s*11+i);
 }
 reveal_spell(side,slot,targets);
 return true;
}
static void spell_bind_begin(void) {
 unsigned targets=t.spell_targets;
 tutorial_unit_t *spell=&t.units[t.spell_side][t.spell_slot];
 assert(spell->active&&spell->card==683);
 assert(SzDuel_AddGrave(t.spell_side,spell->card)>=0);SzDuel_DelUnit(t.spell_side,t.spell_slot);
 SzDuel_CloseMsgPopup();t.spell_phase=0;t.spell_ticks=0;
 if(!targets) {t.control=TUTORIAL_BOARD;++t.spells;SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);return;}
 /* Ta_Eff_000 frames its targets only after C601 retires. */
 if(!(targets&(targets-1))) {
  unsigned packed=0;while(!(targets&(1u<<packed)))++packed;
  unsigned owner=packed/11,id=packed%11;const tutorial_unit_t *u=&t.units[owner][id];
  bool model=(u->flags&16)&&u->visible;
  camera_focus_unit(owner,id,model?100:180,model?0x47ff:(SzDuel_GetTurnOwner()?0xbfff:0x3fff),model?0x2000:0x1000,32,model);
 } else TaView_ReqStdCompleteView(32);
}
static void spell_tick(void) {
 if(t.spell_phase==4) {
  if(t.units[t.spell_side][t.spell_slot].open_rate==255)t.spell_phase=5;
  changed();return;
 }
 if(t.spell_phase==5) {
  activation_tick();
  if(t.activation.done) {
   tutorial_unit_t *spell=&t.units[t.spell_side][t.spell_slot];
   if(t.live&&spell->card!=683)apply_campaign_spell(t.spell_side,spell);
   else spell_bind_begin();
  }
  changed();return;
 }
 /* Parent Ta_Eff_000: fade128 to48 by15, wait timer++ >=48,
  * then latch module readiness for one update before running each C500. C500 returns ready at12, complete at30. */
 if(t.spell_phase==0) {
  if(t.blackout>48)t.blackout=t.blackout>63?t.blackout-15:48;
  else if(t.spell_ticks++>=49) {
   SzDuel_OpenMsgPopup(0,-120,80,0x108);
   t.spell_phase=1;t.spell_ticks=0;
  }
 } else if(t.spell_phase==1) {
  ++t.spell_ticks;
  effect_sound(500,t.spell_ticks);
  if(t.spell_ticks>=30) {
   for(unsigned s=0;s<2;++s)for(unsigned i=1;i<6;++i)if(t.spell_targets&(1u<<(s*11+i))) {
    Ta_SetUnitCurseRest(s,i,255);SzDuel_SetUnitStatus(s,i,0,1);
   }
   SzDuel_CloseMsgPopup();t.spell_phase=2;t.spell_ticks=0;
  }
 } else if(t.spell_phase==2) {
  t.blackout=t.blackout+15>128?128:t.blackout+15;
  if(t.blackout==128) {
   /* The source's phase-zero timer already exceeds16 here. Its return
    * camera runs32 updates, then timer++ >32 retires the parent effect. */
   t.camera_unit=-1;t.focus_card=spell_saved_focus;t.focus_side=spell_saved_side;
   practice_camera_request(&t.camera,spell_saved_camera,32);
   t.spell_phase=3;t.spell_ticks=0;
  }
 } else if(t.spell_ticks++>32) {
  if(SzDuel_GetWindowDisp())SzDuel_SetWindowDraw(1);
  SzDuel_CloseMsgPopup();t.control=TUTORIAL_BOARD;++t.spells;t.spell_targets=0;
 }
 changed();
}
