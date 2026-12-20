#!/usr/bin/env python3
"""C605 emitter instructions with explicit trig/projection/RNG providers.
Captures source particle state and local flame corners, not a GS framebuffer.
The billboard projection provider fixes depth at800; the real size helper runs.
"""
from math_provider import host_math_flags
import argparse,json,math,struct,subprocess
from pathlib import Path
from abbreviated_battle_oracle import Machine,BASE,STATE,CARD,signed
class DestructionMachine(Machine):
    instruction_limit=1500000
    def __init__(self,repo,target=True):
        super().__init__(repo,'c605',target)
        self.quads=[];self.corners=[];self.kind=0;self.side=0
    def hook(self,pc):
        a,b,c,d=self.r[4:8]
        if pc in (BASE+0x440,BASE+0xfd0):
            self.kind=int(pc==BASE+0xfd0)
            self.side=int((b if self.kind else c)==STATE+(0x3a70 if self.kind else 0x36e0))
            self.corners=[]
            return False
        if pc in (BASE+0x80,BASE+0x3c10,0x105260,0x1018e0,0x20c630,0x1a23b0,0x1a2260,0x1a22c0):return False
        if pc in (0x20b480,0x20b550,0x20b620,0x20b730):
            angle=signed(a)*math.tau/65536 if pc in (0x20b480,0x20b550) else self.fp(self.f[12])
            self.f[0]=self.bits((math.cos if pc in (0x20b480,0x20b620) else math.sin)(angle))
        elif pc==0x20cdd0:
            # C605 admitted emitter rotation is initialized to zero.
            assert all(self.get(STATE+e+4*k)==0 for e in (0x3a30,0x3a90) for k in range(3))
            self.mem[a:a+12]=self.mem[c:c+12]
        elif pc==0x205440:
            point=[self.fp(self.get(a+4*i)) for i in range(3)]
            if self.kind:self.corners=[]
            self.corners.append(point)
            self.put(c,32768,2);self.put(c+2,32768,2);self.put(c+4,1)
            self.put(d,self.bits(800));self.r[2]=1;self.pc=self.r[31];return True
        elif pc==0x101600:
            self.r[2]=1;self.pc=self.r[31];return True
        elif pc==0x208cb0:pass
        elif pc==0x2075f0:
            stride=16 if self.kind else 24
            self.quads.append(dict(kind=self.kind,side=self.side,xyz=self.corners.copy(),
                uv=[[(self.get(a+24+stride*i,2)&0x3fff)/16,(self.get(a+26+stride*i,2)&0x3fff)/16] for i in range(4)],
                rgba=list(self.mem[a+16:a+20]),alpha=self.alpha_register,
                half=(self.get(a+48,2)-self.get(a+32,2))/32 if self.kind else 0))
            self.corners=[]
        else:return super().hook(pc)
        self.r[2]=0;self.pc=self.r[31];return True
    def snapshot(self):
        result=[]
        for side in range(2):
            e=STATE+(0x36e0 if side else 0x3590);s=STATE+(0x3a70 if side else 0x3a10)
            pts=STATE+(0x4ad0 if side else 0x3ad0)
            result.append(dict(cy=self.get(e+20),alpha=self.get(e+11,1),small_alpha=self.get(s+11,1),
                flames=[[self.get(e+48+16*i),self.get(e+52+16*i),self.get(e+60+16*i,2),self.get(e+62+16*i,2)] for i in range(16)],
                flakes=[[self.get(pts+16*i),self.get(pts+4+16*i),self.get(pts+12+16*i,1),self.get(pts+13+16*i,1),signed(self.get(pts+14+16*i,2),16)] for i in range(256)]))
        return dict(seed=self.seed,sides=result)
def main(repo,out):
    reports=[]
    for mode,target in [(0,True),(1,True),(2,True),(3,True),(1,False),(3,False)]:
        m=DestructionMachine(repo,target)
        m.run(mode);frames=[]
        initial=m.snapshot()
        for tick in range(1,(50 if mode else 36)+1):
            m.quads=[];m.corners=[];m.run(-1)
            frames.append(dict(tick=tick,state=m.snapshot(),quads=m.quads))
        reports.append(dict(mode=mode,target=target,initial=initial,frames=frames))
        print('C605 original emitters captured',mode,target,len(frames),flush=True)
    (out/'destruction-retail-traces.json').write_text(json.dumps(dict(evidence=__doc__,cases=reports))+'\n')
def compare(out):
    cases=json.loads((out/'destruction-retail-traces.json').read_text())['cases']
    native=Path(__file__).resolve().parents[1];exe=out/'destruction-test'
    subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-ffp-contract=off','-Wall','-Wextra','-Werror',
        '-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out),
        str(native/'tests/abbreviated_destruction_test.c'),'-o',str(exe)],check=True)
    count=updates=0;error=0
    for case in cases:
        lines=subprocess.check_output([str(exe),str(case['mode']),str(int(case['target']))],text=True).splitlines()
        (out/f"destruction-native-{case['mode']}-{int(case['target'])}.jsonl").write_text('\n'.join(lines)+'\n')
        actual=[json.loads(line) for line in lines]
        assert actual[0]==case['initial'],('initial',case['mode'])
        assert len(actual)==len(case['frames'])+1
        for a,b in zip(actual[1:],case['frames']):
            assert a['state']==b['state'],('state',case['mode'],case['target'],b['tick'])
            original=[q for q in b['quads'] if q['rgba'][3]]
            assert len(a['quads'])==len(original),(case['mode'],b['tick'],len(a['quads']),len(original))
            for q,r in zip(a['quads'],original):
                assert (q['kind'],q['side'],q['alpha'])==(r['kind'],r['side'],r['rgba'][3])
                assert r['rgba'][:3]==[128]*3 and r['alpha']==0x8000000048
                frame=q['frame'];u,v=(32*(frame%4),32*(frame//4)) if q['kind'] else (24*(frame//2),32*(frame%2))
                w,h=(32,32) if q['kind'] else (23,31)
                assert r['uv']==[[u,v],[u+w,v],[u,v+h],[u+w,v+h]]
                for i in range(1 if q['kind'] else 4):
                    for k in range(2):error=max(error,abs(q['xy'][i][k]-r['xyz'][i][k]))
                if q['kind']:assert r['half']==77/32
                count+=1
            updates+=1
    assert error<.0001,error
    print(f'C605 NATIVE DESTRUCTION PASS cases={len(cases)} updates={updates} visible_quads={count} exact_state_bits_uv_rgba=1 max_coordinate_error={error} explicit_math_providers=1 projection=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path)
    p.add_argument('--compare-only',action='store_true');a=p.parse_args()
    if not a.compare_only:main(a.repo,a.out)
    compare(a.out)
