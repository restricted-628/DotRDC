#!/usr/bin/env python3
"""Execute the pinned BTL_001 caller; effect/camera/audio services are providers.
Child use/status observations come from prior original-entry lifecycle traces.
This checks caller reactions and ordering, not the retail global scheduler.
"""
from math_provider import host_math_flags
import argparse,json,re,subprocess
from pathlib import Path
from abbreviated_battle_oracle import Machine,STATE,signed
INFO=0x440000
class CallerMachine(Machine):
    def __init__(self,repo):
        super().__init__(repo,'c604',True)
        self.events=[];self.active=[False,False,False];self.status=0;self.ready=True;self.loaded=True
    def hook(self,pc):
        a,b,c,d=self.r[4:8];event=None;result=0
        if pc in (0x255960,0x255cd0,0x250300):return False
        if pc in (0x1f9d30,0x1faf60):result=INFO+0x100
        elif pc==0x1de7e0:event=['window',a]
        elif pc==0x1de780:result=1
        elif pc==0x1e4530:event=['close']
        elif pc==0x255ac0:event=['load',b]
        elif pc==0x260af0:event=['camera',a,b,c,d]
        elif pc==0x260a70:event=['restore',b]
        elif pc==0x217710:event=['sound',a,b]
        elif pc==0x1a86a0:event=['blur',a]
        elif pc==0x1e1e10:result=255 if self.ready else 254
        elif pc==0x1e1cb0:result=128
        elif pc==0x1f5ec0:result=1
        elif pc==0x255b50:result=int(self.loaded)
        elif pc==0x1f5970:event=['busy',a,b]
        elif pc==0x1e42c0:event=['popup',a,signed(b),signed(c),d]
        elif pc==0x255a30:
            module=self.get(a);fr,to,par=[self.get(a+4*i) for i in (1,2,3)]
            assert module in (604,605,500),module
            result={604:0,605:1,500:2}[module]
            event=['spawn',module,fr,to,par]
        elif pc==0x1f4f10:event=['sleep',a,b]
        elif pc==0x1f51d0:result=int(self.active[a])
        elif pc==0x1f52d0:result=self.status
        elif pc==0x1f6cf0:event=['fade_board',a]
        elif pc==0x1f6ce0:event=['fade_monster',a]
        elif pc==0x2670f0:assert a==44;result=b
        elif pc==0x1de540:result=0
        elif pc==0x1de2a0:result=1
        elif pc==0x27f830:result=1
        elif pc==0x250360:result=a
        elif pc==0x1df490:event=['lp',a,b,c]
        elif pc==0x2503b0:event=['curse',a,b,c]
        else:return super().hook(pc)
        if event:self.events.append(event)
        self.r[2]=result;self.pc=self.r[31];return True
    def call(self,init=False):
        self.events=[];result=self.run(entry=0x2747a0,args=[INFO,STATE,0 if init else -1])
        return dict(result=result,events=self.events)
def capture(repo,out):
    traces=json.loads((out/'lifecycle-retail-traces.json').read_text())['traces'];cases=[]
    for mode,mask,bind,delay in [(0,1,0,False),(1,2,0,False),(2,3,0,False),(3,0,0,False),(0,1,1,False),(1,2,2,False),(0,1,0,True)]:
        m=CallerMachine(repo);damage=350 if mode<2 else 0
        par=damage|(1<<16 if mode==0 else 1<<17 if mode==1 else 0)|((mask&1)<<18)|((mask&2)<<18)|((bind&1)<<26)|((bind&2)<<24)|((mode in (1,2))<<28)
        for i,v in enumerate([1,1,0x102,par]):m.put(INFO+4*i,v)
        init=m.call(True);rows=[];child=0;index=0;awake=False;aux_remaining=0
        impact=next(t['frames'] for t in traces if t['module']=='c604' and t['mode']==mode and t['target'] and not t['fast'])
        ret=next(t['frames'] for t in traces if t['module']=='c605' and t['mode']==mask and t['target'])
        for tick in range(250):
            # Explicit child-before-caller provider. No claim about the PS2
            # scheduler: both native and original receive these same inputs.
            m.active=[False,False,aux_remaining>0];m.status=0
            aux_remaining=max(0,aux_remaining-1)
            if child:
                seq=impact if child==1 else ret
                if child==1 or awake:
                    index+=1
                    if index<=len(seq):
                        status=seq[index-1]['status'];m.active[child-1]=status!=8
                        if child==1:m.status=status
                else:m.active[1]=True
            m.ready=not(delay and tick<30);m.loaded=not(delay and tick<62)
            observed=dict(active=m.active.copy(),status=m.status,ready=m.ready,loaded=m.loaded)
            row=m.call();row['input']=observed;rows.append(row)
            for e in row['events']:
                if e[:2]==['spawn',604]:child=1;index=0
                if e==['sleep',1,0]:child=2;index=0;awake=True
                if e[:2]==['spawn',500]:aux_remaining=5
            if row['result']==0:break
        else:raise AssertionError('caller did not retire')
        cases.append(dict(mode=mode,mask=mask,bind=bind,delay=delay,damage=damage,init=init,rows=rows))
        print('CALLER captured',mode,mask,bind,delay,'updates',len(rows),flush=True)
    (out/'caller-retail-traces.json').write_text(json.dumps(dict(evidence=__doc__,cases=cases))+'\n')
def compare(out):
    native=Path(__file__).resolve().parents[1];exe=out/'abbreviated-sequence-test'
    subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O2','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
        '-I'+str(native/'include'),str(native/'tests/abbreviated_sequence_test.c'),'-o',str(exe)],check=True)
    cases=json.loads((out/'caller-retail-traces.json').read_text())['cases'];count=0
    for case in cases:
        inputs=[]
        for row in case['rows']:
            i=row['input'];inputs.append(' '.join(str(int(v)) for v in [*i['active'][:2],i['status'],i['ready'],i['loaded'],i['active'][2]]))
        result=subprocess.check_output([str(exe)]+[str(case[k]) for k in ('mode','mask','bind','damage')],input='\n'.join(inputs)+'\n',text=True)
        actual=[json.loads(line) for line in result.splitlines()]
        assert actual[0]==case['init'],(case,actual[0])
        for tick,(a,b) in enumerate(zip(actual[1:],case['rows']),1):
            assert a==dict(result=b['result'],events=b['events']),(case['mode'],case['mask'],case['bind'],tick,a,b)
        assert len(actual)==len(case['rows'])+1
        count+=len(case['rows'])
    print(f'ABBREVIATED CALLER PASS cases={len(cases)} updates={count} exact_events_and_order=1 original_instructions=1 provider_child_scheduler=1 GPU=0')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
    capture(a.repo,a.out);compare(a.out)
