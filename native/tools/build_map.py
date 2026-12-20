#!/usr/bin/env python3
"""Prepare the map terrain and location rest poses from RH0 set3/2.
Opaque and translucent packet sections are decoded separately. Unknown node
rotations, shared vertices and packet types fail closed.
"""
import argparse, hashlib, json, struct, math, zlib
from pathlib import Path
from build_pvr_assets import dotr_rh2, spread, twiddle, write_changed
from inspect_campaign import inspect
from build_opening import SOURCE_PINS, TEXEVE_SHA
from practice_motion import Motion, Skeleton

def build(repo,disc,out):
    for name,digest in SOURCE_PINS.items():
        assert hashlib.sha256((repo/name).read_bytes()).hexdigest()==digest
    report=inspect(repo,disc,2);group=report['models']
    elf=(repo/'assets/SLUS_205.15').read_bytes()
    ph=struct.unpack_from('<I',elf,28)[0];size,n=struct.unpack_from('<HH',elf,42)
    segments=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(n)]
    def read(a,n):
        seg=next(s for s in segments if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4])
        return elf[seg[1]+a-seg[2]:seg[1]+a-seg[2]+n]
    places=[]
    for i in range(22):
        b=read(0x298ba0+i*52,52)
        places.append(dict(position=struct.unpack_from('<3f',b),models=[34+v for v in struct.unpack_from('<2h',b,16)]))
    # Taku_Camp_3D_SHIP selects 27+34 for Lancaster and 30+34 for Mako.
    # Model 62 is the red-rose route pole, and 63 is the white-rose pole.
    admitted=set(range(34,42))|{s for p in places for s in p['models']}|{61,62,63,64}
    water_slots=(40,41)
    with (disc/'DATA/MODEL.MRG').open('rb') as f:f.seek(group['source_offset']);merge=f.read(group['bytes'])
    textures=[];batches=[];vertices=[];models=[];sources=[];materials=[]
    palettes=[[],[],[]];banks=[0,1,3];texture_keys={}
    water_motion=[]
    water_blue_asset=None
    def texture(raw,rec,slot,number):
        nonlocal water_blue_asset
        assert struct.unpack_from('<I',raw,rec.offset+0x50)[0] in (0x13,0x20013)
        rgba=dotr_rh2.rgba_pixels(raw,rec,True,True,False)
        colors=[(a<<24)|(r<<16)|(g<<8)|b for r,g,b,a in zip(*[iter(rgba)]*4)]
        water=slot in water_slots
        key=(rec.width,rec.height,rgba,water);index=texture_keys.get(key)
        if index is None:
            unique=list(dict.fromkeys(colors));assert len(unique)<=256
            candidates=[(len(set(unique)-set(p)),i) for i,p in enumerate(palettes) if len(set(unique)|set(p))<=256]
            w,h=rec.width,rec.height;side=min(w,h)
            if water:
                assert water_blue_asset is None
                assert all(c>>24==255 for c in unique)
                def rgb5(r,g,b):
                    return 0x8000|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255)
                gold=[];blue=[]
                for r,g,b in ((c>>16&255,c>>8&255,c&255) for c in colors):
                    light=(54*r+183*g+19*b+128)//256
                    gold.append(rgb5(r,g,b))
                    blue.append(rgb5(light*56//100,light*92//100,min(255,light*120//100)))
                payload=twiddle(gold,w,h);fmt=1;bank=0
                blue_payload=twiddle(blue,w,h)
                write_changed(out/'disc/ASSETS/MAPWATER.PVR',blue_payload)
                water_blue_asset=dict(index=len(textures),name='MAPWATER',width=w,height=h,bytes=len(blue_payload),crc=zlib.crc32(blue_payload),bank=0,format=1)
            elif candidates:
                _,bank=min(candidates);palette=palettes[bank];bank=banks[bank]
                for c in unique:
                    if c not in palette:palette.append(c)
                assert len(palette)<=256
                lookup={c:i for i,c in enumerate(palette)};payload=bytearray(w*h);fmt=0
                for y in range(h):
                    for x in range(w):
                        block=x//side if w>=h else y//side
                        payload[block*side*side|spread(y%side)|(spread(x%side)<<1)]=lookup[colors[y*w+x]]
            else:
                # The small location models use exact RGB5/A1 source colors.
                # Leave palette banks to terrain; never silently quantize.
                words=[]
                for r,g,b,a in zip(*[iter(rgba)]*4):
                    rr,gg,bb=[(c*31+127)//255 for c in (r,g,b)]
                    assert (rr*255//31,gg*255//31,bb*255//31)==(r,g,b) and a in (0,255),(slot,number,r,g,b,a)
                    words.append(((a==255)<<15)|(rr<<10)|(gg<<5)|bb)
                payload=twiddle(words,w,h);fmt=1;bank=0
            index=len(textures);texture_keys[key]=index;name=f'MAP{index:02d}'
            assert len(payload)%2048==0
            write_changed(out/'disc/ASSETS'/(name+'.PVR'),payload)
            textures.append(dict(name=name,width=w,height=h,bytes=len(payload),crc=zlib.crc32(payload),bank=bank,format=fmt))
        sources.append(dict(slot=slot,offset=rec.offset,asset=index));return index
    for record in group['records']:
        if record['slot'] not in admitted:continue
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
        if slot in water_slots:
            start=record['offset']+h[3]
            size=struct.unpack_from('<I',merge,start+4)[0]
            motion=Motion(merge[start:start+size])
            sk=Skeleton(b);assert len(matrices)==1
            rest=sk.palette()[1]
            axis=0 if slot==40 else 2
            offsets=[]
            # Retail model motion wraps from the final sample back to frame 1.
            for frame in range(1,motion.frames):
                pose=sk.palette(motion,frame)[1]
                assert all(pose[i][j]==rest[i][j] for i in range(4) for j in range(4)
                           if (i,j)!=(axis,3))
                offsets.append(pose[axis][3]-rest[axis][3])
            water_motion.append(offsets)
        texbase=h[14]; nt,bindings=struct.unpack_from('<II',b,texbase); textures_by_bind={}
        recs={r.offset:r for r in dotr_rh2.records(b)}
        for i in range(nt):
            off=struct.unpack_from('<I',b,texbase+16+i*16)[0];assert off in recs
            tex=texture(b,recs[off],slot,i)
            n,ptr=struct.unpack_from('<II',b,texbase+bindings+i*8)
            for j in range(n):
                bind=struct.unpack_from('<I',b,texbase+ptr+j*4)[0];assert bind>>28 in (2,4)
                textures_by_bind[bind]=tex
        start_batch=len(batches);start_vertex=len(vertices)
        for packet,section in [(6,2),(10,4)]:
            current_tex=None;current_material=None
            pos=h[packet]+((struct.unpack_from('<I',b,h[packet]+4)[0]&0xfffffff) if packet==6 else 0)
            end=h[packet]+h[packet+1]
            while pos<end:
                tag,ref,vif0,vif1=struct.unpack_from('<4I',b,pos)
                if tag==0x10000008:
                    current_tex=textures_by_bind[(section<<28)|(pos-h[packet]+0x70)];pos+=0x90
                elif tag==0x10000003:
                    material=struct.unpack_from('<12f',b,pos+16)
                    assert all(math.isfinite(v) and v>=0 for v in material)
                    if material not in materials: materials.append(material)
                    current_material=materials.index(material);pos+=0x40
                elif tag==0x10000000: pos+=0x10
                elif tag>>28==3:
                    if vif1==0:
                        untextured=slot==41 and section==2
                        assert ref>>28==section+1 and (current_tex is not None or untextured) and current_material is not None
                        p=h[packet+2]+(ref&0xfffffff);stop=p+(tag&0xffff)*16
                        assert h[packet+2]<=p<stop<=h[packet+2]+h[packet+3]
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
                            batches.append((first,count,255 if untextured else current_tex,slot,current_material,section==4))
                            p=(q+3)&~3
                            if n&0x8000:p+=4
                        assert p==stop,(slot,p,stop)
                    else:
                        assert vif1>>24==0x6c and ref>>28==section
                    pos+=16
                else: raise ValueError((slot,hex(pos),hex(tag)))
            assert pos==end
        positions=vertices[start_vertex:]
        # Expand past float32 serialization and camera arithmetic at plane edges.
        bounds=[tuple(fn(v[i] for v in positions)+pad for i in range(3)) for fn,pad in ((min,-0.01),(max,0.01))]
        models.append(dict(slot=slot,first_strip=start_batch,first_vertex=start_vertex,strips=len(batches)-start_batch,vertices=len(vertices)-start_vertex,minimum=bounds[0],maximum=bounds[1],matrices=matrices))
    payload=b''.join(struct.pack('<8f',*v) for v in vertices)
    write_changed(out/'disc/ASSETS/MAP.BIN',payload)
    def floats(v):return ','.join(f'{float(x):.9e}f' for x in v)
    header='#pragma once\n#include <stdint.h>\n'
    header+='typedef struct {const char *path;unsigned bytes,crc,width,height,bank,format;} map_asset_t;\n'
    header+='typedef struct {uint32_t first;uint16_t count;uint8_t texture,slot,material,alpha;} map_strip_t;\n'
    header+='typedef struct {unsigned slot,first,count;float minimum[3],maximum[3];} map_model_t;\n'
    header+=f'#define MAP_VERTEX_COUNT {len(vertices)}\n#define MAP_VERTEX_CRC {zlib.crc32(payload)}u\n#define MAP_TEXTURE_COUNT {len(textures)}\n#define MAP_MODEL_COUNT {len(models)}\n#define MAP_STRIP_COUNT {len(batches)}\n'
    header+='static const map_asset_t map_assets[] = {'+','.join('{"/cd/ASSETS/'+a['name']+'.PVR",'+','.join(str(a[k])+'u' for k in ['bytes','crc','width','height','bank','format'])+'}' for a in textures)+'};\n'
    header+='static const map_strip_t map_strips[] = {'+','.join('{'+','.join(str(int(x)) for x in b)+'}' for b in batches)+'};\n'
    header+='static const map_model_t map_models[] = {'+','.join('{'+f"{m['slot']},{m['first_strip']},{m['strips']},"+'{'+floats(m['minimum'])+'},{'+floats(m['maximum'])+'}}' for m in models)+'};\n'
    header+='static const uint32_t map_palettes[3][256] = {'+','.join('{'+','.join(f'{x}u' for x in p+[0]*(256-len(p)))+'}' for p in palettes)+'};\n'
    a=water_blue_asset
    header+=f'#define MAP_WATER_TEXTURE {a["index"]}u\n'
    header+='static const map_asset_t map_water_blue = {"/cd/ASSETS/MAPWATER.PVR",'+','.join(str(a[k])+'u' for k in ['bytes','crc','width','height','bank','format'])+'};\n'
    for name,frames in zip(('x','z'),water_motion):
        header+=f'static const float map_water_{name}[] = {{'+floats(frames)+'};\n'
    # Taku_Camp_2D selects TEXEVE entries 0 and 1 for the two adjoining
    # 640x448 pictures. Split each along X and pad for PVR texture sizes.
    eve=(disc/'DATA/TEXEVE.MRG').read_bytes()
    assert hashlib.sha256(eve).hexdigest()==TEXEVE_SHA
    brest_tiles=[]
    for picture,rec in enumerate(dotr_rh2.records(eve)[:2]):
        assert (rec.width,rec.height)==(640,448)
        rgba=dotr_rh2.rgba_pixels(eve,rec,True,True,False)
        pixels=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(rgba)]*4)]
        for tile,(x,w) in enumerate(((0,512),(512,128))):
            raster=[c for y in range(448) for c in pixels[y*640+x:y*640+x+w]]
            raster.extend([0]*(w*64))
            data=twiddle(raster,w,512)
            name=f'BREST{picture}{tile}.PVR'
            write_changed(out/'disc/ASSETS'/name,data)
            brest_tiles.append(f'{{"/cd/ASSETS/{name}",{len(data)}u,{zlib.crc32(data)}u,{w},512,0,1}}')
    header+='#define MAP_BREST_TEXTURE_COUNT 4\nstatic const map_asset_t map_brest_assets[] = {'+','.join(brest_tiles)+'};\n'
    # Taku_Camp_2D's TEXEVE indices for the Lancastrian story pictures.
    story_pictures={11122:(3,2),11142:(5,4),11144:(6,7),11146:(8,),11182:(10,12,9,11)}
    records=dotr_rh2.records(eve)
    art_tiles=[]
    picture_rows=[]
    for scene,pictures in story_pictures.items():
        start=len(art_tiles)
        for picture,entry in enumerate(pictures):
            rec=records[entry]
            rgba=dotr_rh2.rgba_pixels(eve,rec,True,True,False)
            pixels=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255)
                    for r,g,b,a in zip(*[iter(rgba)]*4)]
            h=1<<(rec.height-1).bit_length()
            for x in range(0,rec.width,512):
                w=min(512,rec.width-x)
                raster=[c for y in range(rec.height) for c in pixels[y*rec.width+x:y*rec.width+x+w]]
                raster.extend([0]*(w*(h-rec.height)))
                data=twiddle(raster,w,h)
                name=f'ST{entry:02d}_{x//512}.PVR'
                write_changed(out/'disc/ASSETS'/name,data)
                art_tiles.append(f'{{{{"/cd/ASSETS/{name}",{len(data)}u,{zlib.crc32(data)}u,{w},{h},0,1}},'
                                 f'{picture},{x},{rec.width},{rec.height}}}')
        picture_rows.append((scene,start,len(art_tiles)-start))
    header+='typedef struct {map_asset_t asset;unsigned picture,x,width,height;} map_story_tile_t;\n'
    header+='static const map_story_tile_t map_story_tiles[] = {'+','.join(art_tiles)+'};\n'
    header+='static const unsigned map_story_pictures[][3] = {'+','.join(
        '{'+','.join(map(str,row))+'}' for row in picture_rows)+'};\n'
    header+=f'#define MAP_STORY_MAX_TILES {max(row[2] for row in picture_rows)}\n'
    # Taku_Camp_System_Icon and Taku_Camp_2D use campaignSprites, with
    # textures 0/1 backed by TEXSYS records 7/6. Skip the PS2 memory card.
    system=(disc/'DATA/TEXSYS.MRG').read_bytes()
    assert hashlib.sha256(system).hexdigest()=='fc57de04e2597461c769d56cd7562bcefd28880a4bbccc6e14f923464fdea836'
    records=dotr_rh2.records(system)
    ui=[]
    for index in (7,6):
        rec=records[index]
        assert (rec.width,rec.height)==(256,256)
        ui.append(dotr_rh2.rgba_pixels(system,rec,True,True,False))
    panel_assets=[]
    for index,rgba in enumerate(ui):
        pixels=[((a*15+127)//255<<12)|((r*15+127)//255<<8)|((g*15+127)//255<<4)|((b*15+127)//255)
                for r,g,b,a in zip(*[iter(rgba)]*4)]
        panel_data=twiddle(pixels,256,256)
        path=f'MAPUI{index}.PVR'
        write_changed(out/'disc/ASSETS'/path,panel_data)
        panel_assets.append(f'{{"/cd/ASSETS/{path}",{len(panel_data)}u,{zlib.crc32(panel_data)}u,256,256,0,0}}')
    header+='static const map_asset_t map_panel_assets[] = {'+','.join(panel_assets)+'};\n'
    cost_item=struct.unpack('<19h',read(0x298320,38))
    header+='static const int16_t map_cost_item[] = {'+','.join(map(str,(*cost_item[:4],cost_item[18])))+'};\n'
    for name,address,count,window in (
        ('map_player_windows',0x297b20,3,True),('map_player_rose_track',0x297bc0,1,True),
        ('map_player_badges',0x2980d0,2,False),('map_player_decks',0x297e20,3,False),
        ('map_player_fields',0x298170,4,False),('map_player_roses',0x298210,2,False),
        ('map_player_ranks',0x297be0,4,False),('map_player_rank_stars',0x297c80,3,False),
    ):
        spacing,fmt=(10,'<5h') if window else (38,'<19h')
        rows=[]
        for i in range(count):
            row=struct.unpack(fmt,read(address+i*spacing,spacing))
            rows.append(row if window else (*row[:4],row[18]))
        header+=f'static const int16_t {name}[][5] = {{'+','.join(
            '{'+','.join(map(str,row))+'}' for row in rows)+'};\n'
    hud=[]
    for i in range(4):
        obj=struct.unpack('<19h',read(0x298260+i*38,38))
        assert obj[2]-obj[0]==obj[3]-obj[1]==32 and obj[18]==47+i
        hud.append(obj[:2])
    idle_hand,pointing_hand=[struct.unpack('<19h',read(a,38))[18] for a in (0x2964a0,0x2964c6)]
    pixels=[0]*(256*32)
    for tile,sprite in enumerate((47,49,50,idle_hand,pointing_hand)):
        u,v,w,h,*_,tex,_=struct.unpack('<10h',read(0x2950a0+sprite*20,20))
        assert 0<w<=32 and 0<h<=32 and tex in (0,1)
        for y in range(h):
            for x in range(w):
                p=4*((v+y)*256+u+x)
                r,g,b,a=ui[tex][p:p+4]
                pixels[y*256+tile*32+x]=((a*15+127)//255<<12)|((r*15+127)//255<<8)|((g*15+127)//255<<4)|((b*15+127)//255)
    hud_image=twiddle(pixels,256,32)
    write_changed(out/'disc/ASSETS/MAPHUD.PVR',hud_image)
    header+=f'static const map_asset_t map_hud_asset={{"/cd/ASSETS/MAPHUD.PVR",{len(hud_image)}u,{zlib.crc32(hud_image)}u,256,32,0,0}};\n'
    header+='static const float map_material_alpha[] = {'+','.join(f'{min(1,m[7]/128):.9e}f' for m in materials)+'};\n'
    write_changed(out/'generated/map_assets.h',header.encode())
    data='#pragma once\n#include <stdint.h>\n'
    data+='typedef struct {float position[3];unsigned model[2];} map_place_t;\n'
    data+='static const map_place_t map_places[22] = {'+','.join('{{'+floats(p['position'])+'},{'+','.join(map(str,p['models']))+'}}' for p in places)+'};\n'
    data+='static const int16_t map_hud_positions[4][2] = {'+','.join('{'+','.join(map(str,p))+'}' for p in hud)+'};\n'
    data+='static const int8_t map_leader_heights[683] = {'+','.join(map(str,struct.unpack('<683b',read(0x299a30,683))))+'};\n'
    write_changed(out/'generated/map_data.h',data.encode())
    report.update(converted_models=models,textures=textures,texture_sources=sources,palettes=palettes,banks=banks,places=places,materials=materials,vertices=len(vertices),strips=len(batches),geometry_bytes=len(payload),geometry_crc=zlib.crc32(payload),texture_bytes=sum(a['bytes'] for a in textures))
    report.update(water_blue=water_blue_asset,water_motion=water_motion)
    report['source_files']={n:hashlib.sha256((repo/n).read_bytes()).hexdigest() for n in list(SOURCE_PINS)+['src/render/rhmodel.c','src/render/rhmodelcpu.c']}
    report['entry']='scene11000/12000 -> scene100; retail Lancaster ship and faction route poles'
    report['execution']='Prepared native map terrain and location rest poses; runtime evidence is recorded separately'
    report.pop('pending',None)
    report['limits']=['Ship and map geometry use source rest poses','Retail lighting and alpha sort parity remain open']
    write_changed(out/'map-provenance.json',(json.dumps(report,indent=2)+'\n').encode())
    print('MAP ASSETS',len(vertices),'vertices',len(batches),'strips',len(textures),'textures',report['texture_bytes'],'VRAM bytes')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path);a=p.parse_args();build(a.repo,a.disc,a.out)
