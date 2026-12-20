#!/usr/bin/env python3
"""Original C604 object-space primitive assembly, with explicit math providers.
Runs the pinned R5900 effect helpers. Sin/cos and matrix-vector application
are host float providers; projection captures its input, so this is neither
PS2 rasterization nor a camera/SH4ZAM accuracy claim.
"""
from math_provider import host_math_flags
import argparse,json,math,subprocess,collections
from pathlib import Path
from abbreviated_battle_oracle import Machine,BASE,STATE,CARD,signed
class GeometryMachine(Machine):
    def __init__(self,repo):
        super().__init__(repo,'c604',True)
        self.effect='';self.corners=[];self.geometry=[];self.clamp=None
    def hook(self,pc):
        a,b,c=self.r[4:7]
        names={0x3200:'slash',0x24b0:'sparks',0x1300:'ring',0x460:'burst',0x2bf0:'rays'}
        if pc-BASE in names:
            self.effect=names[pc-BASE];self.corners=[];self.clamp=None
            return False
        if pc in (BASE+0x80,BASE+0x1040,BASE+0x2a90,BASE+0x120,
                  0x104540,0x104dc0,0x1036a0,0x20c630,0x1a22c0,0x1a2260):return False
        if pc in (0x20b480,0x20b550,0x20b620,0x20b730):
            angle=signed(a)*math.tau/65536 if pc in (0x20b480,0x20b550) else self.fp(self.f[12])
            self.f[0]=self.bits((math.cos if pc in (0x20b480,0x20b620) else math.sin)(angle))
            self.pc=self.r[31];return True
        if pc==0x20cdd0:
            p=[self.fp(self.get(c+4*i)) for i in range(3)]+[1.0]
            for row in range(4):
                value=0.0
                for col in range(4):value=self.fp(self.bits(value+self.fp(self.bits(self.fp(self.get(b+4*(col*4+row)))*p[col]))))
                self.put(a+row*4,self.bits(value))
            self.r[2]=0;self.pc=self.r[31];return True
        if pc==0x205440:
            self.corners.append([self.fp(self.get(a+4*i)) for i in range(3)])
            self.r[2]=1;self.pc=self.r[31];return True
        if pc==0x208cb0:
            self.clamp=b;self.r[2]=0;self.pc=self.r[31];return True
        if pc==0x2075f0:
            assert len(self.corners)==4,(self.effect,len(self.corners))
            self.geometry.append(dict(effect=self.effect,xyz=self.corners,
                uv=[[(self.get(a+24+24*i,2)&0x3fff)/16,(self.get(a+26+24*i,2)&0x3fff)/16] for i in range(4)],
                rgba=list(self.mem[a+16:a+20]),alpha=self.alpha_register,clamp=self.clamp))
            self.corners=[];self.r[2]=0;self.pc=self.r[31];return True
        return super().hook(pc)
def capture(repo,out):
    m=GeometryMachine(repo)
    for c in range(2):m.run(entry=0x1cd560,args=[CARD+c*0x100])
    m.run(350)
    initial=dict(rays=[[m.get(STATE+0x1b0+16*i+4*k) for k in range(3)] for i in range(64)],
                 sparks=[[m.fp(m.get(STATE+0xed0+12*i+4*k)) for k in range(3)] for i in range(60)])
    frames=[]
    for tick in range(1,43):
        m.geometry=[]
        scale=m.fp(m.get(STATE));result=m.run(-1)
        if m.geometry:frames.append(dict(tick=tick,scale=scale,quads=m.geometry))
    report=dict(evidence=__doc__,initial=initial,frames=frames)
    (out/'geometry-retail-traces.json').write_text(json.dumps(report)+'\n')
    native=Path(__file__).resolve().parents[1];exe=out/'abbreviated-geometry-test'
    subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-ffp-contract=off','-Wall','-Wextra','-Werror',
        '-g','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out),
        str(native/'tests/abbreviated_geometry_test.c'),'-lm','-o',str(exe)],check=True)
    result=subprocess.check_output([str(exe)],text=True)
    (out/'geometry-native-traces.jsonl').write_text(result)
    groups=collections.defaultdict(list)
    for line in result.splitlines():
        q=json.loads(line);groups[q['tick']].append(q)
    names=['slash','sparks','ring','burst','rays']
    origins=[(142,0),(176,64),(142,0),(176,32),(142,0)];error=0;count=0
    for f in frames:
        original=[q for q in f['quads'] if q['rgba'][3]];actual=groups[f['tick']]
        assert len(original)==len(actual)
        for a,b in zip(original,actual):
            assert a['effect']==names[b['kind']] and a['alpha']==0x8000000048
            assert a['rgba']==[(b['rgb']>>16)&255,(b['rgb']>>8)&255,b['rgb']&255,b['alpha']]
            for i,v in enumerate(b['vertices']):
                for k in range(3):error=max(error,abs(v[k]-a['xyz'][i][k]))
                for k in range(2):assert abs(v[3+k]+origins[b['kind']][k]-a['uv'][i][k])<1e-5
            count+=1
    assert error<.0001,error
    print(f'C604 NATIVE GEOMETRY PASS frames={len(frames)} visible_quads={count} max_coordinate_error={error} exact_uv_rgba=1 explicit_math_providers=1 projection=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();capture(a.repo,a.out)
