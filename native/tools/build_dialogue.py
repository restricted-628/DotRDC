#!/usr/bin/env python3
"""Admit introduction and route-departure dialogue, UI framing and starter-deck resources."""
import argparse, hashlib, json, re, struct, zlib
from pathlib import Path
from build_opening import SOURCE_PINS
from build_pvr_assets import spread, twiddle, write_changed, dotr_rh2
from extract_data import ELF_SHA
import maple_controls
SOURCE_PINS = {**SOURCE_PINS, **{'src/campaign/taku_ui.c': 'c128bbb56cfba82b40a7920ad35b7ae10d304e63857e0bfbf5ad73007c7b26f8', 'src/duel/szduel_window.c': '26146776c00bac88566fecef467ffef0ffa298215b30adf39e2944ecde114eee', 'src/system/sztext.c': '217b1cf5bd112759a0b2fbafb1f35b3138ac9b3301f4651c26f45ef5219aa68e'}}

def build(repo, disc, out):
    for name,digest in SOURCE_PINS.items():
        assert hashlib.sha256((repo/name).read_bytes()).hexdigest()==digest
    elf=(repo/'assets/SLUS_205.15').read_bytes()
    assert hashlib.sha256(elf).hexdigest()==ELF_SHA
    ph=struct.unpack_from('<I',elf,28)[0];stride,n=struct.unpack_from('<HH',elf,42)
    segments=[struct.unpack_from('<8I',elf,ph+i*stride) for i in range(n)]
    def read(a,n):
        matches=[s for s in segments if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]]
        assert len(matches)==1,hex(a)
        s=matches[0];p=s[1]+a-s[2];return elf[p:p+n]
    def u32(a):return struct.unpack('<I',read(a,4))[0]
    def word(p):
        assert 0<=p<(0x2f8dec-0x2d49d4)//2
        return struct.unpack('<H',read(0x2d49d4+p*2,2))[0]
    def offset(i):
        assert 0<=i<(0x2d49d4-0x2d19d0)//4
        return u32(0x2d19d0+i*4)
    newline=word(offset(0))&0x1fff
    name_separator=word(offset(2)+1)
    def trace(p,chars,depth=0):
        assert depth<32 and len(chars)<2048
        v=word(p);c=v&0x1fff
        if v&0x4000:
            ref=word(p+1)&0x3fff
            if ref==2:
                start,count=(c>>6)&0x7f,c&63
                assert (start,count) in [(2,12),(0,14)],(start,count)
                if start==0:
                    # Retail's stutter form: first letter, fixed separator,
                    # then the complete runtime name (message 0x85e).
                    chars.append((0xfffe,0))
                    separator=name_separator
                    chars.append((separator&0x1fff,12 if separator&0x2000 else 22))
                chars.append((0xffff,0));return 2
            q=offset(ref)+((c>>6)&0x7f);remaining=c&63
            while remaining:
                n=trace(q,chars,depth+1)
                if word(q+n-1)&0x8000:break
                remaining-=n;assert remaining>=0;q+=n
            return 2
        chars.append((c,12 if v&0x2000 else 22));return 1
    def message(index):
        p=offset(index);chars=[]
        for _ in range(2048):
            n=trace(p,chars)
            if word(p+n-1)&0x8000:return chars
            p+=n
        raise ValueError('unterminated dialogue')
    deck_rows=[struct.unpack('<6H',read(0x299d00+i*12,12)) for i in range(17)]
    for i,row in enumerate(deck_rows):
        assert struct.unpack('<H',read(0x2d0970+i*82,2))[0]&0xfff==row[0]&0x3ff
    deck_costs=[]
    for i in range(17):
        cards=struct.unpack('<41H',read(0x2d0970+i*82,82))
        deck_costs.append(sum(read(0x2bf080+(card&0xfff)*20+3,1)[0] for card in cards[1:]))
    story_ids=list(range(0x7fc,0x86c))+list(range(0x91e,0x935))
    landing_index=len(story_ids)
    story_ids+=list(range(0x86c,0x885))
    # Taku_Camp_TEXT_PICK selects these unmodified texts after a regular
    # Lancastrian duel. Store separate contiguous ranges for each result.
    results=[]
    for arena, loss, win in [
        (2,(0x888,1),(0x889,1)), (3,(0x8a5,2),(0x8a7,4)),
        (4,(0x890,1),(0x891,1)), (5,(0x896,1),(0x897,1)),
        (6,(0x899,1),(0x89a,1)), (8,(0x88b,2),(0x88d,1)),
        (9,(0x893,1),(0x894,1)), (10,(0x89d,1),(0x89e,1)),
    ]:
        for scene,(first,count) in ((201+arena,loss),(301+arena,win)):
            results.append((scene,len(story_ids),count))
            story_ids+=list(range(first,first+count))
    for scene,first,count in [(208,0x8b5,1),(308,0x8b6,1),(212,0x8e9,1),(312,0x8ea,1),
                              (213,0x903,2),(313,0x905,1)]:
        results.append((scene,len(story_ids),count))
        story_ids+=list(range(first,first+count))
    york_result_index=len(results)
    for scene,first,count in [
        (201,0x938,1),(301,0x939,1),(202,0x93c,1),(302,0x93d,1),(203,0x940,1),(303,0x941,2),
        (205,0x94b,1),(305,0x94c,2),(207,0x952,1),(307,0x953,1),
    ]:
        results.append((scene,len(story_ids),count))
        story_ids+=list(range(first,first+count))
    events=[]
    event_speakers=[]
    # Taku_Camp_TEXT_PICK and Taku_Camp_Event follow the York letter through
    # Richard's route, Seto, Manawyddan and the Lancastrian epilogue.
    for scene,first,count,speaker in [
        (108,0x8ae,7,206),(112,0x8e0,9,197),(113,0x902,1,216),
        (11120,0x8ab,1,0),(11122,0x8ac,1,0),(11124,0x8ad,1,0),
        (11140,0x8b7,22,206),(11142,0x8cd,1,0),(11143,0x8ce,1,0),
        (11144,0x8cf,3,0),(11146,0x8d2,3,0),(11147,0x8d5,1,0),
        (11148,0x8d6,9,215),(11149,0x8df,1,0),
        (11160,0x8eb,17,197),(11162,0x8fc,6,197),
        (11180,0x906,3,216),(11182,0x909,4,0),(11184,0x90d,17,0),
        (10012,0x936,2,207),(10013,0x93a,2,208),(10014,0x93e,2,209),
        (12040,0x943,1,210),(12041,0x944,6,210),(105,0x94e,1,0),
        (10016,0x94a,1,210),(10018,0x94f,3,211),
        (10002,0x887,1,198),(10003,0x89f,6,205),(10004,0x88e,2,204),
        (10005,0x895,1,200),(10006,0x898,1,203),(10008,0x88a,1,199),
        (10009,0x892,1,202),(10010,0x89b,2,201),
    ]:
        events.append((scene,len(story_ids),count))
        for msg in range(first,first+count):
            story_ids.append(msg)
            who=speaker
            if scene==11140 and msg in {0x8bb,0x8bd,0x8bf,0x8c0,0x8c1,0x8c3,0x8c5,0x8c6,0x8c7,0x8c8,0x8c9,0x8cb,0x8cc}:who=205
            if scene==11148 and msg in {0x8d9,0x8db}:who=205
            if scene==11162 and msg in {0x8fc,0x900,0x901}:who=216
            if scene==11180 and msg==0x907:who=197
            event_speakers.append(who)
    story_count=len(story_ids)
    message_ids=story_ids+[0xc4,0xc5,0xfd,0xfe,0x100,0x101]+[0x140+(row[0]&0x3ff) for row in deck_rows]+[0xff,258]
    rose_result_index=len(message_ids)-1
    duelist_name_index=len(message_ids)
    message_ids+=list(range(197,218))
    york_dock_index=len(message_ids)
    message_ids.append(241)
    control_audit=[]
    messages=[maple_controls.adapt(i,message(i),control_audit) for i in message_ids]
    # Taku_Camp_Event_Name_Set uses columns/5 and row*6, including the
    # original narrow/full-width bit policy. Preserve the unused blank slots.
    grids=[]
    for table,base in enumerate([11,14,8]):
        codes=[]
        for row in range(6):
            for column in range(15):
                value=word(offset(base+column//5)+row*6+column%5)
                codes.append(value&(0x3fff if table==2 else 0x1fff))
        grids.append(codes)
    display_grids=[list(g) for g in grids]
    display_grids[2]=[word(offset(5+column//5)+row*6+column%5)&0x1fff for row in range(6) for column in range(15)]
    deck_number_codes=[word(offset(7)+i)&0x1fff for i in (10,0,1,2,3,4,6,7,8,9,26)]
    glyphs=sorted(set(deck_number_codes)|set(maple_controls.GLYPHS)|{c&0x1fff for g in display_grids for c in g}|{c for chars in messages for c,w in chars if c not in (newline,0xfffe,0xffff)}|{c&0x1fff for grid in grids for c in grid})
    assert len(glyphs)<=441
    width=256 if len(glyphs)<=64 else 512
    height=128
    while width//24*(height//24)<len(glyphs):height*=2
    raster=bytearray(width*height);palette=[]
    for a,c in zip(read(0x2cfc70,16),read(0x2cfca0,16)):
        palette.append((min(255,a*255//128)<<24)|(c<<16)|(c<<8)|c)
    for i,c in enumerate(glyphs):
        data=maple_controls.glyph(c,read);x0=i%(width//24)*24;y0=i//(width//24)*24
        for y in range(22):
            for x in range(22):raster[(y0+y)*width+x0+x]=(data[y*11+x//2]>>(x%2*4))&15
    packed=bytearray(width*height//2);side=min(width,height)
    for y in range(height):
        for x in range(width):
            a=(x//side)*side*side|spread(y%side)|(spread(x%side)<<1)
            packed[a//2]|=raster[y*width+x]<<(a%2*4)
    assets=[]
    def asset(name,payload,w,h,fmt,bank):
        assert len(payload)%2048==0
        write_changed(out/'disc/ASSETS'/(name+'.PVR'),payload)
        assets.append(dict(name=name,bytes=len(payload),width=w,height=h,format=fmt,bank=bank,crc=zlib.crc32(payload)))
    asset('TALKFONT',packed,width,height,'PAL4',34)
    write_changed(out/'dialogue-control-edits.json',(json.dumps(control_audit,indent=2)+'\n').encode())
    raw=(disc/'DATA/TEXANM.MRG').read_bytes();rec=dotr_rh2.records(raw)[1]
    rgba=dotr_rh2.rgba_pixels(raw,rec,True,True,False)
    colors=[(a<<24)|(r<<16)|(g<<8)|b for r,g,b,a in zip(*[iter(rgba)]*4)]
    face_palette=list(dict.fromkeys(colors));assert len(face_palette)<=256
    lookup={c:i for i,c in enumerate(face_palette)};pixels=bytearray(rec.width*rec.height)
    assert rec.width==rec.height==256
    for y in range(256):
        for x in range(256):pixels[spread(y)|(spread(x)<<1)]=lookup[colors[y*256+x]]
    asset('SELIM',pixels,256,256,'PAL8',1)
    eve=(disc/'DATA/TEXEVE.MRG').read_bytes();effect=dotr_rh2.records(eve)[26]
    rgba=dotr_rh2.rgba_pixels(eve,effect,True,True,False)
    words=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(rgba)]*4)]
    asset('C401',twiddle(words,effect.width,effect.height),effect.width,effect.height,'ARGB1555',0)
    ui_raw=(disc/'DATA/TEXSYS.MRG').read_bytes();ui_rec=dotr_rh2.records(ui_raw)[7]
    assert ui_rec.width==ui_rec.height==256
    ui_rgba=dotr_rh2.rgba_pixels(ui_raw,ui_rec,True,True,False)
    ui_colors=[(a<<24)|(r<<16)|(g<<8)|b for r,g,b,a in zip(*[iter(ui_rgba)]*4)]
    ui_palette=list(dict.fromkeys(ui_colors));assert len(ui_palette)<=256
    lookup={c:i for i,c in enumerate(ui_palette)};pixels=bytearray(65536)
    for y in range(256):
        for x in range(256):pixels[spread(y)|(spread(x)<<1)]=lookup[ui_colors[y*256+x]]
    asset('CAMPUI',pixels,256,256,'PAL8',3)
    font_rec=dotr_rh2.records(ui_raw)[6]
    font_rgba=dotr_rh2.rgba_pixels(ui_raw,font_rec,True,True,False)
    font_colors=[(a<<24)|(r<<16)|(g<<8)|b for r,g,b,a in zip(*[iter(font_rgba)]*4)]
    words=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(font_rgba)]*4)]
    asset('CAMPFONT',twiddle(words,256,256),256,256,'ARGB1555',0)

    ui_sprites=[struct.unpack('<8hHH',read(0x2950a0+i*20,20)) for i in range(179)]
    ui_windows=[struct.unpack('<5h',read(0x297b40+i*10,10)) for i in [0,3]]
    ui_indices=[struct.unpack('<8H',read(0x296520+i*512,16)) for i in range(11)]
    ui_decor=[]
    for address,flip in [(0x298120,0),(0x2983a0+4*38,2),(0x2983a0+5*38,2),(0x2983a0,0),(0x298120+38,0),(0x2983a0+2*38,0),(0x2983a0+3*38,0),(0x2983a0+38,0)]:
        b=read(address,38);xy=list(struct.unpack('<8h',b[:16]));idx=struct.unpack_from('<H',b,36)[0]
        if address in (0x298120,0x298120+38):xy=[xy[0],xy[1],xy[2],xy[1],xy[0],xy[3],xy[2],xy[3]]
        assert ui_sprites[idx][8]==0
        ui_decor.append((*xy,idx,flip))
    # Keep only the three selected card pictures resident at runtime.
    picture=(disc/'DATA/PICTURE.MRG').read_bytes();card_assets=[]
    for i,row in enumerate(deck_rows):
        leader=row[0]&0x3ff;offset=leader*0x4800;block=picture[offset:offset+0x4800]
        recs=dotr_rh2.records(block);assert len(recs)==1 and recs[0].offset==0
        rec=recs[0];assert rec.width==rec.height==128
        rgba=dotr_rh2.rgba_pixels(block,rec,True,True,False)
        words=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(rgba)]*4)]
        payload=twiddle(words,128,128);name=f'DECK{i:02d}'
        write_changed(out/'disc/ASSETS'/(name+'.PVR'),payload)
        card_assets.append(dict(name=name,bytes=len(payload),crc=zlib.crc32(payload),leader=leader,deck=i,width=128,height=128))
    kaiba_rec=dotr_rh2.records(raw)[2]
    kaiba_rgba=dotr_rh2.rgba_pixels(raw,kaiba_rec,True,True,False)
    assert kaiba_rec.width==kaiba_rec.height==256
    words=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(kaiba_rgba)]*4)]
    payload=twiddle(words,256,256)
    write_changed(out/'disc/ASSETS/KAIBA.PVR',payload)
    kaiba_asset=dict(name='KAIBA',bytes=len(payload),width=256,height=256,format='ARGB1555',bank=0,crc=zlib.crc32(payload))
    def face_parts(face):
        kind=read(0x2999cc+face*4,1)[0];ptr=u32(0x29d488+face*4)
        rects,patterns,records=struct.unpack('<III',read(ptr,12));pattern=read(patterns+kind*8,8)
        parts=[];link=pattern[1]
        for i in range(pattern[0]):
            nxt,flags,mode,length,value=struct.unpack('<BBHHH',read(records+link*8,8))
            frames=[]
            if flags&0x80:
                f=value&255
                for j in range(length):
                    fn,delay,image,x,y=struct.unpack('<BBHHH',read(records+f*8,8))
                    frames.append(dict(rect=struct.unpack('<4h',read(rects+image*8,8)),x=x,y=y,delay=delay));f=fn
            else:frames.append(dict(rect=struct.unpack('<4h',read(rects+mode*8,8)),x=length,y=value,delay=0))
            parts.append(dict(animated=bool(flags&0x80),mode=mode,frames=frames));link=nxt
        return parts
    parts=face_parts(1);kaiba_parts=face_parts(2)
    assert len(parts)==2 and len(kaiba_parts)==3
    brest_faces=[]
    for name,face in (('YUGI',20),('BRESTSIM',1)):
        rec=dotr_rh2.records(raw)[face];assert rec.width==rec.height==256
        rgba=dotr_rh2.rgba_pixels(raw,rec,True,True,False)
        pixels=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255)
                for r,g,b,a in zip(*[iter(rgba)]*4)]
        image=twiddle(pixels,256,256)
        write_changed(out/'disc/ASSETS'/(name+'.PVR'),image)
        brest_faces.append((name,len(image),zlib.crc32(image),face_parts(face)))
    opponent_faces=[]
    for stage in (*range(1,16),20):
        # Taku_Camp_TEKI_WINDOW uses opponent name minus 195 for ShFace.
        face=stage+1
        rec=dotr_rh2.records(raw)[face]
        rgba=dotr_rh2.rgba_pixels(raw,rec,True,True,False)
        width_face=height_face=128
        pixels=[0]*(width_face*height_face)
        for part in face_parts(face):
            frame=part['frames'][0]
            v,u,ve,ue=frame['rect'];dx,dy=frame['x'],frame['y']
            assert 0<=u<ue<=rec.width and 0<=v<ve<=rec.height
            assert dx+ue-u<=width_face and dy+ve-v<=height_face
            for y in range(ve-v):
                for x in range(ue-u):
                    src=((v+y)*rec.width+u+x)*4
                    r,g,b,a=rgba[src:src+4]
                    if a>=128:
                        pixels[(dy+y)*width_face+dx+x]=0x8000|(r*31+127)//255<<10|(g*31+127)//255<<5|(b*31+127)//255
        payload=twiddle(pixels,width_face,height_face)
        name=f'FOE{stage:02d}'
        write_changed(out/'disc/ASSETS'/(name+'.PVR'),payload)
        cards=struct.unpack('<41H',read(0x2d0970+(stage+26)*82,82))
        cost=sum(read(0x2bf080+(card&0xfff)*20+3,1)[0] for card in cards[1:])
        opponent_faces.append((stage,name,len(payload),zlib.crc32(payload),width_face,height_face,cost))
    quads=[];rows=[]
    for msg,chars in enumerate(messages):
        start=len(quads);x=y=w=0
        for c,advance in chars:
            if c==newline:x=0;y+=22;continue
            idx=c if c>=0xfffe else glyphs.index(c);quads.append((x,y,idx,advance));x+=advance;w=max(w,x)
        assert y+22<=66 and w<=480,(msg,w,y)
        rows.append((start,len(quads)-start,w,y+22))
    write_changed(out/'generated/maple_button_assets.h',maple_controls.palette_header().encode())
    header='''#pragma once
#include "maple_button_assets.h"
#include <stdint.h>
typedef struct {const char *path;unsigned bytes,crc,width,height,format,bank;} dialogue_asset_t;
typedef struct {uint16_t x,y,glyph,width;} dialogue_glyph_t;
typedef struct {uint16_t start,count,width,height;} dialogue_message_t;
typedef struct {uint16_t top,left,bottom,right,x,y,delay;} dialogue_face_frame_t;
'''
    header+='static const dialogue_asset_t dialogue_brest_faces[2] = {'+','.join(
        f'{{"/cd/ASSETS/{name}.PVR",{size}u,{crc}u,256,256,1,0}}' for name,size,crc,_ in brest_faces)+'};\n'
    frames=[];parts_rows=[];face_parts_rows=[]
    for _,_,_,portrait in brest_faces:
        face_parts_rows.append((len(parts_rows),len(portrait)))
        for part in portrait:
            parts_rows.append((len(frames),len(part['frames'])))
            frames.extend((*f['rect'],f['x'],f['y'],f['delay']) for f in part['frames'])
    for name,ctype,rows_ in (('brest_face_frames','dialogue_face_frame_t',frames),
                             ('brest_face_parts','uint16_t',parts_rows),('brest_faces','uint16_t',face_parts_rows)):
        shape='[2]' if ctype=='uint16_t' else ''
        header+=f'static const {ctype} {name}[]{shape} = {{'+','.join(
            '{'+','.join(map(str,row))+'}' for row in rows_)+'};\n'
    header+=f'#define DIALOGUE_TEXTURE_COUNT {len(assets)}\n'
    for name,value in [('STORY_COUNT',story_count),('SPEAKER_INDEX',story_count),('KAIBA_NAME_INDEX',story_count+1),('PRACTICE_INDEX',story_count+2),('FACTION_INDEX',story_count+4),('CARD_NAME_INDEX',story_count+6),('DECK_TITLE_INDEX',story_count+23)]:
        header+=f'#define DIALOGUE_{name} {value}\n'
    header+=f'#define DIALOGUE_ROSE_RESULT_INDEX {rose_result_index}\n'
    header+=f'#define DIALOGUE_DUELIST_NAME_INDEX {duelist_name_index}\n'
    header+=f'#define DIALOGUE_YORK_DOCK_INDEX {york_dock_index}\n'
    header+='typedef struct {const char *path;unsigned bytes,crc,width,height,cost;} map_opponent_face_t;\n'
    header+='static const map_opponent_face_t map_opponent_faces[22] = {'+','.join(
        f'[{stage}]={{"/cd/ASSETS/{name}.PVR",{size}u,{crc}u,{w},{h},{cost}}}'
        for stage,name,size,crc,w,h,cost in opponent_faces)+'};\n'
    header+='static const int16_t map_opponent_windows[5][5] = {'+','.join(
        '{'+','.join(map(str,struct.unpack('<5h',read(0x297b40+i*10,10))))+'}' for i in range(5))+'};\n'
    header+=f'#define DIALOGUE_FONT_WIDTH {width}\n#define DIALOGUE_FONT_HEIGHT {height}\n#define DIALOGUE_GLYPH_COUNT {len(glyphs)}\n'
    header+='static const dialogue_asset_t dialogue_assets[] = {'+','.join('{"/cd/ASSETS/'+a['name']+'.PVR",'+','.join(str(a[k])+'u' for k in ['bytes','crc','width','height'])+','+str({'PAL4':0,'PAL8':1,'ARGB1555':2}[a['format']])+','+str(a['bank'])+'}' for a in assets)+'};\n'
    header+='static const dialogue_asset_t dialogue_kaiba_asset = {"/cd/ASSETS/KAIBA.PVR",131072u,'+str(kaiba_asset['crc'])+'u,256,256,2,0};\n'
    def array(name,ctype,data):return 'static const '+ctype+' '+name+'[] = {'+','.join(str(x)+'u' for x in data)+'};\n'
    header+=array('dialogue_palette','uint32_t',palette)+array('selim_palette','uint32_t',face_palette+[0]*(256-len(face_palette)))
    header+=array('dialogue_codes','uint16_t',glyphs)
    header+=array('dialogue_card_costs','uint16_t',deck_costs)
    header+=array('dialogue_deck_average','uint16_t',[r[1] for r in deck_rows])
    header+=array('dialogue_deck_attributes','uint16_t',[r[2] for r in deck_rows])
    header+=array('dialogue_deck_types','uint32_t',[r[4]|r[5]<<16 for r in deck_rows])
    header+=array('dialogue_deck_number_codes','uint16_t',deck_number_codes)
    header+=array('dialogue_ui_palette','uint32_t',ui_palette+[0]*(256-len(ui_palette)))
    header+=f'#define DIALOGUE_NAME_TILE {struct.unpack("<H",read(0x29a930+36,2))[0]}\n'
    name_labels=[(*struct.unpack('<8h',read(a,16)),struct.unpack('<H',read(a+36,2))[0]) for a in (0x29a960,0x29a986,0x29a9ac)]
    header+='static const int16_t dialogue_name_labels[3][9]={'+','.join('{'+','.join(map(str,r))+'}' for r in name_labels)+'};\n'
    header+='static const int16_t dialogue_name_colors[10][3]={'+','.join('{'+','.join(map(str,struct.unpack('<3h',read(0x29a7f0+i*6,6))))+'}' for i in range(10))+'};\n'
    for name,data,width_ in [('dialogue_ui_sprites',ui_sprites,10),('dialogue_ui_windows',ui_windows,5),('dialogue_ui_indices',ui_indices,8),('dialogue_ui_decor',ui_decor,10)]:
        header+='static const int16_t '+name+'[]['+str(width_)+'] = {'+','.join('{'+','.join(map(str,row))+'}' for row in data)+'};\n'
    header+='static const dialogue_asset_t dialogue_card_assets[] = {'+','.join('{"/cd/ASSETS/'+a['name']+'.PVR",32768u,'+str(a['crc'])+'u,128,128,2,0}' for a in card_assets)+'};\n'
    header+='static const uint16_t dialogue_grid_display[3][90] = {'+','.join('{'+','.join(map(str,g))+'}' for g in display_grids)+'};\n'
    for name,ctype,data in [('dialogue_glyphs','dialogue_glyph_t',quads),('dialogue_messages','dialogue_message_t',rows),('dialogue_face_frames','dialogue_face_frame_t',[(*f['rect'],f['x'],f['y'],f['delay']) for p in parts for f in p['frames']]),('dialogue_kaiba_frames','dialogue_face_frame_t',[(*f['rect'],f['x'],f['y'],f['delay']) for p in kaiba_parts for f in p['frames']])]:
        header+='static const '+ctype+' '+name+'[] = {'+','.join('{'+','.join(map(str,row))+'}' for row in data)+'};\n'
    # Data used by the executable state machine is separate from render metadata.
    logic='#pragma once\n#include <stdint.h>\n'
    logic+=f'#define DIALOGUE_NAME_SEPARATOR {name_separator}u\n'
    logic+='static const uint16_t dialogue_name_codes[3][90] = {'+','.join('{'+','.join(map(str,g))+'}' for g in grids)+'};\n'
    logic+=array('dialogue_line_count','uint8_t',[r[3]//22 for r in rows[:story_count]])
    source=(repo/'src/campaign/taku_camp.c').read_text()
    pick=source[source.index('                case 0x2760:'):source.index('                case 0x276A:')]
    kaiba_messages={int(x,16) for x in re.findall(r'case (0x[0-9A-F]+):',pick) if int(x,16)<0x1000}
    assert len(kaiba_messages)==41
    speakers=[2]*41+[3 if m in kaiba_messages else 2 for m in range(0x825,0x863)]+[3,3,2,3]+[3]*5+[2 if page==4 else 3 for page in range(1,24)]
    speakers += [1]+[3 if m in {0x870,*range(0x872,0x87a),*range(0x87c,0x886)} else 2 for m in range(0x86d,0x885)]
    speakers += [0]*sum(row[2] for row in results)
    speakers += [2 if s else 1 for s in event_speakers]
    assert len(speakers)==story_count
    logic+=f'#define DIALOGUE_BREST_LANDING_INDEX {landing_index}\n'
    logic+=f'#define DIALOGUE_YORK_RESULT_INDEX {york_result_index}\n'
    logic+='static const uint16_t dialogue_map_results[][3] = {'+','.join(
        '{'+','.join(map(str,row))+'}' for row in results)+'};\n'
    logic+='static const uint16_t dialogue_map_events[][3] = {'+','.join(
        '{'+','.join(map(str,row))+'}' for row in events)+'};\n'
    logic+=array('dialogue_event_speakers','uint8_t',event_speakers)
    logic+=array('dialogue_speakers','uint8_t',speakers)
    logic+=array('dialogue_deck_costs','uint16_t',deck_costs)
    logic+=array('dialogue_deck_leaders','uint16_t',[r[0]&1023 for r in deck_rows])
    logic+=array('dialogue_deck_sets','uint16_t',struct.unpack('<16H',read(0x299ce0,32)))
    write_changed(out/'generated/dialogue_assets.h',header.encode());write_changed(out/'generated/dialogue_data.h',logic.encode())
    source=(repo/'src/campaign/taku_camp.c').read_text()
    marker=source.index('                if (w->unk53B4 != 0)',source.index('s32 Taku_Camp_TEXT_SHOW'))
    start=source.rfind('            switch (w->talkStep)',0,marker)
    end=source.index('            if (w->talkSpeaker == 2) {\n                x =',marker)
    body=source[start:end].replace('Taku_Camp_TEXT_PICK();','dialogue_pick();')
    for i in range(2):body=body.replace(f'ShFace_Close((u8 *)&w->duelistFace[{i}]);','/* Native portrait has no separate face-slot allocation. */')
    write_changed(out/'generated/dialogue_logic.inc',body.encode())
    report=dict(elf_sha256=ELF_SHA,source_hashes={n:hashlib.sha256((repo/n).read_bytes()).hexdigest() for n in list(SOURCE_PINS)+['src/game/shface.c','src/game/shanime.c','src/effect_lib/g.c']},scenes=[10040,10041,10050,10060,10070,10071,10080,10090,11000,12000],speakers=speakers,extra_assets=[kaiba_asset],kaiba_parts=kaiba_parts,messages=message_ids,message_rows=rows,glyph_codes=glyphs,assets=assets,face_parts=parts,texture_bytes=sum(a['bytes'] for a in assets),name_grids=grids,card_assets=card_assets,ui_windows=ui_windows,ui_decor=ui_decor,deck_costs=deck_costs,
        limitations=['Name entry and deck selection retain native layouts; starter-card pictures replace the original 3D carousel','Face blink uses deterministic delays instead of global retail RNG','Campaign map and practice duel engine remain pending; large event pictures, York Simon expression2, Kaiba and leader 3D models are not rendered'])
    write_changed(out/'dialogue-provenance.json',(json.dumps(report,indent=2)+'\n').encode())
    print('Dialogue:',len(glyphs),'glyphs;',report['texture_bytes'],'texture bytes;',story_count,'retail pages and 270 name-grid cells')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path)
    a=p.parse_args();build(a.repo,a.disc,a.out)
