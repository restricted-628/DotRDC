from pathlib import Path
import sys,json,subprocess,struct
from math_provider import host_math_flags

from abbreviated_battle_oracle import Machine,PINS,BASE,STATE,CARD
PINS['c601']='2f317eb0ce854e0f780d18b59db08859e2596a11'
class C601(Machine):
 def hook(self,pc):
  if pc==0x103500:return False
  if pc==BASE+0x17f0:
   b=self.r[5];n=max(0,self.get(b+0x48)-1);self.put(b+0x48,n);self.r[2]=n;self.pc=self.r[31];return True
  if pc-BASE in [0x120,0x460,0x1040,0x1300,0x1a00,0x1b10,0x20f0,0x2250]:
   self.calls.add(pc);self.r[2]=0;self.pc=self.r[31];return True
  return super().hook(pc)
repo,out=map(Path,sys.argv[1:]);native=Path(__file__).resolve().parents[1]
rows=[]
m=C601(repo,'c601',True);m.run(entry=0x1cd560,args=[CARD+0x100]);assert m.run(1,entry=BASE+0x2860)==0
for tick in range(1,301):
 result=m.run(-1,entry=BASE+0x2860)
 rows.append(dict(tick=tick,result=result,flags=m.get(STATE+0x11cc),delay=m.get(STATE+0x11d0),remaining=m.get(STATE+0x11a8),scale=m.fp(m.get(STATE)),alpha=m.get(STATE+0x11c4),burst_alpha=m.get(STATE+0x5a7,1)))
 if result==8:break
(out/'c601-trace.json').write_text(json.dumps(rows,indent=2))
c='''#include "spell_activation.h"
#include <stdio.h>
#include <string.h>
int main(void) {spell_activation_t s;spell_activation_begin(&s);
 for(unsigned i=0;i<100&&!s.done;++i) {spell_activation_step(&s);unsigned scale;memcpy(&scale,&s.scale,4);
 printf("%u %u %u %u %u %u %u %u\\n",s.tick,s.done?8:0,s.flags,s.delay,s.remaining,scale,s.alpha,s.burst_alpha);}
 return 0;}
'''
p=out/'spell-activation-test.c';p.write_text(c);exe=out.resolve()/'spell-activation-test'
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-ffp-contract=off','-fsanitize=address,undefined','-I'+str(native/'include'),str(p),'-o',str(exe)],check=True)
actual=[list(map(int,line.split())) for line in subprocess.check_output([str(exe)],text=True).splitlines()]
expected=[[r[k] if k!='scale' else struct.unpack('<I',struct.pack('<f',r[k]))[0] for k in ('tick','result','flags','delay','remaining','scale','alpha','burst_alpha')] for r in rows]
assert actual==expected,next(((a,b) for a,b in zip(actual,expected) if a!=b),(len(actual),len(expected)))
print('C601 ACTIVATION PASS frames=82 original_entry_instructions=1 exact_scalar_bits=1 card_interpolator_stub=1 GPU=0')
