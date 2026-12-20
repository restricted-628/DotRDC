#!/usr/bin/env python3
"""Independent Morton/source pixel and bounded geometry checks for map set3/2."""
import bisect,hashlib,json,re,struct,sys,zlib,math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
import dotr_rh2
out,disc,repo=map(Path,sys.argv[1:]);r=json.loads((out/'map-provenance.json').read_text());g=r['models']
assert (g['group'],g['set'],g['first_slot'])==(3,2,34)
with (disc/'DATA/MODEL.MRG').open('rb') as f:f.seek(g['source_offset']);merge=f.read(g['bytes'])
assert hashlib.sha256(merge).hexdigest()==g['sha256']
models={p['slot']:merge[p['offset']:p['offset']+p['resource_bytes']] for p in g['records']}
verified=0
for source in r['texture_sources']:
    a=r['textures'][source['asset']];raw=(out/'disc/ASSETS'/(a['name']+'.PVR')).read_bytes()
    assert len(raw)==a['bytes'] and zlib.crc32(raw)==a['crc'] and len(raw)%2048==0
    b=models[source['slot']];rec=next(p for p in dotr_rh2.records(b) if p.offset==source['offset'])
    rgba=dotr_rh2.rgba_pixels(b,rec,True,True,False);w,h=a['width'],a['height'];side=min(w,h)
    water=source['slot'] in (40,41)
    if water:
        blue=r['water_blue'];blue_raw=(out/'disc/ASSETS/MAPWATER.PVR').read_bytes()
        assert blue['index']==source['asset'] and zlib.crc32(blue_raw)==blue['crc'] and len(blue_raw)==a['bytes']
    palette=r['palettes'][r['banks'].index(a['bank'])] if not a['format'] else None
    for pos in range(w*h):
        block,local=divmod(pos,side*side);x=y=0
        for bit in range(side.bit_length()-1):y|=(local>>(2*bit)&1)<<bit;x|=(local>>(2*bit+1)&1)<<bit
        if w>=h:x+=block*side
        else:y+=block*side
        if palette is not None:
            c=palette[raw[pos]];pixel=(c>>16&255,c>>8&255,c&255,c>>24)
        else:
            c=struct.unpack_from('<H',raw,pos*2)[0];pixel=((c>>10&31)*255//31,(c>>5&31)*255//31,(c&31)*255//31,255 if c&32768 else 0)
        expected=tuple(rgba[(y*w+x)*4:(y*w+x+1)*4])
        if water:
            red,green,blue_channel,alpha=expected
            light=(54*red+183*green+19*blue_channel+128)//256
            rgb=[light*56//100,light*92//100,min(255,light*120//100)]
            expected=(*(round(c*31/255)*255//31 for c in (red,green,blue_channel)),alpha)
            prepared=(round(rgb[0]*31/255)<<10)|(round(rgb[1]*31/255)<<5)|round(rgb[2]*31/255)
            assert struct.unpack_from('<H',blue_raw,pos*2)[0]==0x8000|prepared
        assert pixel==expected,(source,x,y)
    verified+=1
geometry=(out/'disc/ASSETS/MAP.BIN').read_bytes();assert len(geometry)==r['geometry_bytes']==r['vertices']*32
assert zlib.crc32(geometry)==r['geometry_crc']
assert r['texture_bytes']==sum(t['bytes'] for t in r['textures'])==802816
assert r['banks']==[0,1,3] and all(len(p)<=256 for p in r['palettes'])
assert {p['slot'] for p in r['converted_models']}==set(range(34,42))|{v for p in r['places'] for v in p['models']}|{61,62,63,64}
next_vertex=next_strip=0
for m in r['converted_models']:
    assert m['first_vertex']==next_vertex and m['first_strip']==next_strip
    for v in struct.iter_unpack('<8f',geometry[next_vertex*32:(next_vertex+m['vertices'])*32]):
        assert all(math.isfinite(x) for x in v)
        assert all(m['minimum'][k]<v[k]<m['maximum'][k] for k in range(3))
    next_vertex+=m['vertices'];next_strip+=m['strips']
assert next_vertex==r['vertices'] and next_strip==r['strips']
h=(out/'generated/map_assets.h').read_text();strips=[list(map(int,row.split(','))) for row in re.search(r'map_strips\[\] = \{(.*)\};',h)[1].strip('{}').split('},{')]
assert len(strips)==r['strips'] and sum(s[1] for s in strips)==r['vertices']
for first,n,texture,slot,material,alpha in strips:
    assert 3<=n<=256 and first+n<=r['vertices'] and material<len(r['materials']) and alpha in (0,1)
    assert texture<len(r['textures']) or (texture==255 and slot==41 and alpha==0)
assert {s[-1] for s in strips}=={0,1}
assert any(s[2]==255 for s in strips)
for slot,axis,rest,keys in ((40,0,25,301),(41,2,0,600)):
    record=next(m for m in g['records'] if m['slot']==slot)
    offset=record['offset']+record['resource_bytes']
    magic,size,_,_,_,motion_data,_=struct.unpack_from('<7I',merge,offset)
    assert magic==0x1a544f4d
    table,frames,kind=struct.unpack_from('<3I',merge,offset+motion_data)
    offset_to_track,other,count,_=struct.unpack_from('<4I',merge,offset+table+(16 if slot==40 else 0))
    assert count==keys and other in (0,offset_to_track) and kind&63==3 and size>=count*16
    assert len(r['water_motion'][slot-40])==frames-1
    motion_keys=[struct.unpack_from('<I3f',merge,offset+offset_to_track+16*i) for i in range(keys)]
    times=[row[0] for row in motion_keys]
    for index,delta in enumerate(r['water_motion'][slot-40],1):
        left=bisect.bisect_right(times,index)-1
        right=min(left+1,keys-1)
        weight=(index-times[left])/(times[right]-times[left]) if right!=left else 0
        value=(1-weight)*motion_keys[left][1+axis]+weight*motion_keys[right][1+axis]
        assert abs(delta-(value-rest))<1e-5
elf=(repo/'assets/SLUS_205.15').read_bytes();ph=struct.unpack_from('<I',elf,28)[0];size,count=struct.unpack_from('<HH',elf,42)
segments=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(count)]
for i,p in enumerate(r['places']):
    address=0x298ba0+i*52;seg=next(s for s in segments if s[0]==1 and s[2]<=address and address+52<=s[2]+s[4]);off=seg[1]+address-seg[2]
    assert list(struct.unpack_from('<3f',elf,off))==p['position']
    assert [34+x for x in struct.unpack_from('<2h',elf,off+16)]==p['models']
assert r['places'][11]['position']==[-35.0,0.0,105.0]
print(f'MAP ASSET PASS: {verified} source textures, lossless pixels, opaque/translucent strips, bounds, palette isolation and 22 original places')
eve=(disc/'DATA/TEXEVE.MRG').read_bytes()
records=dotr_rh2.records(eve)
tiles=re.findall(r'\{\{"/cd/ASSETS/(ST(\d+)_(\d+)\.PVR)",(\d+)u,(\d+)u,(\d+),(\d+),0,1\},'
                 r'(\d+),(\d+),(\d+),(\d+)\}',h)
assert {int(tile[1]) for tile in tiles}==set(range(2,13))
for name,entry,_,length,crc,w,h,picture,x0,source_w,source_h in tiles:
    entry,length,crc,w,h,x0,source_w,source_h=map(int,(entry,length,crc,w,h,x0,source_w,source_h))
    raw=(out/'disc/ASSETS'/name).read_bytes()
    assert len(raw)==length==2*w*h and zlib.crc32(raw)==crc
    source=records[entry];assert (source.width,source.height)==(source_w,source_h)
    rgba=dotr_rh2.rgba_pixels(eve,source,True,True,False)
    side=min(w,h)
    for y in range(0,h,11):
        for x in range(0,w,7):
            morton=sum(((y>>bit)&1)<<(2*bit)|((x>>bit)&1)<<(2*bit+1)
                       for bit in range(side.bit_length()-1))
            index=morton+(x//side+y//side)*side*side
            expected=0
            if y<source_h:
                offset=(y*source_w+x+x0)*4
                r,g,b,a=rgba[offset:offset+4]
                expected=((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255)
            assert struct.unpack_from('<H',raw,index*2)[0]==expected,(name,x,y)
print(f'MAP FINALE ART PASS: {len(tiles)} tiles from TEXEVE entries 2–12')
