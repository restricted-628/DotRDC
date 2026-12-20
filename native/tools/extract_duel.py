#!/usr/bin/env python3
"""Recover bounded duel data and the five practice controllers."""
import argparse,hashlib,json,re,struct
from pathlib import Path
from extract_resident import function,typedef,write_if_changed
PINS={'include/game.h': '2091daae690f3b5610051b113c8b24dae8be2ae22a759f71157821d5d7623991', 'src/duel/szduel_state.c': '971ca29ad5cf533562596a6fccf0708c0188a3b0395b9f3cb7951cdd1e1de909', 'src/tutorial/lessons_1_2.c': 'd389723e0d21f6eaceb43094cdcbbae79abc6fb1a6e3aeabed7ad03b0ed32135', 'src/tutorial/lessons_3_5.c': '8a4e4433238a839d633b68ca3f40d6ea6daea8f40826f9d60d06606615ffa86a', 'src/tutorial/tatuto.c': '6ed4132bd0e8974b3fee98dacef0b3434de71c0af916cfb39cda62c9801453fa'}
PINS.update({'src/duel/szduel_act.c': '7c6865925a9d45a6549c1633cd33963bb45b6375cb793e87c1ac2c6891f2de50', 'src/duel/szduel_unit.c': '7b99cf5ae9010c13b8f298de81f9534b8e655c38047b0d8aebdf01c1242cfe43', 'src/duel/szduel_main.c': 'c147d9d43fda311a232e72a73aecf4263addbd8c1cb39bf65e8210075ede2529', 'src/duel/szduel_cards.c': '29e9bfd43327c86799f5c2524cdb33efd2449bc755daf53d1d8bb60ca0ac8a72'})
PINS.update({'src/rules/ta_battle.c': 'be9b5e6651f63cd358a2bdf2dec6803d374f90d6c992860dbc9fb79f87ea82eb', 'src/rules/ta_endphase.c': '7c9de7b8079ecb038468846e95ae17cf50d2a48d8c05c8acc0360d8e3a6521bd', 'src/rules/ta_effects_3.c': 'e00d1012b7a8d9eb7e5e29f73821a36131b47afaf3cf34acf96840b2170c858a', 'src/rules/ta_effects_2.c': '632655e6b4deda67fd4d439158c1ecd998c060ad06c4738565e604c9ae067dc5', 'src/rules/ta_util.c': '52fd30dd4044110c9da35ac968f0f0c6a79736c8cb88b24542dfd7a80a41b088'})
PINS.update({'src/rules/ta_enchant.c': '874438903533c4f8bc14f84cf14bd42b062fe7f84f2538227b5b3f2e5ae80df0', 'src/rules/ta_finishmove.c': '79da410d5eb0350ce62aebb2a9dc8c01b85d193e30bc030f921d940023fc8090', 'src/rules/ta_effects_1.c': 'ab021e4abd7eb0e70fb669cf29bebffbfa9071cc6973cefcf27a13b6e75a8327'})
PINS.update({'src/duel/szduel_map.c': 'e5895b6e35fbb8ab7c06a7edc34887e95a358d6b39cf23129f246ec6c3e30360'})
def generate(repo,out):
 sources={p:(repo/p).read_text() for p in ['include/game.h','src/duel/szduel_state.c','src/tutorial/lessons_1_2.c','src/tutorial/lessons_3_5.c','src/tutorial/tatuto.c']}
 for p,h in PINS.items():assert hashlib.sha256((repo/p).read_bytes()).hexdigest()==h,p
 state=sources['src/duel/szduel_state.c'];game=sources['include/game.h']
 names=re.findall(r'^(?:s32|u8|void) (SzDuel_\w+)\(',state,re.M)
 names=[n for n in names if n not in ['SzDuel_Xax2New','SzDuel_New2Xax','SzDuel_GetCamDist','SzDuel_GetPlayMotion','SzDuel_SetPlayerCur']]
 bodies=[function(state,n) for n in names]
 # No random deck shuffle is needed for the fixed-order practice decks.
 names.remove('SzDuel_AddDeck');bodies=[function(state,n) for n in names]
 bodies.insert(0,function(state,'convert_001DE0B0'));bodies.insert(1,function(state,'nonnegative_001DE570'))
 prototypes=[]
 for n in names:prototypes.append(function(state,n).split('{')[0].strip()+';')
 types=[typedef(game,n) for n in ['DuelDeck','DuelGrave','DuelHand','DuelPlayer']]
 types[-1]=types[-1].replace('UnitTask taskList[22];','u8 taskList[0x160];').replace('Vec4f pntCP;','float pntCP[4];').replace('Vec4f vecSP;','float vecSP[4];')
 # Host pointers must never change the retail byte offsets. The fields below
 # are scalar-only; the unadmitted PS2 pointer area remains opaque storage.
 types.append('''typedef struct DuelState {
 DuelPlayer players[2];u8 reserved[0xD52-0x6A0];
 u8 turnFirst,turnCount,turnOwner;u8 tail[0xD66-0xD55];
 struct {u8 other:7;u8 windowsShown:1;} f66;
 struct {u8 windowsDraw:1;u8 windowsBusy:1;u8 other:6;} f67;
 u8 end[8];
} DuelState;
typedef union {u8 b[0xD70];DuelState s;} DuelStateBytes;
extern DuelStateBytes duelState;
#define DUEL_STATE (&duelState.s)
#define DUEL_PLAYER(i) duel_player_checked(i)
static inline DuelPlayer *duel_player_checked(int i) {assert(i>=0&&i<2);return &duelState.s.players[i];}
_Static_assert(sizeof(DuelPlayer)==0x350,"duel player ABI");
_Static_assert(offsetof(DuelPlayer,deck)==0x1E0,"deck ABI");
_Static_assert(offsetof(DuelPlayer,hand)==0x324,"hand ABI");
_Static_assert(offsetof(DuelPlayer,lifePoints)==0x33A,"LP ABI");
_Static_assert(offsetof(DuelState,turnOwner)==0xD54,"turn ABI");
_Static_assert(sizeof(DuelStateBytes)==0xD70,"duel ABI");''')
 header='#pragma once\n#include "profile.h"\n#include <assert.h>\n'+game[game.index('#define CARD_COUNT'):game.index('/* A side\'s deck:')]+'\n'.join(types)+'\n'+'\n'.join(prototypes)+'\n'
 write_if_changed(out/'duel_api.h',header)
 write_if_changed(out/'recovered_duel.c','#include "duel_core.h"\n'+'\n\n'.join(bodies)+'\n')
 script=[]
 for file,n in [('src/tutorial/lessons_1_2.c','TaTuto_Lesson1'),('src/tutorial/lessons_1_2.c','TaTuto_Lesson2'),('src/tutorial/lessons_3_5.c','TaTuto_Lesson3'),('src/tutorial/lessons_3_5.c','func_00175E60'),('src/tutorial/lessons_3_5.c','func_00178320'),('src/tutorial/lessons_3_5.c','TaTuto_Lesson4'),('src/tutorial/lessons_3_5.c','TaTuto_Lesson5')]:
  text=function(sources[file],n);text=re.sub(r'    extern [^;]+;[^\n]*\n','',text);text=text.replace('SzPad_Check(', 'tutorial_pad_check(').replace('SzPad_SetAnalogInfo(', 'tutorial_analog(')
  text=text.replace('func_00175E60(1)', 'func_00175E60()') # callee has no arguments
  if n in ('TaTuto_Lesson2','TaTuto_Lesson3','TaTuto_Lesson5'):text=text.replace('{','{\n    (void)event;',1)
  if n in ('TaTuto_Lesson4','TaTuto_Lesson5'):text=text.replace('s32 x;','s32 x = 0;').replace('s32 y;','s32 y = 0;')
  script.append(text)
 helpers=sources['src/tutorial/tatuto.c']
 for n in ['func_0027FB30','func_0027FBA0','func_0027FC20','func_0027FDA0','func_0027F5B0']:
  text=function(helpers,n);text=re.sub(r'    extern [^;]+;[^\n]*\n','',text).replace('SzPad_Check(', 'tutorial_pad_check(');script.append(text)
 decl=[typedef(sources['src/tutorial/lessons_1_2.c'],'Tutorial_001747D0')]
 decl.extend(typedef(sources['src/tutorial/lessons_3_5.c'],name) for name in
             ('Tutorial_00175FE0','Tutorial_00178590','Tutorial_0017AA70'))
 decl.append(typedef(helpers,'TutoCtl_0027FC20'))
 # Read native-aligned rule constants through the pinned ELF mappings.
 from extract_data import ELF_SHA
 elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==ELF_SHA
 ph=struct.unpack_from('<I',elf,28)[0];sz,n=struct.unpack_from('<HH',elf,42)
 segs=[struct.unpack_from('<8I',elf,ph+i*sz) for i in range(n)]
 def read(a,n):
  seg=next(s for s in segs if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]);return elf[seg[1]+a-seg[2]:seg[1]+a-seg[2]+n]
 effects=[]
 for card in range(683):
  idx=struct.unpack('<H',read(0x2bf080+card*20+4,2))[0]
  assert idx==65535 or idx<256
  words=(0xffffffff,)*10 if idx==65535 else struct.unpack('<10I',read(0x2c9df0+idx*40,40))
  effects.append('{'+','.join('{'+str(words[i])+'u,'+str(words[i+1])+'u}' for i in range(0,10,2))+'}')
 leaders=['{'+','.join(map(str,struct.unpack('<20H',read(0x2c3338+c*40,40))))+'}' for c in range(683)]
 rules='#include "duel_rules.h"\nconst u32 duel_monster_effects[683][5][2]={'+',\n'.join(effects)+'};\n'
 rules+='const u16 duel_leader_effects[683][20]={'+',\n'.join(leaders)+'};\n'
 rules+='const u8 duel_equip_matches[683][7]={'+','.join('{'+','.join(map(str,read(0x29d580+c*7,7)))+'}' for c in range(683))+'};\n'
 equip_kinds=read(0x29d1f0+752,49)
 equip_scores=struct.unpack('<49H',read(0x29cf32+2*752,98))
 assert equip_kinds[0]==0 and equip_scores[0]==500 and equip_scores[2]==300 and equip_scores[6]==700
 rules+='const duel_equip_rule_t duel_equip_rules[49]={'+','.join(
  '{%d,%d}'%(kind,score) for kind,score in zip(equip_kinds,equip_scores))+'};\n'
 rules+=function((repo/'src/rules/ta_util.c').read_text(),'ChkAttrAdv')+'\n'
 # Nonmonster cards carry one effect from a separate table.
 lesson_effects=[]
 for card in (801,827,837):
  idx=struct.unpack('<H',read(0x2bf080+card*20+4,2))[0]
  lesson_effects.append(struct.unpack('<II',read(0x2cc5f0+idx*8,8)))
 assert lesson_effects==[(0,0x30258),(0x4b5,0),(0x325c,2)]
 rules+='const u32 dotr_lesson_circle_param=%#x;\n'%lesson_effects[0][1]
 rules+='const u16 dotr_lesson_ritual_result=%d;\n'%lesson_effects[2][1]
 # SzDuel_SetupMap reads 46 row-major 7x7 retail maps here.
 maps=read(0x2cee5c,46*49)
 assert max(maps)==9 and set(maps)==set(range(10))
 rows=[map(str,maps[i:i+49]) for i in range(0,len(maps),49)]
 rules+='const u8 dotr_retail_duel_maps[DUEL_RETAIL_MAPS][DUEL_BOARD_CELLS]={\n'+',\n'.join('{'+','.join(row)+'}' for row in rows)+'\n};\n'
 destiny=struct.unpack('<24H',read(0x2b8700,48))
 assert destiny[:3]==(999,999,999) and destiny[6:9]==(700,699,429)
 rules+='const u16 dotr_destiny_cards[8][3]={'+','.join('{'+','.join(map(str,destiny[i:i+3]))+'}' for i in range(0,24,3))+'};\n'
 # Preserve the first retail match for every unordered pair. Campaign decks
 # and intermediate fusion results can supply any of the legal cards.
 pairs={}
 for word in struct.unpack('<26540I',read(0x29e830,26540*4)):
  a,b,result=word&1023,(word>>10)&1023,(word>>20)&1023
  pairs.setdefault(word&0xfffff,result)
 rules+='const u32 dotr_teaching_fusions[]={'+','.join(f'0x{key|(value<<20):08x}u' for key,value in sorted(pairs.items()))+'};\n'
 rules+=f'const unsigned dotr_teaching_fusion_count={len(pairs)};\n'
 write_if_changed(out/'recovered_rules.c',rules)
 write_if_changed(out/'recovered_tutorial.c' ,'#include "tutorial.h"\n#pragma GCC diagnostic ignored "-Wunused-variable"\n'+'\n'.join(decl)+'\n'+'\n\n'.join(script)+'\n')
 tutorial_functions=[re.search(r'^(?:s32|void) (\w+)\(',body).group(1) for body in script]
 write_if_changed(out/'duel-provenance.json',json.dumps(dict(source_pins=PINS,duel_functions=names,tutorial_functions=tutorial_functions,adaptations=['Opaque fixed-width storage replaces unadmitted PS2 pointer fields and task records','Tutorial pad reads use the supplied native input snapshot','Conflicting decompiler block extern declarations removed; typed providers supply prototypes','Two calls drop an ignored argument to the no-argument func_00175E60; unused event parameters explicitly marked','Native controls admit guarded meadow turn transitions and ordinary monster battles; unsupported rules are held atomically'],limits=['No complete SzDuel_Act or card-effects engine in this extraction']),indent=2)+'\n')
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True);generate(a.repo,a.out)
