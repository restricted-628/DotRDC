/* Lesson 4's Chk_TrapA, Ta_FinishMove and Ta_Do_Magic paths. */
static void reaction_focus(unsigned side,unsigned slot,unsigned frames,bool model) {
 camera_focus_unit(side,slot,model?100:180,model?0x47ff:SzDuel_GetTurnOwner()?0xbfff:0x3fff,
                   model?0x2000:0x1000,frames,model);
}

static void begin_reaction(tutorial_reaction_kind_t kind,unsigned side,
                           unsigned caster,unsigned subject,unsigned targets) {
 t.reaction=(tutorial_reaction_t){.camera=t.camera.current,.focus=t.focus_card,.focus_side=t.focus_side,
     .caster_side=side,.caster=caster,.subject=subject,.targets=targets,.kind=kind,
     .anchor_x=t.units[side][caster].x,.anchor_z=t.units[side][caster].z};
 SzDuel_SetUnitStatus(side,caster,4,1);
 if(kind==TUTORIAL_CIRCLE)SzDuel_SetUnitStatus(side^1,subject,4,1);
 SzDuel_SetWindowDraw(0);
 reaction_focus(side,caster,0,false);
 t.control=TUTORIAL_REACTION;
 changed();
}

static unsigned lesson_circle(unsigned side,unsigned x,unsigned z) {
 if(t.lesson!=3)return 0;
 for(unsigned slot=6;slot<11;++slot) {
  const tutorial_unit_t *u=&t.units[side^1][slot];
  if(u->active&&u->card==801&&abs((int)x-u->x)+abs((int)z-u->z)<2)return slot;
 }
 return 0;
}

static bool begin_mirror_force(unsigned side,unsigned caster,unsigned attacker) {
 unsigned enemy=side^1,targets=0,count=0;
 for(unsigned id=1;id<11;++id) {
  const tutorial_unit_t *target=&t.units[side][id];
  if(!target->active||(target->flags&32))continue; /* SearchUnitByRange key 0x35. */
  targets|=1u<<id;++count;
 }
 if(SzDuel_GetGraveCount(side)+count>120||SzDuel_GetGraveCount(enemy)>=120)return false;
 begin_reaction(TUTORIAL_MIRROR_FORCE,enemy,caster,attacker,targets);
 return true;
}

/* Ta_GetCeremSacrifice selectors: 0x1c is a card ID; the other
 * selectors in these three recipes are monster types. */
static unsigned ritual_result(unsigned card) {
 switch(card) {
 case 832:return 145;
 case 837:return dotr_lesson_ritual_result;
 case 840:return 220;
 case 842:return 10;
 case 848:return 422;
 case 850:return 76;
 default:return CARD_NONE;
 }
}
static bool ritual_material(unsigned side,unsigned slot,unsigned selector) {
 const tutorial_unit_t *u=&t.units[side][slot];
 if(!u->active||(u->flags&2))return false;
 return (selector&0xffff)==0x1c?u->card==selector>>16:(SzDuel_GetCardConstInfo(u->card)->kind&31)==selector;
}
static unsigned ritual_materials(unsigned side,unsigned card) {
 const unsigned ultimate[3]={0x1c,0x1c,0x1c};
 const unsigned guardian[3]={0x0063001c,0x023d001c,0x0216001c};
 const unsigned beetle[3]={0x018e001c,9,9};
 const unsigned sennen[3]={0x0279001c,4,4};
 const unsigned trihorn[3]={0x0050001c,0x0125001c,0x0060001c};
 const unsigned cosmo[3]={0x029b001c,0x00cc001c,0x004f001c};
 const unsigned *recipe=card==832?guardian:card==840?sennen:card==842?trihorn:
     card==848?beetle:card==850?cosmo:ultimate;
 unsigned best=UINT32_MAX,materials=0;
 for(unsigned a=1;a<6;++a)if(ritual_material(side,a,recipe[0]))
  for(unsigned b=1;b<6;++b)if(b!=a&&ritual_material(side,b,recipe[1]))
   for(unsigned c=1;c<6;++c)if(c!=a&&c!=b&&ritual_material(side,c,recipe[2])) {
    const unsigned offered[]={a,b,c};unsigned score=0;
    for(unsigned i=0;i<3;++i) {
     const tutorial_unit_t *u=&t.units[side][offered[i]];
     const CardConstInfo *info=SzDuel_GetCardConstInfo(u->card);
     int modifier=duel_terrain_bonus(u->card,t.terrain[u->z*7+u->x])+tutorial_unit_stat_bonus(&t,u);
     score+=duel_field_stat(info->apWithFlags&8191,modifier)+duel_field_stat(info->dpWithFlags&8191,modifier);
    }
    if(score<best) {best=score;materials=(1u<<a)|(1u<<b)|(1u<<c);}
   }
 return materials;
}
static bool begin_ritual(unsigned side,unsigned slot,unsigned result) {
 unsigned materials=ritual_materials(side,t.units[side][slot].card);
 if(SzDuel_GetGraveCount(side)+(materials?4:1)>120)return false;
 begin_reaction(TUTORIAL_ULTIMATE_RITUAL,side,slot,result,materials);
 return true;
}

