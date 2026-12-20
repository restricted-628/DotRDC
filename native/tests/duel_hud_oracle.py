#!/usr/bin/env python3
"""Execute retail HUD state instructions up to the first draw call.
No graphics, emulator, timing, or hardware claim.
"""
from pathlib import Path
import itertools,json,subprocess,sys
from abbreviated_battle_oracle import Machine,STOP
repo,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
D=0x317490
class Window(Machine):
 def hook(self,pc):
  assert pc==0x1d9ee0,hex(pc) # first SetWindowDefPrioZ, after the scalar state
  self.pc=STOP;return True
m=Window(repo,'c604',False);rows=[];expect=[]
for slide,direction,shown,busy,hand,effect,side in itertools.product((0,1,7,8,15,16,120,127,128),range(2),range(2),range(2),range(5),range(2),range(2)):
 m.mem[D:D+0xd70]=bytes(0xd70)
 m.put(D+0xd3c,side^1,1);m.put(D+0xd3d,7,1);m.put(D+0xd3e,slide,1)
 m.put(D+0xd54,side,1);m.put(D+0xd53,91,1)
 m.put(D+0xd67,direction|(busy<<1)|(4 if hand==1 else 0),1)
 for addr,value in zip((0xd45,0xd47,0xd48),(hand==2,hand==3,hand==4)):m.put(D+addr,int(value),1)
 m.put(D+0xd65,effect<<4,1);m.put(D+0xd66,shown<<7,1)
 m.run(entry=0x1b11c0,args=[0])
 rows.append([slide,side^1,7,side,91,direction,shown,busy,int(hand!=0),effect])
 expect.append([m.get(D+0xd3e,1),m.get(D+0xd3c,1),m.get(D+0xd3d,1),m.get(D+0xd67,1)&1])
c='''#include "duel_hud.h"
#include <stdio.h>
int main(void) {duel_hud_t h;unsigned side,turn,draw,shown,busy,hand,effect;
while(scanf("%u %u %u %u %u %u %u %u %u %u",&h.slide,&h.side,&h.turn,&side,&turn,&draw,&shown,&busy,&hand,&effect)==10) {
 bool next=duel_hud_step(&h,side,turn,draw,shown,busy,hand,effect);
 printf("%u %u %u %u\\n",h.slide,h.side,h.turn,next);
}return 0;}
'''
p=out/'duel-hud-oracle.c';p.write_text(c);exe=out.resolve()/'duel-hud-oracle'
subprocess.run(['cc','-std=gnu17','-O1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(Path(__file__).resolve().parents[1]/'include'),str(p),'-o',str(exe)],check=True)
actual=[list(map(int,line.split())) for line in subprocess.check_output([str(exe)],input='\n'.join(' '.join(map(str,r)) for r in rows)+'\n',text=True).splitlines()]
assert len(actual)==len(expect)
for r,a,e in zip(rows,actual,expect):assert a==e,(r,a,e)
(out/'duel-hud-oracle.json').write_text(json.dumps(dict(cases=len(rows),entry='0x1b11c0',stop_before='SzDuel_SetWindowDefPrioZ',original_instructions=True,GPU=False),indent=2)+'\n')
print(f'DUEL HUD ORACLE PASS cases={len(rows)} original_instructions=1 slide=1 hidden_latch=1 busy=1 hand_override=1 GPU=0')
