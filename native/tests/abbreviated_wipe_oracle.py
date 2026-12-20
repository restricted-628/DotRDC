#!/usr/bin/env python3
"""Recover C605's wipe silhouette/UV rows from its original drawing helper.
Projection and lighting are deliberately stubbed. The native composed-card
clip preserves this silhouette but does not reuse the PS2 RTT's UV rounding.
"""
import argparse,json
from pathlib import Path
from abbreviated_battle_oracle import Machine,BASE,STATE,CARD
class WipeMachine(Machine):
    def hook(self,pc):
        if pc in (BASE+0x80,0x1a22c0,0x1a2260):return False
        if pc in (0x1d9f00,0x1da7a0,0x205440,0x2075f0):
            a,b,c=self.r[4:7]
            if pc==0x205440:
                self.corners.append([self.fp(self.get(a+4*i)) for i in range(3)])
            elif pc==0x2075f0:
                self.uv=[[(self.get(a+24+24*i,2)&0x3fff)/16,
                          (self.get(a+26+24*i,2)&0x3fff)/16] for i in range(4)]
            self.r[2]=int(pc==0x205440);self.pc=self.r[31];return True
        return super().hook(pc)
def check(repo,out):
    m=WipeMachine(repo,'c605',True);cases=[]
    heights=list(range(369));h=368.0;step=m.fp(m.bits(18.4))
    for i in range(21):
        h=m.fp(m.bits(h-step)) if h>=step else 0
        heights.append(h)
    for h in heights:
        m.mem[STATE:STATE+0x80]=bytes(0x80)
        m.put(STATE+4,0x80801);m.put(STATE+8,m.bits(h));m.put(STATE+12,0x80808080)
        m.put(STATE+0x14,256,2);m.put(STATE+0x16,368,2)
        m.corners=[];m.uv=[]
        m.run(entry=BASE+0x28c0,args=[CARD,STATE+0x1000,STATE])
        edge=m.fp(m.bits(184.0-h))
        assert m.corners==[[-128.,184.,0.],[128.,184.,0.],[-128.,edge,0.],[128.,edge,0.]],(h,m.corners)
        rows=int(m.fp(m.bits(368.0*m.fp(m.bits(h/368.0)))))-1
        expected_v=(rows*16&0x3fff)/16
        assert m.uv==[[0.,0.],[255.,0.],[0.,expected_v],[255.,expected_v]],(h,m.uv,expected_v)
        assert m.alpha_register==0x8000000088
        cases.append(dict(height=h,edge=edge,source_uv=m.uv))
    (out/'wipe-retail-traces.json').write_text(json.dumps(dict(evidence=__doc__,cases=cases),indent=2)+'\n')
    print(f'ABBREVIATED WIPE PASS heights={len(cases)} large_face=256x368 top_preserved=1 source_uv_rows=1 projection=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();check(a.repo,a.out)