static void reaction_restore(const tutorial_reaction_t *r) {
 SzDuel_CloseMsgPopup();
 t.focus_card=r->focus;t.focus_side=r->focus_side;t.camera_unit=-1;
 practice_camera_request(&t.camera,r->camera,16);
}

static void reaction_remove(unsigned side,unsigned slot) {
 unsigned card=t.units[side][slot].card;
 if(SzDuel_AddGrave(side,card)<0)abort();
 SzData_CalcExp(side,card,0,-4);
 SzDuel_DelUnit(side,slot);
}

/* Ta_Eff_044 opens both cards, waits for C602 and C601, then plays
 * C544 at the target. Apply the bind after C544 retires and the
 * parent advances from state 4 to 5. */
static void circle_tick(tutorial_reaction_t *r) {
 unsigned side=r->caster_side,enemy=side^1;
 tutorial_unit_t *target=&t.units[enemy][r->subject];
 switch(r->circle_phase) {
 case CIRCLE_REVEAL:
  if(!r->tick++)SzDuel_OpenMsgPopup(0,-120,80,0x103);
  if(t.units[side][r->caster].open_rate==255&&target->open_rate==255) {
   r->circle_phase=CIRCLE_CARD_CUE;r->tick=0;
  }
  break;
 case CIRCLE_CARD_CUE:
  effect_sound(602,++r->tick);
  if(r->tick>CIRCLE_CARD_CUE_TICKS) {
   SzDuel_SetUnitStatus(side,r->caster,0,1);
   spell_activation_begin(&t.activation);
   r->circle_phase=CIRCLE_ACTIVATE;r->tick=0;
  }
  break;
 case CIRCLE_ACTIVATE:
  activation_tick();
  if(t.activation.done) {
   reaction_remove(side,r->caster);
   reaction_focus(enemy,r->subject,16,r->subject<6&&(target->flags&4)&&target->visible);
   SzDuel_OpenMsgPopup(0,-120,80,(u16)dotr_lesson_circle_param?0x107:0x108);
   r->circle_phase=CIRCLE_STRIKE;r->tick=0;
  }
  break;
 case CIRCLE_STRIKE:
  effect_sound(544,++r->tick);
  if((u16)dotr_lesson_circle_param&&target->card<683)effect_sound(557,r->tick);
  if(r->tick>=CIRCLE_STRIKE_TICKS+1) {
   Ta_SetUnitCurseRest(enemy,r->subject,(dotr_lesson_circle_param>>16)&255);
   if(target->card<683)target->stat_modifier-=(u16)dotr_lesson_circle_param;
   target->flags|=1;
   platform_event("PRACTICE_SPELLBINDING_CIRCLE",target->card);
   reaction_restore(r);
   r->circle_phase=CIRCLE_RETURN;r->tick=0;
  }
  break;
 case CIRCLE_RETURN:
  if(++r->tick>=CIRCLE_RETURN_TICKS) {
   SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
   t.control=TUTORIAL_BOARD;
  }
  break;
 }
 changed();
}

static void reaction_phase(tutorial_reaction_t *r,tutorial_reaction_phase_t phase) {
 r->phase=phase;r->tick=0;
}

/* Ta_ManageDestroyEffect chooses a face-up monster if any are among the
 * affected units; it uses the full mask when there are no open monsters. */
static unsigned mirror_scatter_slot(unsigned side,unsigned targets) {
 unsigned face_up=0;
 for(unsigned slot=1;slot<6;++slot)if((targets&(1u<<slot))&&(t.units[side][slot].flags&4))
  face_up|=1u<<slot;
 if(face_up)targets=face_up;
 unsigned index=(unsigned)func_0019A5C8()%__builtin_popcount(targets);
 for(unsigned slot=1;slot<11;++slot)if(targets&(1u<<slot)) {
  if(!index)return slot;
  --index;
 }
 abort();
}

/* Ta_Eff_054 case 4 waits for the trap reveal, the flash at the attacker
 * and the per-target hits. C603 owns the close-up before any victims
 * leave the board. */
