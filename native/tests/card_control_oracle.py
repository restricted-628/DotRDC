#!/usr/bin/env python3
"""Compare native card-control blending to the original executable instructions.
This covers the quantized pose interpolation, not projection or GPU output.
"""
import json,subprocess,sys
from pathlib import Path
from math_provider import host_math_flags
from abbreviated_battle_oracle import Machine,CARD,STATE,signed
class ControlMachine(Machine):
 def hook(self,pc):
  if pc in (0x1a22c0,0x1a2260):return False
  return super().hook(pc)
repo,out=(Path(v).resolve() for v in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
exe=out/'card-control-test'
subprocess.run(['cc',*host_math_flags(),'-std=c17','-O2','-ffp-contract=off','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(native/'include'),str(native/'tests/card_control_test.c'),'-lm','-o',str(exe)],check=True)
expected=[json.loads(row) for row in subprocess.check_output([str(exe)],text=True).splitlines()]
m=ControlMachine(repo,'c604',True)
m.mem[STATE:STATE+0x100]=bytes(0x100);m.put(STATE,CARD)
for offset,values in [(0x10,[-250,8,800,1]),(0x20,[50,5.01,-100,1]),(0x70,[.46875,.489130437,1,0]),(0x80,[.1,.1,1,0])]:
 for i,v in enumerate(values):m.put(STATE+offset+4*i,m.bits(v))
for offset,values in [(0x30,[0,65536,65536,0]),(0x40,[-16384,32768,32768,0]),(0x50,[-8192,-32768,0,0]),(0x60,[0,0,0,0])]:
 for i,v in enumerate(values):m.put(STATE+offset+4*i,v)
m.put(STATE+0x98,128,2);m.put(STATE+0x9f,0x78,1)
rows=[];max_ulp=0
for tick in range(31):
 m.put(STATE+0x9a,tick*128//30,2)
 result=m.run(entry=0x1cdeb0,args=[STATE]);assert result==1
 actual=[m.get(CARD+o) for o in (0,4,8,0x30,0x34)]+[signed(m.get(CARD+o)) for o in (0x10,0x14,0x18,0x20,0x24,0x28)]
 # R5900 MADD and SH-4 scalar arithmetic can round the product at different
 # points. Require exact integer turns and at most one binary32 ULP in poses;
 # never emulate VU arithmetic in the target renderer to erase that difference.
 assert actual[5:]==expected[tick][5:],(tick,actual,expected[tick])
 for a,b in zip(actual[:5],expected[tick][:5]):max_ulp=max(max_ulp,abs(a-b))
 assert max_ulp<=1,(tick,max_ulp,actual,expected[tick]);rows.append(actual)
(out/'card-control-retail-traces.json').write_text(json.dumps({'evidence':__doc__,'max_position_scale_ulp':max_ulp,'rows':rows})+'\n')
print(f'CARD CONTROL PASS original_updates=31 position_scale_max_ulp={max_ulp} exact_wrapped_angles=1 quantized_progress=1 renderer=0')
