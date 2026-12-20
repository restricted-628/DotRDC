#!/usr/bin/env python3
"""Prepare the two title ornaments from retail model group 5/set 3.
Only the admitted single-joint strips and Y-only idle tracks are accepted.
PS2 packet decoding stays offline; runtime gets 14 native vertices per model.
"""
import hashlib,struct,zlib
from pathlib import Path
from build_pvr_assets import dotr_rh2,twiddle,write_changed
from practice_motion import Skeleton,read_motions,transform
from extract_data import ELF_SHA

def build(repo,disc,out):
    elf=(repo/'assets/SLUS_205.15').read_bytes()
    assert hashlib.sha256(elf).hexdigest()==ELF_SHA
    ph=struct.unpack_from('<I',elf,28)[0];size,count=struct.unpack_from('<HH',elf,42)
    segs=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(count)]
    def read(a,n):
        s=next(s for s in segs if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4])
        return elf[s[1]+a-s[2]:s[1]+a-s[2]+n]
    def word(a):return struct.unpack('<I',read(a,4))[0]
    _,base,_=struct.unpack('<IHH',read(0x292ba0+5*8,8));index=base+3
    assert (word(0x292ca0+index*4),word(0x292de0+index*4))==(34,2)
    start,end=struct.unpack('<II',read(0x292a50+index*4,8))
    with (disc/'DATA/MODEL.MRG').open('rb') as f:f.seek(start);group=f.read(end-start)
    offsets=struct.unpack('<II',read(word(0x292e80+index*4),8))
    rows=[];arrays=[];angles=None
    for i,offset in enumerate(offsets):
        b=group[offset:(offsets[i+1] if i+1<2 else len(group))]
        h=struct.unpack_from('<28I',b);sk=Skeleton(b);motion=read_motions(b)[0]
        assert motion.frames==201 and len(sk.nodes)==2
        track=[motion.sample(0,1,f) for f in range(200)]
        assert all(v[0]==v[2]==0 for v in track)
        yaw=[v[1]&65535 for v in track]
        assert angles is None or yaw==angles
        angles=yaw
        recs=dotr_rh2.records(b);assert len(recs)==1
        r=recs[0];rgba=dotr_rh2.rgba_pixels(b,r,True,True,False)
        words=[]
        for rr,g,bb,a in zip(*[iter(rgba)]*4):
            assert a in (0,255)
            words.append(((a==255)<<15)|((rr*31+127)//255<<10)|((g*31+127)//255<<5)|((bb*31+127)//255))
        payload=twiddle(words,r.width,r.height);name=f'TROSE{i}.PVR'
        write_changed(out/'disc/ASSETS'/name,payload)
        rows.append(f'{{"/cd/ASSETS/{name}",{len(payload)}u,0x{zlib.crc32(payload):08x}u,{r.width},{r.height}}}')
        palette=sk.palette();p=h[12];stop=p+h[13];vertices=[];counts=[]
        while p<stop:
            if struct.unpack_from('<I',b,p)[0]==0:p+=4;continue
            tag,n,prim,regs,mat=struct.unpack_from('<5I',b,p)
            assert tag>>24==0x6c and prim==0x303e4000 and not regs&32768 and mat==4
            count=n&32767;assert count in (3,8);counts.append(count);q=p+24
            for k in range(count):
                u,v,one,nx,ny,nz,x,y,z=struct.unpack_from('<9h',b,q);q+=18
                xyz=transform(palette[1],(x,y,z));vertices.append((*xyz,u/4096,v/4096))
            p=(q+3)&~3
            if n&32768:p+=4
        assert counts==[3,3,8] and len(vertices)==14
        arrays.append('{'+','.join('{'+','.join(f'{v:.9e}f' for v in q)+'}' for q in vertices)+'}')
    header='''/* Retail title group 5/set 3; native vertices and authored Y-turn keys. */
#pragma once
#include <stdint.h>
typedef struct {const char *path;unsigned bytes,crc,width,height;} title_ornament_asset_t;
typedef struct {float x,y,z,u,v;} title_ornament_vertex_t;
'''
    header+='static const title_ornament_asset_t title_ornament_assets[2]={'+','.join(rows)+'};\n'
    header+='static const title_ornament_vertex_t title_ornament_vertices[2][14]={'+','.join(arrays)+'};\n'
    header+='static const uint16_t title_ornament_angles[200]={'+','.join(map(str,angles))+'};\n'
    write_changed(out/'generated/title_ornaments.h',header.encode())
    print('Title ornaments: 2 x 14 vertices, 200 authored Y keys, 32 KiB ARGB1555 VRAM')
if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path)
    a=p.parse_args();build(a.repo,a.disc,a.out)
