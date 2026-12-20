#!/usr/bin/env python3
"""Native request interpolation versus original request/step instructions.
View setters are bounded providers; no model attachment or GPU parity claim.
"""
from math_provider import host_math_flags
import json,math,struct,subprocess,sys
from pathlib import Path
from abbreviated_battle_oracle import Machine
CAM=0x470000;DEST=CAM+128;REQ=0x31bec0
class Requests(Machine):
 def __init__(self,repo,values):
  super().__init__(repo,'c604',True);self.put(0x31beb0,CAM)
  self.mem[REQ:REQ+8*48]=bytes(8*48)
  for i,v in enumerate(values[:4]):self.put(CAM+48+4*i,self.bits(v))
  for i,v in enumerate(values[4:]):self.put(CAM+4*i,self.bits(v))
 def hook(self,pc):
  if pc in (0x1a22c0,0x1a2260):return False
  result=0
  if pc==0x1a8760:result=1
  elif pc in (0x1f90e0,0x1f8f80):pass
  elif pc==0x1fb360:
   ptr=self.r[5]
   for i in range(3):self.put(CAM+4*i,self.get(ptr+4*i))
   tau=self.fp(self.bits(6.2831855));v=self.fp(self.bits(tau+self.fp(self.get(CAM+4))))
   self.put(CAM+4,self.bits(math.fmod(v,tau)))
  else:raise AssertionError(('unexpected call',hex(pc)))
  self.r[2]=result;self.pc=self.r[31];return True
repo,out=map(Path,sys.argv[1:]);native=Path(__file__).resolve().parents[1]
cases=[]
f=lambda v:struct.unpack('<f',struct.pack('<f',v))[0]
angle=lambda v:f(f(3.1415927)*v/32768)
for frames in (0,1,12,30):
 for a,b in ((0x4000,0xbfff),(0xbfff,0x4000),(0xff00,0x100),(0x100,0xff00),(0x1000,0x9000)):
  start=[10,20,30,1,450,angle(a),angle(0x17ff),0]
  dest=[-50,40,-100,1,100,angle(b),angle(0x2000),0]
  cases.append((frames,start,dest))
# SzDuel_Init reads these retail ELF vectors before replacing the yaw.
retail=Requests(repo,[0]*8)
entry_target=list(struct.unpack_from('<4f',retail.mem,0x2910c0))
entry_orbit=list(struct.unpack_from('<4f',retail.mem,0x2910d0))
assert entry_target[:3]==[0,0,0] and entry_orbit==[50,0,1.5706217288970947,0]
for side in (0,1):
 heading=angle(0xc000 if side else 0x4000)
 target=[0,40,-150 if side else 150,1]
 orbit=[200,heading,angle(0x2000),0]
 cases.append((32,entry_target+[50,heading,entry_orbit[2],0],target+orbit))
cases.append((32,[0,40,150,1,200,angle(0x4000),angle(0x2000),0],
                  [0,40,-150,1,200,angle(0xc000),angle(0x2000),0]))
source='#include "practice_camera.h"\n#include <stdio.h>\nint main(void){\n'
for i,(frames,start,dest) in enumerate(cases):
 def init(v):return '{{'+','.join(f'{x:.9e}f' for x in v[:4])+'},{'+','.join(f'{x:.9e}f' for x in v[4:])+'}}'
 source+='{practice_camera_t c={.current='+init(start)+'};practice_camera_pose_t d='+init(dest)+';practice_camera_request(&c,d,'+str(frames)+');\n'
 source+='while(practice_camera_step(&c)){printf("%u",'+str(i)+');for(unsigned j=0;j<3;++j)printf(" %.9g",c.current.target[j]);for(unsigned j=0;j<3;++j)printf(" %.9g",c.current.polar[j]);puts("");}}\n'
source+='return 0;}\n';p=out/'camera-oracle.c';p.write_text(source)
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-ffp-contract=off','-fsanitize=address,undefined','-I'+str(native/'include'),str(p),'-lm','-o',str(out/'camera-oracle')],check=True)
rows=[x.split() for x in subprocess.check_output([str(out/'camera-oracle')],text=True).splitlines()];traces=[];peak=0
for i,(frames,start,dest) in enumerate(cases):
 m=Requests(repo,start)
 for j,v in enumerate(dest):m.put(DEST+4*j,m.bits(v))
 for typ,ptr in ((3,DEST),(4,DEST+16)):assert m.run(entry=0x1fa8a0,args=[0,0,typ,frames,0,ptr])==1
 expected=[]
 for row in (r for r in rows if int(r[0])==i):
  m.run(entry=0x1fa220,args=[0,0]);v=[m.fp(m.get(CAM+48+4*j)) for j in range(3)]+[m.fp(m.get(CAM+4*j)) for j in range(3)]
  error=max(abs(a-float(b)) for a,b in zip(v,row[1:]));peak=max(peak,error);assert error<.00005,(i,error,v,row)
  expected.append(v)
 traces.append(dict(frames=frames,start=start,destination=dest,original_updates=expected))
(out/'camera-interpolation-traces.json').write_text(json.dumps(traces)+'\n')
print(f'CAMERA INTERPOLATION PASS original_request_and_update=1 cases={len(cases)} updates={len(rows)} max_error={peak} view_setters=bounded GPU=0')
