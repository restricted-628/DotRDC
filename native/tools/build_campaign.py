#!/usr/bin/env python3
"""Convert the admitted RH0 static strips/rest pose into native PVR resources.
Follows RhModel_BindAddress, lRhModel_SetupNoMotionRecursive,
lRhModelCpu_TraceStaticBlock and lRhModelCpu_CalcIndepPoint.
Unknown packets/poses fail closed; no scan for plausible vertex arrays.
"""
import argparse,hashlib,json,struct,math
from pathlib import Path
from build_pvr_assets import dotr_rh2,twiddle,spread,write_changed
from inspect_campaign import inspect

def build(repo,disc,out):
    report=inspect(repo,disc); group=report['models']
    with (disc/'DATA/MODEL.MRG').open('rb') as f:
        f.seek(group['source_offset']); merge=f.read(group['bytes'])
    textures=[]; batches=[]; vertices=[]; models=[]; manifest=[]
    model_palette=[]; palette_indices={}; texture_keys={}; texture_sources=[]; materials=[]
    def texture(raw,rec,name):
        assert struct.unpack_from("<I",raw,rec.offset+0x50)[0]==0x20013
        rgba=dotr_rh2.rgba_pixels(raw,rec,True,True,False)
        colors=[(a<<24)|(r<<16)|(g<<8)|b for r,g,b,a in zip(*[iter(rgba)]*4)]
        for color in colors:
            if color not in palette_indices:
                assert len(model_palette)<256,'Model colors exceed shared PAL8 bank'
                palette_indices[color]=len(model_palette);model_palette.append(color)
        side=min(rec.width,rec.height);payload=bytearray(rec.width*rec.height)
        for y in range(rec.height):
            for x in range(rec.width):
                block=x//side if rec.width>=rec.height else y//side
                payload[block*side*side|spread(y%side)|(spread(x%side)<<1)]=palette_indices[colors[y*rec.width+x]]
        key=(rec.width,rec.height,bytes(payload))
        index=texture_keys.get(key)
        if index is None:
            index=len(textures);texture_keys[key]=index
            write_changed(out/'disc/ASSETS'/f'{name}.PVR',payload)
            crc=__import__('zlib').crc32(payload)
            textures.append(f'{{"/cd/ASSETS/{name}.PVR",{len(payload)}u,0x{crc:08x}u,{rec.width},{rec.height}}}')
            manifest.append(dict(name=name,format='PAL8',palette_bank=0,width=rec.width,height=rec.height,bytes=len(payload),crc32=f'{crc:08x}'))
        texture_sources.append(dict(name=name,asset=index,source_offset=rec.offset))
        return index
    for record in group['records']:
        b=merge[record['offset']:record['offset']+record['resource_bytes']]
        h=struct.unpack_from('<28I',b); slot=record['slot']
        # Nodes in this scene have no rest-pose rotation. Preserve accumulated
        # scale and translated roots; reject other scene formats until admitted.
        matrices={}
        def node(offset,scale=(1,1,1),translation=(0,0,0),visited=None):
            if visited is None: visited=set()
            assert offset not in visited; visited.add(offset)
            s0,s1,s2,flags,mat,rx,ry,rz,child,tx,ty,tz,nxt=struct.unpack_from('<3fHH3fI3fI',b,h[4]+offset)
            assert flags&2 or (rx,ry,rz)==(0,0,0)
            tr=translation if flags&1 else tuple(translation[i]+v*scale[i] for i,v in enumerate((tx,ty,tz)))
            sc=scale if flags&4 else tuple(scale[i]*v for i,v in enumerate((s0,s1,s2)))
            if mat: matrices[mat*4]=(sc,tr)
            if child: node(child&0xfffffff,sc,tr,visited)
            if nxt: node(nxt&0xfffffff,scale,translation,visited)
        node(0)
        texbase=h[14]; nt,bindings=struct.unpack_from('<II',b,texbase); textures_by_bind={}
        recs={r.offset:r for r in dotr_rh2.records(b)}
        for i in range(nt):
            off=struct.unpack_from('<I',b,texbase+16+i*16)[0];assert off in recs
            tex=texture(b,recs[off],f'M{slot}T{i}')
            n,ptr=struct.unpack_from('<II',b,texbase+bindings+i*8)
            for j in range(n):
                bind=struct.unpack_from('<I',b,texbase+ptr+j*4)[0];assert bind>>28==2
                textures_by_bind[bind&0xfffffff]=tex
        current_tex=None;current_material=None;start_batch=len(batches);start_vertex=len(vertices)
        pos=h[6]+(struct.unpack_from('<I',b,h[6]+4)[0]&0xfffffff)
        end=h[6]+h[7]
        while pos<end:
            tag,ref,vif0,vif1=struct.unpack_from('<4I',b,pos)
            if tag==0x10000008:
                current_tex=textures_by_bind[pos-h[6]+0x70];pos+=0x90
            elif tag==0x10000003:
                material=struct.unpack_from('<12f',b,pos+16)
                assert all(math.isfinite(v) and v>=0 for v in material)
                if material not in materials: materials.append(material)
                current_material=materials.index(material);pos+=0x40
            elif tag==0x10000000: pos+=0x10
            elif tag>>28==3:
                if vif1==0:
                    assert ref>>28==3 and current_tex is not None and current_material is not None
                    p=h[8]+(ref&0xfffffff);stop=p+(tag&0xffff)*16
                    assert h[8]<=p<stop<=h[8]+h[9]
                    while p<stop:
                        if struct.unpack_from('<I',b,p)[0]==0: p+=4;continue
                        a,n,prim,regs,mat=struct.unpack_from('<5I',b,p)
                        assert a>>24==0x6c and regs&0x8000==0,(slot,hex(p),'shared strip')
                        count=n&0x7fff;assert 3<=count<=256 and mat in matrices
                        sc,tr=matrices[mat]; first=len(vertices)
                        # Uniform positive rest scales preserve unit normal directions.
                        assert sc[0]>0 and max(sc)-min(sc)<1e-7
                        q=p+24
                        for k in range(count):
                            u,v,one,nx,ny,nz,x,y,z=struct.unpack_from('<9h',b,q);q+=18
                            vertices.append((*[v*sc[i]+tr[i] for i,v in enumerate((x,y,z))],nx/32768,ny/32768,nz/32768,u/4096,v/4096))
                        batches.append((first,count,current_tex,slot,current_material))
                        p=(q+3)&~3
                        if n&0x8000:p+=4
                    assert p==stop,(slot,p,stop)
                else:
                    assert vif1>>24==0x6c and ref>>28==2
                pos+=16
            else: raise ValueError((slot,hex(pos),hex(tag)))
        assert pos==end
        positions=vertices[start_vertex:]
        # Expand past float32 serialization and camera arithmetic at plane edges.
        bounds=[tuple(fn(v[i] for v in positions)+pad for i in range(3)) for fn,pad in ((min,-0.01),(max,0.01))]
        models.append(dict(slot=slot,first_strip=start_batch,first_vertex=start_vertex,strips=len(batches)-start_batch,vertices=len(vertices)-start_vertex,minimum=bounds[0],maximum=bounds[1],matrices=matrices))
    raw=(disc/'DATA/TEXEVE.MRG').read_bytes();recs=dotr_rh2.records(raw)
    rec=recs[25]
    assert struct.unpack_from('<I',raw,rec.offset+0x50)[0]==0x13
    indices=dotr_rh2.unswizzle_psmt8_pages(dotr_rh2.read_pixels(raw,rec),rec.width,rec.height)
    palette=[]
    for i in range(256):
        pos=rec.offset+rec.palette_offset+dotr_rh2.palette_index_csm1(i)*4
        r,g,b,a=raw[pos:pos+4]
        assert r==g==b==128 and a<=128
        # C400 modulates the constant 128 RGB by its 0..255 vertex intensity.
        palette.append((a*255//128<<24)|0xffffff)
    packed=bytearray(8192)
    for y in range(64):
        for x in range(128): packed[spread(y)|(spread(x%64)<<1)|(x//64)*4096]=indices[y*128+x]
    write_changed(out/'disc/ASSETS/C400.PVR',packed)
    crc=__import__('zlib').crc32(packed); effect_tex=len(textures)
    textures.append(f'{{"/cd/ASSETS/C400.PVR",8192u,0x{crc:08x}u,128,64}}')
    manifest.append(dict(name='C400',format='PAL8',palette_bank=3,bytes=8192,crc32=f'{crc:08x}',width=128,height=64))
    expanded=b''.join(struct.pack('<8f',*v) for v in vertices)
    # Deduplicate exact serialized vertices, preserving UV/normal seams and
    # strip order. No geometric welding, quantization, or winding changes.
    unique=[];lookup={};corner_indices=[]
    for at in range(0,len(expanded),32):
        vertex=expanded[at:at+32]
        if vertex not in lookup:lookup[vertex]=len(unique);unique.append(vertex)
        corner_indices.append(lookup[vertex])
    assert len(unique)<=65536
    payload=b''.join(unique)+struct.pack('<'+'H'*len(corner_indices),*corner_indices)
    write_changed(out/'disc/ASSETS/STONE.BIN',payload)
    crc=__import__('zlib').crc32(payload)
    assert all(first<=65535 and count<=65535 and max(texture,slot,material)<=255 for first,count,texture,slot,material in batches)
    header='''#pragma once
#include <stdint.h>
typedef struct {const char *path;unsigned bytes,crc,width,height;} campaign_asset_t;
typedef struct {uint16_t first,count;uint8_t texture,slot,material;} campaign_strip_t;
_Static_assert(sizeof(campaign_strip_t)==8,"compact strip metadata must remain naturally aligned");
typedef struct {unsigned first,count;float minimum[3],maximum[3];} campaign_model_t;
typedef struct {float ambient[3],diffuse[3],alpha;} campaign_material_t;
'''
    header+=f'#define CAMPAIGN_TEXTURE_COUNT {len(textures)}\n#define C400_TEXTURE_INDEX {effect_tex}\n#define CAMPAIGN_VERTEX_COUNT {len(vertices)}\n#define CAMPAIGN_VERTEX_CRC 0x{crc:08x}u\n'
    header+=f'#define CAMPAIGN_UNIQUE_VERTEX_COUNT {len(unique)}\n#define CAMPAIGN_GEOMETRY_BYTES {len(payload)}\n'
    header+='static const uint32_t c400_palette[256] = {'+','.join(f'0x{v:08x}u' for v in palette)+'};\n'
    header+='static const uint32_t campaign_palette[256] = {'+','.join(f'0x{v:08x}u' for v in model_palette)+'};\n'
    header+=f'#define CAMPAIGN_MODEL_COUNT {len(models)}\n#define CAMPAIGN_MATERIAL_COUNT {len(materials)}\n'
    def floats(values): return ','.join(f'{float(v):.9e}f' for v in values)
    header+='static const campaign_model_t campaign_models[] = {'+','.join('{'+str(m['first_strip'])+','+str(m['strips'])+',{'+floats(m['minimum'])+'},{'+floats(m['maximum'])+'}}' for m in models)+'};\n'
    header+='static const campaign_material_t campaign_materials[] = {'+','.join('{{'+floats(m[:3])+'},{'+floats(m[4:7])+'},'+floats([m[7]])+'}' for m in materials)+'};\n'
    header+='static const campaign_asset_t campaign_assets[] = {'+','.join(textures)+'};\n'
    header+='static const campaign_strip_t campaign_strips[] = {'+','.join('{'+','.join(map(str,b))+'}' for b in batches)+'};\n'
    header+=f'#define CAMPAIGN_STRIP_COUNT {len(batches)}\n'
    write_changed(out/'generated/campaign_assets.h',header.encode())
    report.update(converted_models=models,textures=manifest,texture_sources=texture_sources,model_palette_colors=len(model_palette),materials=materials,geometry_bytes=len(payload),vertices=len(vertices),strips=len(batches),effect_texture=effect_tex)
    report['indexed_geometry']=dict(format='exact-f32x8-u16-v1',unique_vertices=len(unique),expanded_bytes=len(expanded),expanded_sha256=hashlib.sha256(expanded).hexdigest(),index_bytes=len(corner_indices)*2,projection_cache_bytes=len(unique)*16)
    report['texture_bytes']=sum(t['bytes'] for t in manifest)
    report['lighting']='Optional native prepared ambient/directional candidate; default off. PS2 gain above unity clamps on PVR; VU1 parity remains open.'
    report['source_files']={name:hashlib.sha256((repo/name).read_bytes()).hexdigest() for name in (
        'src/campaign/tkcamp.c','src/campaign/taku_camp.c','src/campaign/taku_camp_act.c',
        'src/render/rhmodel.c','src/render/rhmodelcpu.c','src/game/szview.c','src/render/rhgeomex.c','src/render/rhvu1mac.c')}
    report['execution']='Native SH-4 scene 10020 and 10040 camera/stone preview; C400 compiled into resident ELF'
    report['pending']=['C401-C404 effects and subsequent dialogue/events',
                       'Retail material and directional lighting parity',
                       'DCo packaging and overlay loader integration',
                       'Retail hardware execution and performance measurements']
    report['limitations']=['Static RH0 rest poses only; unknown packets or rotations rejected',
                          'C400 uses native deterministic RNG instead of retail global RNG',
                          'C400 retirement follows zoomMove==2: 64-update hold and fade through 160; camera and effects share the native 30 Hz scene clock',
                          'Bilinear PVR textures; model rendering currently uses white vertex modulation',
                          '10040 stops before dialogue; C401 is not silently substituted']
    write_changed(out/'campaign-provenance.json',(json.dumps(report,indent=2)+'\n').encode())
    print('Campaign:',len(vertices),'vertices,',len(batches),'strips,',len(textures),'textures')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path);a=p.parse_args();build(a.repo,a.disc,a.out)
