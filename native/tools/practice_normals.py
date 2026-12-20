"""Prepare native normal transforms/material groups beside the idle palettes.

Normals keep their source signed fixed-point values and skin weights. Inverse
transpose matrices are prepared offline, including nonuniform bone scales;
the target only applies/normalizes them and shades bounded material batches.
"""
import math,struct,zlib
from practice_motion import Skeleton,read_motions

def normal_matrix(m):
    a,b,c=m[0][:3];d,e,f=m[1][:3];g,h,i=m[2][:3]
    cof=((e*i-f*h,f*g-d*i,d*h-e*g),
         (c*h-b*i,a*i-c*g,b*g-a*h),
         (b*f-c*e,c*d-a*f,a*e-b*d))
    det=a*cof[0][0]+b*cof[0][1]+c*cof[0][2]
    assert math.isfinite(det)
    # A collapsed bone has no inverse. Cofactors still carry its surviving
    # transformed surface normals. Use zero for a fully collapsed surface.
    if abs(det)<=1e-20:
        det=max(abs(value) for row in cof for value in row) or 1.
    return [[cof[r][c]/det if r<3 and c<3 else float(r==c)
             for c in range(4)] for r in range(4)]

def write_normals(blob,influences,normals,materials,animation,path):
    assert len(influences)==len(normals)==len(materials)==animation['vertices']
    skeleton=Skeleton(blob);motion=read_motions(blob)[0]
    joints=sorted({e[0] for vertex in influences for e in vertex})
    normal_groups=[[] for _ in joints]
    unique=[];groups=[]
    for vertex,(bindings,values,material) in enumerate(zip(influences,normals,materials)):
        assert len(bindings)==len(values)
        for binding,normal in zip(bindings,values):
            assert binding[0]==normal[0]
            normal_groups[joints.index(binding[0])].append(struct.pack('<4h',*normal[1],0))
        key=struct.pack('<6f',*material)
        if key not in unique:unique.append(key);groups.append([])
        groups[unique.index(key)].append(vertex)
    assert sum(map(len,normal_groups))==animation['influences']
    material_offset=64;group_offset=material_offset+24*len(unique)
    ids_offset=group_offset+8*len(unique)
    normal_offset=(ids_offset+2*len(influences)+31)&~31
    palette_offset=(normal_offset+8*animation['influences']+31)&~31
    h=[0x324c4d4e,len(influences),animation['influences'],len(joints),motion.frames-1,len(unique),
       material_offset,group_offset,ids_offset,normal_offset,palette_offset,animation['crc'],0,0,0,0]
    payload=bytearray(struct.pack('<16I',*h))+b''.join(unique)
    first=0
    for ids in groups:payload+=struct.pack('<2I',first,len(ids));first+=len(ids)
    for ids in groups:payload+=struct.pack('<'+'H'*len(ids),*ids)
    payload+=bytes(normal_offset-len(payload))
    payload+=b''.join(b''.join(g) for g in normal_groups)
    payload+=bytes(palette_offset-len(payload))
    for frame in range(1,motion.frames):
        palette=skeleton.palette(motion,frame)
        for joint in joints:
            matrix=normal_matrix(palette[joint])
            payload+=struct.pack('<16f',*(matrix[r][c] for c in range(4) for r in range(4)))
    path.write_bytes(payload)
    return dict(path='/cd/ASSETS/'+path.name,bytes=len(payload),crc=zlib.crc32(payload),
                vertices=len(influences),materials=len(unique),frames=motion.frames-1)
