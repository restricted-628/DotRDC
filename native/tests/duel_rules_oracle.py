#!/usr/bin/env python3
"""Compare native no-trigger meadow combat with the pinned original Battle.
Host-only semantic evidence. Unsupported effect providers abort if reached.
"""
from math_provider import host_math_flags
from pathlib import Path
import sys,re,hashlib,subprocess
native=Path(__file__).resolve().parents[1];sys.path.insert(0,str(native/'tools'))
from extract_resident import function,typedef
from extract_duel import PINS
repo=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
p=repo/'src/rules/ta_battle.c';assert hashlib.sha256(p.read_bytes()).hexdigest()==PINS['src/rules/ta_battle.c'];source=p.read_text()
body=function(source,'Battle');body=re.sub(r'    extern [^;]+;[^\n]*\n','',body)
c='''#include "duel_rules.h"
#include "abbreviated_battle.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned cards[2],curses[2],defense;
CardConstInfo *SzDuel_GetCardConstInfo(s32 card) {assert(card>=0&&card<683);return (CardConstInfo *)(gSzDuel_CardConstInfo+20*card);}
static s32 SzDuel_GetUnitKind(s32 side,s32 id) {(void)id;return SzDuel_GetCardConstInfo(cards[side])->kind;}
static s32 SzDuel_GetUnitAttr(s32 side,s32 id) {(void)id;return SzDuel_GetCardConstInfo(cards[side])->lvAttr&15;}
static s32 SzDuel_GetUnitAP(s32 side,s32 id,s32 mode) {(void)id;(void)mode;return SzDuel_GetCardConstInfo(cards[side])->apWithFlags&8191;}
static s32 SzDuel_GetUnitDP(s32 side,s32 id,s32 mode) {(void)id;(void)mode;return SzDuel_GetCardConstInfo(cards[side])->dpWithFlags&8191;}
static s32 SzDuel_GetUnitLevel(s32 side,s32 id,s32 mode) {(void)id;(void)mode;return SzDuel_GetCardConstInfo(cards[side])->lvAttr>>4;}
static s32 SzDuel_GetUnitCardNo(s32 side,s32 id) {(void)id;return cards[side];}
static s32 SzDuel_GetUnitCurseRest(s32 side,s32 id) {(void)id;return curses[side];}
static s32 SzDuel_GetUnitStatus(s32 side,s32 id,s32 bit) {(void)id;assert(side==1&&bit==3);return defense;}
static s32 SzDuel_GetUnit(s32 side,s32 id) {(void)id;return side+1;}
static s32 Ta_GetParamOfs(s32 unit,s32 x,s32 z,s32 ap) {(void)unit;(void)x;(void)z;(void)ap;return 0;}
static s32 GetStatCap(s32 n) {return n<0?0:n>9999?9999:n;}
static s32 Manage_AtkEfc(s32 s,s32 i,s32 d,s32 j,void *p) {(void)s;(void)i;(void)d;(void)j;(void)p;return 0;}
static s32 Ta_IsLDAbl(s32 ability,s32 side) {assert(ability==6&&side==1);return 0;}
static void SzDuel_CalcUnitAP(s32 s,s32 id,s32 op,s32 v) {(void)s;(void)id;assert(op==0&&v==0);}
static void SzDuel_CalcUnitDP(s32 s,s32 id,s32 op,s32 v) {SzDuel_CalcUnitAP(s,id,op,v);}
s32 SzData_CalcExp(s32 s,s32 card,s32 op,s32 v) {(void)s;(void)card;(void)op;(void)v;return 1;}
s64 SzData_GetRank(s32 side,s32 card) {(void)side;(void)card;abort();}
#define Ta_IsLDRangeAvility(...) (abort(),0)
#define Ta_IsResistAll(...) (abort(),0)
#define Chk_Enc(...) (abort(),0)
#define Ta_GetCurrentSide(...) (abort(),0)
#define SzDuel_SetUnitStatus(...) (abort(),0)
'''
c+=typedef(source,'Flags_00246810')+'\n'+typedef(source,'Status_00246810')+'\n'+function(source,'encode_00246810')+'\n'+body
c+='''
int main(void) {
 const unsigned ids[]={0,60,156,21,5,22,169,100,631};unsigned cases=0;
 for(unsigned a=0;a<9;++a)for(unsigned d=0;d<9;++d)for(unsigned de=0;de<2;++de)for(unsigned ca=0;ca<2;++ca)for(unsigned cd=0;cd<2;++cd)for(unsigned leader=0;leader<2;++leader) {
  cards[0]=ids[a];cards[1]=ids[d];defense=de;curses[0]=ca;curses[1]=cd;
  s32 raw[4]={0};assert(Battle(1,leader?0:1,0,1,3,3,raw)==1);
  duel_battle_result_t r=duel_battle_compare(cards[0],cards[1],de,leader,ca,cd);
  unsigned flags=raw[3];
  unsigned mode=abbreviated_mode(r.attack,r.defend,r.defense,r.leader,r.damage);
  unsigned original_mode=leader?(r.damage?0:3):(r.damage?((flags>>28)&1):((flags&(1u<<28))?2:3));
  assert(mode==original_mode);
  assert((raw[1]&65535)==1); /* effect from is attacking side zero, slot one */
  assert((raw[2]&65535)==(leader?1:257));
  assert(r.damage==(flags&65535));
  if(leader) {assert(raw[0]==0x5d&&r.damage_side==1&&!r.destroy_attack&&!r.destroy_defend);}
  else {
   assert(raw[0]==0x5e);
   assert(r.destroy_attack==!!(flags&(1u<<19))&&r.destroy_defend==!!(flags&(1u<<18)));
   assert(r.bind_attack==!!(flags&(1u<<26))&&r.bind_defend==!!(flags&(1u<<25)));
   if(r.damage)assert(r.damage_side==!!(flags&(1u<<16)));
  }
  ++cases;
 }
 printf("DOTR ORIGINAL BATTLE ORACLE PASS cases=%u meadow_no_triggers=1 attack_defense_leader=1 attribute_curse=1\\n",cases);
}
'''
(out/'duel-rules-oracle.c').write_text(c)
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out/'generated'),str(out/'duel-rules-oracle.c'),str(native/'src/duel_rules.c'),str(out/'generated/data_tables.c'),str(out/'generated/recovered_rules.c'),'-o',str(out/'duel-rules-oracle')],check=True)
subprocess.run([str(out/'duel-rules-oracle')],check=True,env={**__import__('os').environ,'ASAN_OPTIONS':'halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1'})