static void mirror_tick(tutorial_reaction_t *r) {
 unsigned side=r->caster_side,enemy=side^1;
 switch(r->phase) {
 case REACTION_REVEAL:
  if(t.units[side][r->caster].open_rate==255) {
   SzDuel_OpenMsgPopup(0,-120,80,0x103);
   reaction_phase(r,REACTION_CARD_CUE);
  }
  break;
 case REACTION_CARD_CUE:
  effect_sound(602,++r->tick);
  if(r->tick>=MIRROR_CUE_TICKS) {
   SzDuel_OpenMsgPopup(0,-120,80,t.units[side][r->caster].card+0x140);
   reaction_remove(side,r->caster);
   reaction_focus(enemy,r->subject,0,(t.units[enemy][r->subject].flags&4)!=0);
   reaction_phase(r,REACTION_FLASH);
  }
  break;
 case REACTION_FLASH:
  effect_sound(34,++r->tick);
  if(r->tick>=MIRROR_FLASH_TICKS) {
   if(!r->targets) {
    reaction_restore(r);
    reaction_phase(r,REACTION_RETURN);
    break;
   }
   if(!(r->targets&(r->targets-1))) {
    unsigned slot=__builtin_ctz(r->targets);
    reaction_focus(enemy,slot,0,slot<6&&(t.units[enemy][slot].flags&4)!=0);
   } else TaView_ReqStdCompleteView(0);
   reaction_phase(r,REACTION_HIT);
  }
  break;
 case REACTION_HIT:
  effect_sound(555,++r->tick);
  if(r->tick>=MIRROR_SCATTER_START) {
   r->scatter_slot=mirror_scatter_slot(enemy,r->targets);
   reaction_focus(enemy,r->scatter_slot,0,
       r->scatter_slot<6&&(t.units[enemy][r->scatter_slot].flags&4)!=0);
   reaction_phase(r,REACTION_SCATTER);
  }
  break;
 case REACTION_SCATTER:
  effect_sound(603,++r->tick);
  if(r->tick>=MIRROR_SCATTER_TICKS) {
   for(unsigned slot=1;slot<11;++slot)if(r->targets&(1u<<slot))reaction_remove(enemy,slot);
   platform_event("PRACTICE_MIRROR_FORCE",r->targets);
   reaction_restore(r);
   reaction_phase(r,REACTION_RETURN);
  }
  break;
 default:assert(0);
 }
}

/* Ta_Open plays C601 before dispatching Ta_Do_Magic. C059 reports
 * status 2 at 134 so the parent removes the offerings before its
 * next update adds the monster to the ritual square. */
static void ritual_tick(tutorial_reaction_t *r) {
 unsigned side=r->caster_side;
 switch(r->phase) {
 case REACTION_REVEAL:
  if(t.units[side][r->caster].open_rate==255) {
   spell_activation_begin(&t.activation);
   reaction_phase(r,REACTION_ACTIVATION);
  }
  break;
 case REACTION_ACTIVATION:
  activation_tick();
  if(t.activation.done) {
   reaction_remove(side,r->caster);
   if(!r->targets) {
    reaction_restore(r);
    reaction_phase(r,REACTION_RETURN);
    break;
   }
   for(unsigned slot=1;slot<6;++slot)if(r->targets&(1u<<slot))SzDuel_SetUnitStatus(side,slot,4,1);
   TaView_ReqStdCompleteView(16);
   reaction_phase(r,REACTION_MATERIAL_REVEAL);
  }
  break;
 case REACTION_MATERIAL_REVEAL:
  for(unsigned slot=1;slot<6;++slot)
   if((r->targets&(1u<<slot))&&t.units[side][slot].open_rate<255)return;
  SzDuel_OpenMsgPopup(0,-120,80,0x105);
  reaction_phase(r,REACTION_RITUAL);
  break;
 case REACTION_RITUAL:
  effect_sound(59,++r->tick);
  if(r->tick<8)t.blackout=128-9*r->tick;
  if(r->tick>RITUAL_SCENE_TICKS-10)t.blackout=t.blackout<112?t.blackout+16:128;
  if(r->tick==RITUAL_MATERIALS_STATUS) {
   for(unsigned slot=1;slot<6;++slot)if(r->targets&(1u<<slot))reaction_remove(side,slot);
  } else if(r->tick==RITUAL_RESULT_TICK) {
   SzDuel_AddUnit(side,r->anchor_x,r->anchor_z,r->subject,0);
   tutorial_unit_t *result=at(r->anchor_x,r->anchor_z);
   assert(!t.blocked&&result);
   result->flags|=1|4|16;
   r->result_slot=result-t.units[side];
   platform_event(t.live?"CAMPAIGN_DUEL_RITUAL":"PRACTICE_ULTIMATE_RITUAL",r->subject);
  } else if(r->tick>=RITUAL_SCENE_TICKS) {
   reaction_restore(r);
   reaction_phase(r,REACTION_RETURN);
  }
  break;
 default:assert(0);
 }
}

static void reaction_tick(void) {
 tutorial_reaction_t *r=&t.reaction;
 if(r->kind==TUTORIAL_CIRCLE) {circle_tick(r);return;}
 if(r->phase==REACTION_RETURN) {
  if(++r->tick>=REACTION_RETURN_TICKS) {
   SzDuel_SetWindowDraw(SzDuel_GetWindowDisp()!=0);
   t.control=TUTORIAL_BOARD;
  }
 } else if(r->kind==TUTORIAL_MIRROR_FORCE)mirror_tick(r);
 else ritual_tick(r);
 changed();
}
