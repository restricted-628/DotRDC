#!/usr/bin/env python3
"""Independent Morton decode and source-pixel checks for the new resources."""
import json,re,struct,sys,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
import dotr_rh2
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
out,disc,repo=map(Path,sys.argv[1:4])
r=json.loads((out/'dialogue-provenance.json').read_text())
h=(out/'generated/dialogue_assets.h').read_text()
def array(name):return [int(v.rstrip('u')) for v in re.search(name+r'\[\] = \{([^}]+)',h)[1].split(',')]
def coords(w,h):
    side=min(w,h)
    for pos in range(w*h):
        block,local=divmod(pos,side*side);x=y=0
        for bit in range(side.bit_length()-1):
            y|=((local>>(2*bit))&1)<<bit;x|=((local>>(2*bit+1))&1)<<bit
        if w>=h:x+=block*side
        else:y+=block*side
        yield x,y
elf=(repo/'assets/SLUS_205.15').read_bytes()
ph=struct.unpack_from('<I',elf,28)[0];stride,n=struct.unpack_from('<HH',elf,42)
segments=[struct.unpack_from('<8I',elf,ph+i*stride) for i in range(n)]
def read(a,n):
    s=next(s for s in segments if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]);return elf[s[1]+a-s[2]:s[1]+a-s[2]+n]
