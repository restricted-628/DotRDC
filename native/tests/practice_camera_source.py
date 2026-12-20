#!/usr/bin/env python3
"""Execute pinned tutorial camera helpers; request API captured, not rendered."""
import json,sys
from pathlib import Path
from abbreviated_battle_oracle import Machine,STATE
CP=0x460000;LOOK=CP+16;SAVE=CP+32
class CameraMachine(Machine):
 def __init__(self,repo):
  super().__init__(repo,'c604',True);self.events=[]
  for i,v in enumerate([12,34,56,1,450,1.5,.6,0]):self.put(CP+4*i,self.bits(v))
 def hook(self,pc):
  result=0
  if pc==0x1fa810:self.events.append(['free',self.r[4],self.r[5]])
  elif pc==0x1f9d30:result=CP
  elif pc==0x1faf60:result=LOOK
  elif pc==0x1fa8a0:
   ptr=self.r[9];self.events.append(['request',*self.r[4:9],[self.fp(self.get(ptr+4*i)) for i in range(4)]])
  else:raise AssertionError(('unexpected call',hex(pc)))
  self.r[2]=result;self.pc=self.r[31];return True
repo,out=map(Path,sys.argv[1:]);cases=[]
for frames in (0,1,30,255,256):
 m=CameraMachine(repo);m.run(entry=0x27fab0,args=[SAVE]);assert m.mem[SAVE:SAVE+32]==m.mem[CP:CP+32]
 m.run(entry=0x27fa30,args=[SAVE,frames]);assert [e[4] for e in m.events if e[0]=='request']==[frames&255]*2
 m.events=[];m.run(entry=0x27ffc0,args=[frames]);assert m.fp(m.get(LOOK))==900
 requests=[e for e in m.events if e[0]=='request'];assert [e[3] for e in requests]==[3,4]
 assert [e[4] for e in requests]==[frames&255]*2 and requests[1][-1][0]==900
 cases.append({'frames':frames,'half_far':m.events})
(out/'camera-source-traces.json').write_text(json.dumps(cases,indent=2)+'\n')
print('CAMERA SOURCE PASS snapshot_bytes=32 duration_u8=1 half_far_mutates_before_request=1 cases=5 GPU=0')
