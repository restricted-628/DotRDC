"""Retain weighted local positions, normals, materials and signed UVs in Compact streams."""
import math
import struct

from monster_inventory import extent, words


def point(matrix, xyz):
    return tuple(sum(matrix[r][c]*xyz[c] for c in range(3))+matrix[r][3] for r in range(3))


def posed(palette, influences):
    total = sum(i[1] for i in influences)
    if total == 0:
        raise ValueError("zero total influence")
    result=[0.,0.,0.]
    for joint,weight,*values in influences:
        position=point(palette[joint], values[3:])
        for i in range(3):
            result[i] += position[i]*weight/total
    return result


def mesh(body,h,skeleton,textures):
    bind={address:t['index'] for t in textures for address in t['bindings']}
    opacity_by_index={t['index']: t['opaque'] for t in textures}
    rest=skeleton.palette()
    vertices, polygon, skins, corner_ids, groups=[],[],[],{},[]
    materials={}
    inherited_blends=[]
    reverse_subtract=[]
    for ix,section in [(6,2),(10,4)]:
        cmd=extent(body,h[ix],h[ix+1])
        if not cmd:
            continue
        refs=extent(body,h[ix+2],h[ix+3])
        at=words(cmd,4,1)[0]&0xfffffff if ix==6 else 0
        joints={}
        surface=material=address=None
        dst_factor=alpha_mode=None
        while at<len(cmd):
            tag,ref,_,vif=words(cmd,at,4)
            if tag==0x10000008:
                address=section<<28 | at+0x70
                surface=bind[address]
                regs={reg:value for value,reg in struct.iter_unpack('<QQ',extent(cmd,at+32,112))}
                clamp, tex1, alpha_mode = regs[8], regs[0x14], regs[0x42]
                if clamp not in (0,1,4,5) or tex1 not in (0,0x60):
                    raise ValueError("unsupported wrap or minification mode")
                clamp_axes = ((clamp & 1) << 1) | ((clamp >> 2) & 1)
                sampler = (8 | clamp_axes << 12, surface | int(tex1==0x60) << 14)
                dst_factor = 5 if alpha_mode==0x8000000044 else 1
                at+=144
                continue
            if tag==0x10000003:
                values=bytes(extent(cmd,at+16,48))
                if not all(math.isfinite(v) for v in struct.unpack('<12f',values)):
                    raise ValueError("nonfinite material")
                material=materials.setdefault(values,len(materials))
                at+=64
                continue
            if tag==0x10000000:
                at+=16
                continue
            if tag>>28!=3:
                raise ValueError("unhandled source tag")
            at+=16
            if vif:
                joint=(ref&0x0fffffff)//16
                if joint not in rest:
                    raise ValueError("unbound joint")
                joints[vif&1023]=joint
                continue
            if material is None:
                raise ValueError("missing material or texture")
            data=extent(refs,ref&0x0fffffff,(tag&65535)*16)
            offset=0
            while offset<len(data):
                if not words(data,offset,1)[0]:
                    offset+=4
                    continue
                _,flags,prim,regs=words(data,offset,4)
                weighted=bool(regs&32768)
                count=flags&32767
                textured=bool(prim & 0x80000)
                if textured and surface is None:
                    raise ValueError("textured strip lacks a sampler")
                # GIFtag PRIM.ABE controls blending independently of DMA section.
                blended = bool(prim & 0x200000)
                if blended and alpha_mode not in (None, 0x8000000042, 0x8000000044, 0x8000000048):
                    raise ValueError("unsupported translucent blend factors")
                flat=not (prim&0x40000)
                if not 3<=count<=256: raise ValueError("strip count")
                q=offset+(20 if weighted else 24)
                if not weighted: rigid=words(data,offset+16,1)[0]
                corners=bytearray()
                for _ in range(count):
                    if weighted:
                        u,v,n=struct.unpack('<hhH',extent(data,q,6));q+=6
                        skin=[]
                        for _ in range(n):
                            m,w,_,nx,ny,nz,x,y,z=struct.unpack('<HH7h',extent(data,q,18));q+=18
                            skin.append((joints[m],w,nx,ny,nz,x,y,z))
                    else:
                        u,v,_,nx,ny,nz,x,y,z=struct.unpack('<9h',extent(data,q,18));q+=18
                        skin=[(joints[rigid],4096,nx,ny,nz,x,y,z)]
                    key=(tuple(skin),material)
                    index=corner_ids.get(key)
                    if index is None:
                        index=len(vertices)
                        if index>65535: raise ValueError("Compact vertex index")
                        corner_ids[key]=index
                        vertices.append(posed(rest,skin))
                        skins.append((material,skin))
                    corners.extend(struct.pack('<H',index))
                    if textured:
                        corners.extend(struct.pack('<ff',u/4096.,v/4096.))
                offset=(q+3)&~3
                if flags&32768: offset+=4
                if offset>len(data): raise ValueError("strip span")
                opacity=struct.unpack_from('<f',list(materials)[material],28)[0]
                alpha=round(int(opacity)*255/128) if blended else 255
                color=alpha<<24|0xffffff
                packed_flags=0x90 | (0x20 if flat else 0) | (8 if blended or (textured and not opacity_by_index[surface]) else 0)
                if blended and alpha_mode==0x8000000042:
                    # (0 - Cs) * As + Cd. The additive contribution can only
                    # run on an inverted destination, then requires inversion.
                    reverse_subtract.append(len(groups))
                if blended and dst_factor is None:
                    # The alpha sorter emitted no sampler/ALPHA update for this
                    # draw. Prepare both observed scene bindings for selection.
                    inherited_blends.append((len(polygon),len(groups)))
                dst=dst_factor if dst_factor is not None else 5
                blend=(4<<3)|dst if blended else 1<<3
                polygon.extend((17|blend<<8,2,color&65535,color>>16))
                if textured:
                    polygon.extend(sampler)
                kind = 84 if textured else 64
                polygon.extend((kind|packed_flags<<8,2+len(corners)//2,1,count))
                polygon.extend(struct.unpack('<'+'H'*(len(corners)//2),corners))
                groups.append((surface if textured else None,material,section,count,weighted,address if textured else None, blended))
    vb=bytearray()
    for start in range(0,len(vertices),12000):
        block=vertices[start:start+12000]
        vb.extend(struct.pack('<II',34 | (1+3*len(block))<<16,start|len(block)<<16))
        for v in block: vb.extend(struct.pack('<3f',*v))
    vb.extend(struct.pack('<I',255));polygon.append(255)
    pb=struct.pack('<'+'H'*len(polygon),*polygon)
    binding=bytearray()
    for material,skin in skins:
        binding.extend(struct.pack('<HH',material,len(skin)))
        for influence in skin:
            binding.extend(struct.pack('<HH6h',*influence))
    return (bytes(vb),pb,bytes(binding),b''.join(materials)),vertices,skins,groups,inherited_blends,reverse_subtract
