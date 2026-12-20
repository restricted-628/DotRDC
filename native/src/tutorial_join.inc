/* Source states 0x43..0x50 resolve a tagged stack left to right. The
 * summon price is the highest level among the cards committed from hand. */
extern const u32 dotr_teaching_fusions[];
extern const unsigned dotr_teaching_fusion_count;
static unsigned teaching_fusion(unsigned a,unsigned b) {
 if(a<b) {unsigned swap=a;a=b;b=swap;}
 unsigned key=a|(b<<10),lo=0,hi=dotr_teaching_fusion_count;
 while(lo<hi) {
  unsigned mid=lo+(hi-lo)/2,entry=dotr_teaching_fusions[mid];
  unsigned candidate=entry&0xfffff;
  if(candidate==key)return (entry>>20)&1023;
  if(candidate<key)lo=mid+1;else hi=mid;
 }
 return CARD_NONE;
}
static unsigned hand_combo_cost(unsigned side,unsigned *mask) {
 unsigned cost=0;
 for(int i=0;i<SzDuel_GetHandCount(side);++i) {
  int raw=SzDuel_InqHand(side,i);
  if(raw<4096)continue;
  *mask|=1u<<i;
  unsigned level=tutorial_summon_cost(side,raw&4095);
  if(level>cost)cost=level;
 }
 return *mask?cost:tutorial_summon_cost(side,SzDuel_InqHand(side,t.hand_slot)&4095);
}
static bool teaching_equip(unsigned monster,unsigned equip) {
 if(monster>=683||(t.live?(equip<752||equip>800):(equip!=752&&equip!=766)))return false;
 unsigned bit=equip-752;
 return duel_equip_matches[monster][bit/8]&(1u<<(bit%8));
}
/* Ta_GetHandEnchant3 resolves Cocoon and Metalmorph into a new card.
 * Call after checking the retail equip-match bits. */
