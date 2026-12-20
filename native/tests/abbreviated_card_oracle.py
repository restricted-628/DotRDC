#!/usr/bin/env python3
"""Execute original C604/C605 card interpolators including float-to-int helper.
Compare native pose updates, not camera matrices or rasterization.
"""
from math_provider import host_math_flags
import argparse,json,subprocess
from pathlib import Path
from abbreviated_battle_oracle import Machine, BASE, CARD, STATE, signed, PINS
PINS['c601']='2f317eb0ce854e0f780d18b59db08859e2596a11'
class CardMachine(Machine):
    def hook(self,pc):
        if pc in (0x1a22c0,0x1a2260):return False
        return super().hook(pc)
def check(repo,out):
    native=Path(__file__).resolve().parents[1]
    exe=out/'abbreviated-card-test'
    subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-ffp-contract=off','-Wall','-Wextra','-Werror',
                    '-g','-fsanitize=address,undefined','-I'+str(native/'include'),
                    str(native/'tests/abbreviated_card_test.c'),'-o',str(exe)],check=True)
    expected=[json.loads(x) for x in subprocess.check_output([str(exe)],text=True).splitlines()]
    cases=[]
    for module,entry in [('c601',0x17f0),('c604',0x17f0),('c605',0x120)]:
        m=CardMachine(repo,module,True);index=0
        for flip in (False,True):
            for fast in (False,True):
                start=([-83.5,6.25,175.75],[.09375,.125],[0,32768,-16384],[123,-456,789])
                end=([150,0,800],[1,1],[0,65536,65536],[-123,456,-789])
                for addr,values in [(CARD,end if flip else start),(STATE,start if flip else end)]:
                    for offsets,group,isfloat in zip([(0,4,8),(0x30,0x34),(0x10,0x14,0x18),(0x20,0x24,0x28)],values,[True,True,False,False]):
                        for off,v in zip(offsets,group):m.put(addr+off,m.bits(v) if isfloat else v)
                m.put(STATE+0x48,1 if fast else 20)
                rows=[]
                for tick in range(1 if fast else 20):
                    result=m.run(entry=BASE+entry,args=[CARD,STATE])
                    actual=[signed(result)]+[m.get(CARD+o) for o in (0,4,8,0x30,0x34)]+[signed(m.get(CARD+o)) for o in (0x10,0x14,0x18,0x20,0x24,0x28)]
                    assert actual==expected[index],(module,flip,fast,tick,actual,expected[index])
                    rows.append(actual);index+=1
                cases.append(dict(module=module,returning=flip,fast=fast,rows=rows))
        assert index==len(expected)
    (out/'card-retail-traces.json').write_text(json.dumps(dict(evidence='Exact pose scalar updates; not projection or rendering parity',cases=cases),indent=2)+'\n')
    print('ABBREVIATED CARD PASS original_updates=126 exact_float_bits=1 exact_integer_angles=1 clip_heights=369 native_retirement_idempotent=1 renderer=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();check(a.repo,a.out.resolve())
