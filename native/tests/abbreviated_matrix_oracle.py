#!/usr/bin/env python3
"""Original SzDuel_GetCardNode split transform with explicit VU-multiply/trig providers.
Original R5900 transform construction and corner generation run unchanged.
The host multiplication follows the documented VU instruction order, but
this is not VU bit parity, camera projection, lighting or rasterization proof.
"""
from math_provider import host_math_flags
import argparse,json,math,subprocess
from pathlib import Path
from abbreviated_battle_oracle import Machine,CARD,STATE,STOP
class MatrixMachine(Machine):
    def matrix(self,a):return [[self.fp(self.get(a+16*c+4*r)) for r in range(4)] for c in range(4)]
    def hook(self,pc):
        a,b,c,d=self.r[4:8]
        if pc in (0x20c940,0x20c630,0x1da4c0):return False
        if pc in (0x20b480,0x20b550):
            angle=(a&65535)*math.tau/65536
            self.f[0]=self.bits((math.cos if pc==0x20b480 else math.sin)(angle))
        elif pc in (0x20bbb0,0x20eba0):
            for i in range(16):self.put(a+4*i,self.bits(int(i%5==0)))
        elif pc in (0x20bc00,0x20bcf0):
            left,right=(self.matrix(a),self.matrix(b)) if pc==0x20bc00 else (self.matrix(b),self.matrix(a))
            for col in range(4):
                for row in range(4):
                    value=self.fp(self.bits(left[0][row]*right[col][0]))
                    for k in range(1,4):value=self.fp(self.bits(value+self.fp(self.bits(left[k][row]*right[col][k]))))
                    self.put(a+16*col+4*row,self.bits(value))
        elif pc in (0x20baf0,0x20cdd0,0x208cb0):pass
        elif pc==0x2070f0:
            self.result=[v for col in self.matrix(a) for v in col]
            self.corners=[[self.fp(self.get(c+48*i+4*k)) for k in range(3)] for i in range(4)]
            self.pc=STOP;self.r[2]=4;return True
        else:return super().hook(pc)
        self.r[2]=0;self.pc=self.r[31];return True
def check(repo,out):
    native=Path(__file__).resolve().parents[1];exe=out/'abbreviated-matrix-test'
    subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-ffp-contract=off','-Wall','-Wextra','-Werror',
        '-fsanitize=address,undefined','-I'+str(native/'include'),str(native/'tests/abbreviated_matrix_test.c'),'-lm','-o',str(exe)],check=True)
    poses=[]
    for i in range(41):
        t=i/40
        poses.append([-83.5+(150+83.5)*t,6.25*(1-t),175.75+(800-175.75)*t,
            .1+.9*t,.125+.875*t,int(-16384*(1-t)),int(65536*t),int(65536*t),-1200,32768,2300])
    poses+=[[0,0,800,1,1,0,0,0,0,0,0],[150,0,800,1,1,0,65536,65536,0,0,0]]
    actual=[json.loads(line) for line in subprocess.check_output([str(exe)],input='\n'.join(' '.join(map(str,p)) for p in poses)+'\n',text=True).splitlines()]
    m=MatrixMachine(repo,'c604',True);cases=[];error=0
    for p,want in zip(poses,actual):
        m.mem[CARD:CARD+0x100]=bytes(0x100)
        for off,v in zip((0,4,8,0x30,0x34),p[:5]):m.put(CARD+off,m.bits(v))
        for off,v in zip((0x10,0x14,0x18,0x20,0x24,0x28),p[5:]):m.put(CARD+off,v)
        m.put(CARD+0x38,m.bits(1));m.put(CARD+0x78,STATE);m.put(CARD+0x81,0x70,1)
        m.run(entry=0x1d9f00,args=[CARD,0])
        assert m.corners==[[-128,184,0],[-128,-184,0],[128,-184,0],[128,184,0]],m.corners
        for a,b in zip(m.result,want):error=max(error,abs(a-b))
        cases.append(dict(pose=p,original_matrix=m.result,native_matrix=want))
    assert error<.0001,error
    (out/'matrix-retail-traces.json').write_text(json.dumps(dict(evidence=__doc__,cases=cases))+'\n')
    print(f'ABBREVIATED CARD MATRIX PASS poses={len(poses)} max_error={error} split_rotation_order=1 original_corners=1 explicit_trig_VU_providers=1 projection=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();check(a.repo,a.out)
