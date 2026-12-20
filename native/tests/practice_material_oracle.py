#!/usr/bin/env python3
"""Execute retail material scaling; check offline binding and baked board RGB.
Not a VU shader, PS2 rasterizer, or complete monster-lighting parity claim.
"""
from pathlib import Path
import os
import hashlib, json, random, struct, sys
from abbreviated_battle_oracle import Machine
native=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(native/'tools'))
from practice_material import scaled_material, f32
repo,out=map(Path,sys.argv[1:]);m=Machine(repo,'c604',True)
packet,params=0x700000,0x701000

def original(material,intensity):
    m.mem[packet:packet+64]=struct.pack('<4I12f',0x10000003,0,0x10000000,0x6c03003c,*material)
    m.mem[params:params+128]=bytes(128);m.put(params+4,0x80,1)
    d,a,o=map(f32,intensity)
    m.mem[params+0x30:params+0x3c]=struct.pack('<3f',f32(d*o),f32(a*o),1)
    m.run(entry=0x212250,args=[packet,packet+64,0,0,params])
    return struct.unpack_from('<12f',m.mem,packet+16)

rng=random.Random(0x212250)
for case in range(256):
    material=[f32(rng.random()*255) for _ in range(12)]
    if case%4==0:material[4]=0
    gains=[rng.random()*2,rng.random()*2,rng.random()]
    assert struct.pack('<12f',*original(material,gains))==struct.pack('<12f',*scaled_material(material,gains))
board=struct.unpack_from('<3f',m.mem,0x291000)
monster=struct.unpack_from('<3f',m.mem,0x29100c)
assert board[0]==0 and abs(board[1]-.8)<1e-6
report=json.loads((out/'practice-provenance.json').read_text())
assert report['lighting']['gains']==[board[1],board[0],board[2]]
disc=Path(os.environ['DISC'])
vertices=0;models=0
for source,model in zip(report['sources'],report['models']):
    if not model['lighting_baked']:continue
    with (disc/source['file']).open('rb') as file:
        file.seek(source['offset']);blob=file.read(source['bytes'])
    assert hashlib.sha256(blob).hexdigest()==source['sha256']
    h=struct.unpack_from('<28I',blob);expected=set()
    for packet_index in (6,10):
        p=h[packet_index]+((struct.unpack_from('<I',blob,h[packet_index]+4)[0]&0xfffffff) if packet_index==6 else 0)
        while p<h[packet_index]+h[packet_index+1]:
            tag=struct.unpack_from('<I',blob,p)[0]
            if tag==0x10000003:
                material=struct.unpack_from('<12f',blob,p+16);lit=original(material,board)
                assert tuple(scaled_material(material,board))==lit
                # This board preset has no diffuse term. Keep source's
                # zero-diffuse material guard and alpha untouched.
                assert not any(lit[4:7])
                rgb=[min(255,max(0,int(f32(f32(v/128)*255)+.5))) for v in lit[:3]]
                alpha=round(int(material[7])*255/128) if packet_index==10 else 255
                expected.add((alpha<<24)|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2]);p+=64
            elif tag==0x10000008:p+=144
            elif tag==0x10000000 or tag>>28==3:p+=16
            else:raise AssertionError(hex(tag))
    data=(out/'disc'/model['path'][4:]).read_bytes();p=8;end=8+model['vertex_words']*4
    while p<end-4:
        tag,count=struct.unpack_from('<II',data,p);count>>=16;assert tag&255==35
        for i in range(count):
            color=struct.unpack_from('<I',data,p+20+i*16)[0]
            assert color in expected,(source['name'],hex(color),[hex(c) for c in expected])
        vertices+=count;p+=8+count*16
    assert p==end-4;models+=1
result=dict(entry='0x212250',original_instruction_cases=256,baked_models=models,baked_vertices=vertices,
            board_intensity=list(board),monster_intensity=list(monster),zero_diffuse_guard=True,
            limits=['Validates intensity binding and ambient-only board bake; animated monster normals and VU lighting accumulation remain separate'])
(out/'material-oracle.json').write_text(json.dumps(result,indent=2)+'\n')
print('MATERIAL ORACLE PASS',json.dumps(result))
