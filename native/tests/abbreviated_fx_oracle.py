#!/usr/bin/env python3
"""C604 effect fade/slash/rotation and counter-admission byte oracle.
The original slash update executes; projection/matrix and packet submission
are stubbed. This does not validate geometry, randomized color or GS output.
"""
from math_provider import host_math_flags
import argparse,json,subprocess
from pathlib import Path
from abbreviated_battle_oracle import Machine,BASE,STATE,CARD
class FxMachine(Machine):
    counter_drawn=False
    def hook(self,pc):
        if pc==BASE+0x2a90:
            self.ray_origin=((self.seed*1103515245+12345)&0x7fffffff)%65536
            return False
        if pc in (BASE+0x3200,BASE+0x80):return False
        if pc==BASE+0x1d10:self.counter_drawn=True
        if pc in (0x20c630,0x20cdd0,0x205440,0x2075f0):
            # No geometry claim: the far-depth slash path only needs all
            # projection-success flags. Its scalar edge update is original.
            self.r[2]=int(pc==0x205440);self.pc=self.r[31];return True
        return super().hook(pc)
def check(repo,out):
    native=Path(__file__).resolve().parents[1];exe=out/'abbreviated-fx-test'
    subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-Wall','-Wextra','-Werror','-g',
        '-fsanitize=address,undefined','-I'+str(native/'include'),
        str(native/'tests/abbreviated_fx_test.c'),'-o',str(exe)],check=True)
    cases=[];count=0
    for mode in range(4):
        for fast in (False,True):
            expected=[json.loads(x) for x in subprocess.check_output([str(exe),str(mode),str(int(fast))],text=True).splitlines()]
            m=FxMachine(repo,'c604',True)
            for c in range(2):m.run(entry=0x1cd560,args=[CARD+c*0x100])
            m.run(mode<<16|(0x40000 if fast else 0)|350)
            rows=[]
            for index,want in enumerate(expected):
                before_rebound=bool(m.get(STATE+0x13f8)&0x80000000)
                m.counter_drawn=False;status=m.run(-1)
                got=[index+1,status]+[m.get(STATE+o,1) for o in (0xeb,0xebb,0x15b,0x6bb,0xabb)]+[(m.get(STATE+0x1b0)-m.ray_origin)&0xffffffff,m.fp(m.get(STATE+0x134)),int(m.counter_drawn),170 if before_rebound else 470,170 if mode else 470]
                assert got==want,(mode,fast,index,got,want)
                rows.append(got);count+=1
            cases.append(dict(mode=mode,fast=fast,updates=rows))
    (out/'fx-retail-traces.json').write_text(json.dumps(dict(evidence=__doc__,cases=cases),indent=2)+'\n')
    print(f'ABBREVIATED FX CLOCKS PASS updates={count} cases=8 slash_edge=1 layer_fades=1 ray_rotation=1 counter_admission=1 geometry=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();check(a.repo,a.out.resolve())