static unsigned campaign_equip_evolution(unsigned monster,unsigned equip) {
 if(!t.live)return CARD_NONE;
 if(equip==797)return 273;
 if(equip==798)return 427;
 if(equip==799)return monster==342?488:501;
 return CARD_NONE;
}
static bool plan_join(tutorial_combo_t *combo) {
 unsigned result=combo->cards[0];
 combo->pair_bonus[0]=combo->bonus;
 for(unsigned i=1;i<combo->count;++i) {
  unsigned next=combo->cards[i];
  unsigned fused=result<683&&next<683?teaching_fusion(result,next):CARD_NONE;
  bool equip=teaching_equip(result,next),reverse_equip=teaching_equip(next,result);
  if(fused==CARD_NONE&&equip)fused=campaign_equip_evolution(result,next);
  if(fused==CARD_NONE&&reverse_equip)fused=campaign_equip_evolution(next,result);
  if(fused!=CARD_NONE) {
   if(!tutorial_card_available(fused))return false;
   combo->fusion_mask|=1u<<(i-1);
   combo->grave[combo->grave_count++]=result;
   combo->grave[combo->grave_count++]=next;
   combo->bonus=0;
   result=fused;
  } else if(equip) {
   combo->equip_mask|=1u<<(i-1);
   combo->grave[combo->grave_count++]=next;
   const duel_equip_rule_t *rule=&duel_equip_rules[next-752];
   if(rule->kind==0)combo->bonus+=rule->score;
   else if(rule->kind==2)combo->bonus=0;
  } else if(reverse_equip) {
   combo->equip_mask|=1u<<(i-1);
   combo->grave[combo->grave_count++]=result;
   const duel_equip_rule_t *rule=&duel_equip_rules[result-752];
   combo->bonus=rule->kind==0?rule->score:0;
   result=next;
  } else {
   /* Incompatible pair: last tag survives and the earlier card goes
    * to the graveyard. The next tag then combines with that survivor. */
   combo->grave[combo->grave_count++]=result;
   combo->bonus=0;
   result=next;
  }
  combo->results[i-1]=result;
  combo->pair_bonus[i]=combo->bonus;
 }
 if(!tutorial_card_available(result)||SzDuel_GetGraveCount(combo->side)+combo->grave_count>120)return false;
 unsigned first=result<683?1:6;
 for(unsigned slot=first;slot<first+5;++slot)
  if(!t.units[combo->side][slot].active||slot==(unsigned)combo->field_slot||slot==(unsigned)combo->moving_slot)return true;
 return false;
}
static tutorial_combo_t hand_combo_selection(unsigned side,unsigned mask) {
 const DuelPlayer *p=DUEL_PLAYER(side);
 tutorial_combo_t plan={.side=side,.x=p->cursorX,.z=p->cursorZ,.field_slot=-1,.moving_slot=-1};
 const tutorial_unit_t *target=at(plan.x,plan.z);
 if(target) {
  for(unsigned slot=1;slot<11;++slot)if(target==&t.units[side][slot])plan.field_slot=slot;
  if(plan.field_slot>=0) {plan.cards[plan.count++]=target->card;plan.bonus=target->equip_bonus;}
 }
 plan.hand_mask=mask?mask:1u<<t.hand_slot;
 if(mask)for(unsigned tag=1;tag<=5;++tag)for(unsigned slot=0;slot<5;++slot) {
  int raw=SzDuel_InqHand(side,slot);
  if(raw>=0&&(unsigned)raw>>12==tag)plan.cards[plan.count++]=raw&4095;
 } else plan.cards[plan.count++]=SzDuel_InqHand(side,t.hand_slot)&4095;
 return plan;
}
static bool begin_hand_combo(unsigned side,unsigned cost) {
 tutorial_combo_t plan=t.combo;
 if(plan.side!=side||!plan.preview)return false;
 if(plan.count<2||!plan_join(&plan))return false;
 SzDuel_CalcSummonPower(side,DUEL_CALC_SUB,cost);
 plan.preview=false;
 plan.effect_seed=(u32)func_0019A5C8();
 SzSound_PlaySE(0,4);
 t.combo=plan;t.control=TUTORIAL_COMBINE;
 return true;
}
static bool begin_field_combo(unsigned side,unsigned moving,tutorial_unit_t *target) {
 if(!moving)return false;
 for(unsigned slot=1;slot<11;++slot)if(target==&t.units[side][slot]) {
  const tutorial_unit_t *source=&t.units[side][moving];
  tutorial_combo_t plan={.cards={target->card,source->card},.count=2,.side=side,
      .x=target->x,.z=target->z,.field_slot=slot,.moving_slot=moving,.bonus=target->equip_bonus};
  if(!plan_join(&plan))return false;
  plan.effect_seed=(u32)func_0019A5C8();
  t.combo=plan;t.control=TUTORIAL_COMBINE;return true;
 }
 return false;
}
static void fusion_sound(unsigned tick,bool field,bool success) {
 if(field) {
  if(tick==1)SzSound_PlaySE(1,56);
  else if(tick==21)SzSound_PlaySE(1,57);
  else if(tick==31)SzSound_PlaySE(1,76);
  else if(tick==(success?41:37))SzSound_PlaySE(1,success?58:74);
  else if(success&&tick==101)SzSound_PlaySE(1,59);
  else if(tick==(success?121:49))SzSound_PlaySE(1,60);
 } else {
  if(tick==2)SzSound_PlaySE(1,76);
  else if(tick==(success?19:16))SzSound_PlaySE(1,success?58:74);
  else if(success&&tick==81)SzSound_PlaySE(1,59);
 }
}
static void equip_sound(unsigned tick,bool field,unsigned effect) {
 const unsigned impact=effect==EQUIP_POWER?59:effect==EQUIP_FORCE?77:
                       effect==EQUIP_SPECIAL?75:effect==EQUIP_REVEAL?78:79;
 if(field) {
  const unsigned end=effect==EQUIP_SPECIAL?66:effect==EQUIP_CLEAR?72:64;
  if(tick==1)SzSound_PlaySE(1,56);
  else if(tick==21)SzSound_PlaySE(1,57);
  else if(tick==31)SzSound_PlaySE(1,76);
  else if(tick==37)SzSound_PlaySE(1,impact);
  else if(tick==38&&(effect==EQUIP_REVEAL||effect==EQUIP_CLEAR))SzSound_PlaySE(1,59);
  else if(tick==end)SzSound_PlaySE(1,60);
 } else {
  if(tick==2)SzSound_PlaySE(1,76);
  else if(tick==16)SzSound_PlaySE(1,impact);
  else if(tick==17&&(effect==EQUIP_FORCE||effect==EQUIP_REVEAL||effect==EQUIP_CLEAR))SzSound_PlaySE(1,59);
 }
}
static void hand_combo_tick(void) {
 tutorial_combo_t *c=&t.combo;
 ++c->tick;
 if(c->pair<c->count-1) {
  bool field=c->moving_slot>=0;
  bool fusion=(c->fusion_mask&(1u<<c->pair))!=0;
  bool equip=(c->equip_mask&(1u<<c->pair))!=0;
  unsigned duration;
  if(equip) {
   unsigned first=c->pair?c->results[c->pair-1]:c->cards[0],second=c->cards[c->pair+1];
   const duel_equip_rule_t *rule=&duel_equip_rules[(first<683?second:first)-752];
   unsigned effect=fusion_equipment_effect(rule->kind,rule->score);
   duration=field?FUSION_EQUIP_FIELD_END:FUSION_EQUIP_END;
   if(c->tick==1&&effect==EQUIP_POWER)SzDuel_OpenMsgPopup(0,0,-160,0x106);
   equip_sound(c->tick,field,effect);
   if(c->tick>=duration)SzDuel_CloseMsgPopup();
  } else {
   duration=fusion?(field?FUSION_FIELD_END:FUSION_HAND_END):
                   (field?FUSION_REJECTED_FIELD_END:FUSION_REJECTED_END);
   fusion_sound(c->tick,field,fusion);
  }
  if(c->tick<duration) {changed();return;}
  if(++c->pair<c->count-1||c->hand_mask) {
   c->tick=0;changed();return;
  }
 }
 if(c->hand_mask&&c->tick<FUSION_HAND_CENTER_TICKS+FUSION_HAND_DEPLOY_TICKS) {changed();return;}
 if(c->field_slot>=0)SzDuel_DelUnit(c->side,c->field_slot);
 if(c->moving_slot>=0)SzDuel_DelUnit(c->side,c->moving_slot);
 for(unsigned i=0;i<c->grave_count;++i)assert(SzDuel_AddGrave(c->side,c->grave[i])>=0);
 if(c->hand_mask) {
  for(unsigned i=0;i<5;++i)if(c->hand_mask&(1u<<i))assert(SzDuel_DelHand(c->side,i));
  SzDuel_ClearHandTag(c->side);SzDuel_PackHand(c->side);SzDuel_SetHandPhase(c->side,0);
 }
 unsigned result=c->results[c->count-2];
 SzDuel_AddUnit(c->side,c->x,c->z,result,0);assert(!t.blocked);
 tutorial_unit_t *u=at(c->x,c->z);assert(u&&u->card==result);
 /* Act 0x4F copies the hand result's status into the new unit. A fresh
  * fusion result uses the face-down status initialized by lSzDuel_InitHandInfo2. */
 if(tutorial_combo_result_face_up(&t))u->flags|=1|4|16;
 u->equip_bonus=c->bonus;
 leader_unit_effects(c->side^1,c->side,u-t.units[c->side],true);
 t.control=TUTORIAL_BOARD;
 if(c->hand_mask)SzSound_PlaySE(0,8);
 else if(c->fusion_mask||c->equip_mask)SzSound_PlaySE(0,2);
 changed();
}
