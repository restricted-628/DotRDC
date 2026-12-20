#!/usr/bin/env python3
"""BTL_000 retail instructions versus native single-card leader presentation.
No leader ability6, natural damage modifier or AP/DP modifier is admitted.
Child-before-caller is an explicit provider, not retail scheduler proof.
"""
import json, subprocess, sys
from pathlib import Path
from abbreviated_caller_oracle import CallerMachine, INFO
from abbreviated_battle_oracle import STATE, signed, trace
from math_provider import host_math_flags
repo,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
native=Path(__file__).resolve().parents[1]
source=(native/'tests/abbreviated_sequence_test.c').read_text().split('int main(')[0].replace('"abbreviated_sequence.h"','"abbreviated_player.h"')
source+=r'''
int main(int argc,char **argv) {
 assert(argc==3);unsigned side=atoi(argv[1]),damage=atoi(argv[2]);abbreviated_player_t p;
 abbreviated_sequence_config_t c={.from=(side<<8)|1,.to=(side^1)<<8,.mode=damage?0:3,.damage=damage,.leader=true};
 printf("{\"events\":[");abbreviated_player_begin(&p,c,emit,NULL);puts("],\"result\":1}");
 for(unsigned tick=0;tick<300&&!p.sequence.done;++tick) {
  count=0;printf("{\"events\":[");bool live=abbreviated_player_step(&p,true,true,true,emit,NULL);
  const abbreviated_sequence_input_t *i=&p.observation;
  assert(!p.impact.target&&!p.returning.target);
  printf("],\"result\":%u,\"active\":[%u,%u,%u],\"status\":%u,\"it\":%u,\"rt\":%u}\n",live,i->impact_alive,i->return_alive,i->aux_alive,i->impact_status,p.impact.tick,p.returning.tick);
 }
 assert(p.sequence.done);count=0;assert(!abbreviated_player_step(&p,true,true,true,emit,NULL)&&!count);
}
'''
(out/'leader-test.c').write_text(source);exe=out/'leader-test'
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(native/'include'),str(out/'leader-test.c'),'-o',str(exe)],check=True)
class LeaderMachine(CallerMachine):
 def __init__(self,repo,lp):
  super().__init__(repo);self.lp=lp
 def hook(self,pc):
  a,b,c,d=self.r[4:8]
  if pc==0x271740:assert a==6;result=0
  elif pc==0x1df470:result=self.lp
  elif pc==0x1e1030:result=60 if b==0 else 156
  elif pc==0x215b10:self.events.append(['exp',a,b,c,signed(d)]);result=0
  else:return super().hook(pc)
  self.r[2]=result;self.pc=self.r[31];return True
 def call(self,init=False):
  self.events=[];result=self.run(entry=0x273e60,args=[INFO,STATE,0 if init else -1])
  return dict(result=result,events=self.events)
traces=[trace(repo,'c604',mode,False,False) for mode in (0,3)]+[trace(repo,'c605',0,False)]
cases=[]
for side in range(2):
 for damage,lp in [(0,4000),(350,3650),(4000,0)]:
  rows=[json.loads(x) for x in subprocess.check_output([str(exe),str(side),str(damage)],text=True).splitlines()]
  m=LeaderMachine(repo,lp)
  for i,v in enumerate([0x5d,(side<<8)|1,side^1,damage]):m.put(INFO+4*i,v)
  assert m.call(True)==rows[0]
  impact=next(t['frames'] for t in traces if t['module']=='c604' and t['mode']==(0 if damage else 3) and not t['target'] and not t['fast'])
  ret=next(t['frames'] for t in traces if t['module']=='c605' and not t['mode'] and not t['target'])
  pi=pr=0
  for tick,row in enumerate(rows[1:]):
   m.active=list(map(bool,row['active']));m.status=row['status'];events=[]
   for e in row['events']:
    if e[0]=='leader_exp':events.extend([['exp',side,156,0,20 if lp else 24],['exp',side^1,60,0,-8]])
    else:events.append(e)
   expected=dict(result=row['result'],events=events);actual=m.call()
   assert actual==expected,(side,damage,tick,actual,expected)
   if row['it']>pi:
    ref=impact[row['it']-1];assert row['status']==ref['status'] and bool(row['active'][0])==(ref['status']!=8)
   if row['rt']>pr:assert bool(row['active'][1])==(ret[row['rt']-1]['status']!=8)
   pi,pr=row['it'],row['rt']
  cases.append(dict(side=side,damage=damage,lp=lp,rows=rows))
(out/'leader-retail-comparison.json').write_text(json.dumps(cases)+'\n')
print('LEADER BATTLE PASS cases=6 retail_caller_events=1 retail_single_card_children=1 LP_once=1 EXP=1 GPU=0')