for a in r['assets']+r['extra_assets']+r['card_assets']:
    raw=(out/'disc/ASSETS'/(a['name']+'.PVR')).read_bytes()
    assert len(raw)==a['bytes'] and zlib.crc32(raw)==a['crc'] and len(raw)%2048==0
    w,ht=a['width'],a['height']
    if a['name']=='TALKFONT':
        pixels=bytearray(w*ht)
        for i,(x,y) in enumerate(coords(w,ht)):pixels[y*w+x]=raw[i//2]>>(i%2*4)&15
        for i,code in enumerate(r['glyph_codes']):
            from maple_controls import glyph as maple_glyph
            glyph=maple_glyph(code,read);x0=i%(w//24)*24;y0=i//(w//24)*24
            for y in range(22):
                for x in range(22):assert pixels[(y0+y)*w+x0+x]==glyph[y*11+x//2]>>(x%2*4)&15
    else:
        if 'leader' in a:
            picture=(disc/'DATA/PICTURE.MRG').read_bytes();archive=picture[a['leader']*0x4800:(a['leader']+1)*0x4800];rec=dotr_rh2.records(archive)[0]
        else:
            filename,index={'SELIM':('TEXANM.MRG',1),'KAIBA':('TEXANM.MRG',2),'C401':('TEXEVE.MRG',26),'CAMPUI':('TEXSYS.MRG',7),'CAMPFONT':('TEXSYS.MRG',6)}[a['name']]
            archive=(disc/'DATA'/filename).read_bytes();rec=dotr_rh2.records(archive)[index]
        rgba=dotr_rh2.rgba_pixels(archive,rec,True,True,False)
        palette=array('selim_palette') if a['name']=='SELIM' else array('dialogue_ui_palette') if a['name']=='CAMPUI' else None
        for i,(x,y) in enumerate(coords(w,ht)):
            if palette:
                c=palette[raw[i]];pixel=(c>>16&255,c>>8&255,c&255,c>>24)
            else:
                c=struct.unpack_from('<H',raw,2*i)[0];pixel=((c>>10&31)*255//31,(c>>5&31)*255//31,(c&31)*255//31,255 if c&32768 else 0)
            assert pixel==tuple(rgba[(y*w+x)*4:(y*w+x+1)*4]),(a['name'],x,y)
    print('DIALOGUE ASSET PASS:',a['name'],'source and prepared Maple pixels, Morton order, length and CRC')
assert r['texture_bytes']==425984
# Storage grid must be read directly at the name setter's offsets, not the
# visually wider symbol-table glyphs used by the native window.
for t,base in enumerate([11,14,8]):
    for row in range(6):
        for col in range(15):
            offset=struct.unpack('<I',read(0x2d19d0+4*(base+col//5),4))[0]
            code=struct.unpack('<H',read(0x2d49d4+2*(offset+row*6+col%5),2))[0]
            assert r['name_grids'][t][row*15+col]==code&(0x3fff if t==2 else 0x1fff)
print('DIALOGUE NAME PASS: all 270 stored codes match the retail name setter')

# Frame endpoints and portrait ornaments are extracted directly, not guessed.
assert r['ui_windows']==[[48,16,384,48,2],[496,0,624,128,0]]
assert r['messages'][:41]==list(range(0x7fc,0x825))
assert r['messages'][:107]==list(range(0x7fc,0x867))
assert r['messages'][135:160]==list(range(0x86c,0x885))
assert r['messages'][160:181]==[0x888,0x889,0x8a5,0x8a6,0x8a7,0x8a8,0x8a9,0x8aa,
                                  0x890,0x891,0x896,0x897,0x899,0x89a,0x88b,0x88c,0x88d,
                                  0x893,0x894,0x89d,0x89e]
assert r['messages'][181:188]==[0x8b5,0x8b6,0x8e9,0x8ea,0x903,0x904,0x905]
logic=(out/'generated/dialogue_data.h').read_text()
def campaign_rows(name):
    table=re.search(r'dialogue_map_'+name+r'\[\]\[3\] = (.*);',logic)[1]
    return [tuple(map(int,row.split(','))) for row in re.findall(r'\{(\d+,\d+,\d+)\}',table)]
events={scene:(first,count) for scene,first,count in campaign_rows('events')}
york_index=int(re.search(r'#define DIALOGUE_YORK_RESULT_INDEX (\d+)',logic)[1])
york_results={scene:(first,count) for scene,first,count in campaign_rows('results')[york_index:]}
for table,scene,first,count in [
    (events,108,0x8ae,7),(events,112,0x8e0,9),(events,113,0x902,1),
    (events,11184,0x90d,17),(events,12040,0x943,1),(events,12041,0x944,6),
    (events,10016,0x94a,1),(events,105,0x94e,1),(events,10018,0x94f,3),
    (york_results,205,0x94b,1),(york_results,305,0x94c,2),
    (york_results,207,0x952,1),(york_results,307,0x953,1),
]:
    start,length=table[scene]
    assert length==count and r['messages'][start:start+length]==list(range(first,first+count))
assert r['messages'][-1]==241
assert r['messages'][len(r['speakers']):len(r['speakers'])+6]==[0xc4,0xc5,0xfd,0xfe,0x100,0x101]
assert r['speakers'][41:45]==[3,3,2,3] and r['speakers'][41:103].count(3)==41
assert r['speakers'][103:107]==[3,3,2,3]
assert r['messages'][107:112]==list(range(0x867,0x86c))
assert r['messages'][112:135]==list(range(0x91e,0x935))
assert r['speakers'][107:112]==[3]*5
assert r['speakers'][112:135]==[3,3,3,2]+[3]*19
first_event=min(start for start,count in events.values())
assert r['speakers'][160:first_event]==[0]*(first_event-160)
assert all(s in (1,2) for s in r['speakers'][first_event:])
assert [len(p['frames']) for p in r['kaiba_parts']]==[1,3,3]
assert [p['mode'] for p in r['kaiba_parts']]==[0,0,1]
assert r['kaiba_parts'][0]['frames'][0]['rect']==[0,0,128,128]
assert r['extra_assets'][0]['bytes']==131072
assert '{0,0,128,128,0,0,0}' in h
# The stuttering name at 0x85e is a prefix token + original narrow separator
# + full name; all other references remain full-name substitutions.
quads=[list(map(int,x.split(','))) for x in re.search(r'dialogue_glyphs\[\] = \{(.*)\};',h)[1].strip('{}').split('},{')]
row=r['message_rows'][0x85e-0x7fc];gs=quads[row[0]:row[0]+row[1]]
first=next(i for i,g in enumerate(gs) if g[2]==65534)
assert r['glyph_codes'][gs[first+1][2]]==2 and gs[first+1][3]==12 and gs[first+2][2]==65535
assert sum(g[2]==65534 for g in quads)==1
assert len(r['card_assets'])==17
for a in r['card_assets']:
    leader=struct.unpack('<H',read(0x2d0970+a['deck']*82,2))[0]&0xfff
    assert a['leader']==leader
print('STORY ASSET PASS: introduction, Brest and campaign result pages, speaker sequence and player-name reference')
print('STARTER ASSET PASS: all 17 leaders match original decks and original frame endpoints')
