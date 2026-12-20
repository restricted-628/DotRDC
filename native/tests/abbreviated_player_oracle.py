#!/usr/bin/env python3
"""Actual native child scheduler against pinned retail caller and child traces."""
from math_provider import host_math_flags
import json,subprocess,sys
from pathlib import Path
from abbreviated_caller_oracle import CallerMachine,INFO
repo,out=map(Path,sys.argv[1:]);native=Path(__file__).resolve().parents[1]
source=(native/'tests/abbreviated_sequence_test.c').read_text().split('int main(')[0].replace('"abbreviated_sequence.h"','"abbreviated_player.h"')
source+=r'''
int main(int argc,char **argv) {
 assert(argc==5);abbreviated_player_t p;
 abbreviated_sequence_config_t c={.from=1,.to=258,.mode=atoi(argv[1]),.destroy_mask=atoi(argv[2]),.bind_mask=atoi(argv[3]),.damage=atoi(argv[4])};
 printf("{\"events\":[");abbreviated_player_begin(&p,c,emit,NULL);puts("],\"result\":1}");
 for(unsigned tick=0;tick<300&&!p.sequence.done;++tick) {
  count=0;printf("{\"events\":[");bool live=abbreviated_player_step(&p,true,true,true,emit,NULL);
  const abbreviated_sequence_input_t *i=&p.observation;
  printf("],\"result\":%u,\"input\":{\"active\":[%u,%u,%u],\"status\":%u,\"ready\":true,\"loaded\":true},\"impact_tick\":%u,\"return_tick\":%u}\n",live,i->impact_alive,i->return_alive,i->aux_alive,i->impact_status,p.impact.tick,p.returning.tick);
 }
 assert(p.sequence.done);count=0;assert(!abbreviated_player_step(&p,true,true,true,emit,NULL)&&count==0);
}
'''
(out/'abbreviated-player-test.c').write_text(source)
exe=out/'abbreviated-player-test'
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(native/'include'),str(out/'abbreviated-player-test.c'),'-o',str(exe)],check=True)
traces=json.loads((out/'prepared-battle/lifecycle-retail-traces.json').read_text())['traces'];cases=[]
for mode,mask,bind in [(0,1,0),(1,2,0),(2,3,0),(3,0,0),(0,1,1),(1,2,2),(3,0,2)]:
 damage=350 if mode<2 else 0
 rows=[json.loads(x) for x in subprocess.check_output([str(exe),str(mode),str(mask),str(bind),str(damage)],text=True).splitlines()]
 m=CallerMachine(repo)
 par=damage|(1<<16 if mode==0 else 1<<17 if mode==1 else 0)|((mask&1)<<18)|((mask&2)<<18)|((bind&1)<<26)|((bind&2)<<24)|((mode in (1,2))<<28)
 for i,v in enumerate([1,1,0x102,par]):m.put(INFO+4*i,v)
 assert m.call(True)==rows[0]
 impact=next(t['frames'] for t in traces if t['module']=='c604' and t['mode']==mode and t['target'] and not t['fast'])
 ret=next(t['frames'] for t in traces if t['module']=='c605' and t['mode']==mask and t['target'])
 prior_i=prior_r=0
 for row in rows[1:]:
  inp=row['input'];m.active=[bool(v) for v in inp['active']];m.status=inp['status'];m.ready=m.loaded=True
  assert m.call()=={k:row[k] for k in ('events','result')},(mode,mask,bind,row)
  it,rt=row['impact_tick'],row['return_tick']
  if it>prior_i:
   expected=impact[it-1];assert inp['status']==expected['status'] and bool(inp['active'][0])==(expected['status']!=8)
  if rt>prior_r:assert bool(inp['active'][1])==(ret[rt-1]['status']!=8)
  prior_i,prior_r=it,rt
 cases.append(dict(mode=mode,mask=mask,bind=bind,rows=rows))
(out/'abbreviated-player-traces.json').write_text(json.dumps(cases)+'\n')
print('ABBREVIATED PLAYER PASS cases=7 original_child_status=1 original_caller_events=1 retirement_idempotent=1 updates='+str(sum(len(c['rows'])-1 for c in cases)))
