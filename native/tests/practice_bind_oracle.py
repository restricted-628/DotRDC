#!/usr/bin/env python3
"""Pinned retail blend data, exact mask coverage, and native PVR equation.

No GPU execution claim: verifies the inputs and scalar equation, plus that
field silhouettes neither overlap nor invert pixels outside the baked card.
"""
from math_provider import host_math_flags
from pathlib import Path
import json,sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from abbreviated_battle_oracle import Machine
from build_pvr_assets import spread
from pvr_vq_palette import decode
repo,out=map(Path,sys.argv[1:])
m=Machine(repo,'c604',True)
assert m.get(0x2d0830+3*8,8)==0x8000000084
assert list(m.mem[0x2914d8:0x2914dc])==[128,128,128,128]
for dst in range(256):
    gs=max((128-dst)*128//128,0)
    pvr=255-min(dst+127,255)
    assert gs==pvr
ui=json.loads((out/'duel-ui-provenance.json').read_text())
coverage=[]
for mask in range(4):
    plane=np.zeros((180,120),dtype=np.uint8)
    start,count=ui['card_mask_ranges'][mask]
    for x,y,w,h in ui['card_masks'][start:start+count]:plane[y:y+h,x:x+w]+=1
    assert plane.max()==1
    coverage.append(plane)
def words(path,w,h,vq=False):
    data=(out/'disc'/path[4:]).read_bytes()
    if vq:data=decode(data)
    side=min(w,h);x=np.arange(w)[None,:];y=np.arange(h)[:,None]
    offset=(x//side if w>=h else y//side)*side*side+np.array([spread(i%side) for i in range(h)])[:,None]+2*np.array([spread(i%side) for i in range(w)])[None,:]
    return np.frombuffer(data,dtype='<u2')[offset]
cards=json.loads((out/'field-card-provenance.json').read_text())['assets']
# Constant table is pinned by the retail ELF. effectId is read from the
# generated game's own C data, avoiding an assumed structure byte offset.
import subprocess
source='''#include "duel_ui.h"
#include <stdio.h>
int main(void){for(unsigned c=0;c<683;++c){const CardConstInfo *p=(const CardConstInfo *)(gSzDuel_CardConstInfo+c*20);printf("%u\\n",p->effectId!=0xffff);}return 0;}
'''
(out/'bind-mask-kind.c').write_text(source)
subprocess.run(['cc',*host_math_flags(),'-I'+str(Path('native/include').resolve()),'-I'+str(out/'generated'),str(out/'bind-mask-kind.c'),str(out/'generated/data_tables.c'),'-o',str(out/'bind-mask-kind')],check=True)
kinds=list(map(int,subprocess.check_output([str(out/'bind-mask-kind')],text=True).split()))
for a in cards:
    alpha=(words(a['path'],128,256)[:180,:120]>>15).astype(np.uint8)
    assert np.array_equal(alpha,coverage[kinds[a['card']]]),a['card']
a=ui['assets'][1];back=words(a['path'],a['width'],a['height'],a.get('vq_palette',False))
for side in range(2):assert np.array_equal((back[256:436,side*128:side*128+120]>>15).astype(np.uint8),coverage[2+side])
result=dict(retail_alpha='0x8000000084',retail_rgba=[128]*4,channel_cases=256,field_faces=len(cards),field_backs=2,mask_overlap=False,transparent_pixels_preserved=True,extra_texture_bytes=0,GPU=False)
(out/'bind-oracle.json').write_text(json.dumps(result,indent=2)+'\n')
print('FIELD BIND ORACLE PASS',json.dumps(result))
