#!/usr/bin/env python3
"""Prepare board placement from authored RH0 centres and source draw policy."""
from pathlib import Path
import hashlib,json,struct,sys,math
from practice_motion import Skeleton,read_motions
from build_pvr_assets import write_changed
from extract_data import ELF_SHA
repo,disc,out=map(Path,sys.argv[1:])
elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==ELF_SHA
ph=struct.unpack_from('<I',elf,28)[0];stride,count=struct.unpack_from('<HH',elf,42)
segs=[struct.unpack_from('<8I',elf,ph+i*stride) for i in range(count)]
def read(a,n):
 s=next(s for s in segs if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]);return elf[s[1]+a-s[2]:s[1]+a-s[2]+n]
assert struct.unpack('<4f',read(0x2915d0,16))==(0.,50.,0.,1.)
r=json.loads((out/'practice-provenance.json').read_text());rows=[];centers=[];center_ids={};frames=[];tracks=[]
for source in r['sources']:
 if source['name'].startswith('PRM'):
  with (disc/source['file']).open('rb') as f:f.seek(source['offset']);b=f.read(1<<20)
  assert hashlib.sha256(b[:source['bytes']]).hexdigest()==source['sha256']
  sk=Skeleton(b);assert len(sk.nodes)>1
  origin=[v/sk.factor for v in sk.nodes[1][5]]
  radius=struct.unpack_from('<f',b,sk.header[4]+0x3c)[0]
  assert math.isfinite(radius) and radius>0
  scale=min(1.,max(.3,40./radius))
  motion=read_motions(b)[0];start=len(frames)
  for frame in range(1,motion.frames):
   coords=[];sk.palette(motion,frame,coords)
   # RhModel records DFS coordinate index1 before per-joint skin scaling.
   raw=struct.pack('<3f',*(coords[1][i][3] for i in range(3)))
   if raw not in center_ids:
    center_ids[raw]=len(centers);centers.append(struct.unpack('<3f',raw))
   frames.append(center_ids[raw])
  tracks.append((start,motion.frames-1))
 else:origin=[0.,0.,0.];radius=0.;scale=1.;tracks.append((0,0))
 rows.append(dict(name=source['name'],origin=origin,radius=radius,scale=scale))
assert len(rows)==len(r['models'])
def fl(x):return format(x,'.9g')+('f' if '.' in format(x,'.9g') or 'e' in format(x,'.9g') else '.0f')
h='#pragma once\ntypedef struct {float origin[3],scale,radius;} practice_placement_asset_t;\n'
h+='static const practice_placement_asset_t practice_placements[]={'+','.join('{{'+','.join(map(fl,v['origin']))+'},'+fl(v['scale'])+','+fl(v['radius'])+'}' for v in rows)+'};\n'
assert len(frames)<65536 and len(centers)<65536
h+='static const unsigned short practice_camera_tracks[][2]={'+','.join('{%d,%d}'%v for v in tracks)+'};\n'
h+='static const unsigned short practice_camera_indices[]={'+','.join(map(str,frames))+'};\n'
h+='static const float practice_camera_centers[][3]={'+','.join('{'+','.join(map(fl,v))+'}' for v in centers)+'};\n'
write_changed(out/'generated/practice_placement_assets.h',h.encode())
write_changed(out/'model-placement-provenance.json',(json.dumps(dict(elf_sha256=ELF_SHA,root_y=50,ground_bias=5,policy='SzModel_DrawWithFunc_Pipe with deform ratio32: offset=(0,origin.y,0), scale=clamp(40/radius,.3,1), translate(-origin); model root is tile centre at source y50',source_sha256={p:hashlib.sha256((repo/p).read_bytes()).hexdigest() for p in ['src/battle/szmodel.c','src/duel/szduel_main.c','src/duel/szduel_unit.c']},models=rows,camera=dict(node=1,frames=len(frames),unique_centers=len(centers),bytes=len(frames)*2+len(centers)*12+len(tracks)*4,tracks=tracks,policy='idle motion frames 1..count-1; DFS coordinate before joint scale; raw RH0 radius')),indent=2)+'\n').encode())
print(f'MODEL PLACEMENT PREPARED models={len(rows)} authored_centre=1 radius_scale=1 root_y=50 GPU=0')
print(f'CAMERA TRACKS frames={len(frames)} unique_centers={len(centers)} bytes={len(frames)*2+len(centers)*12+len(tracks)*4} runtime_skeleton_walk=0')
