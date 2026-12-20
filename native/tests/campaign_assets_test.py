#!/usr/bin/env python3
"""Round-trip prepared model textures and C400's distinct RGBA32 CLUT."""
import hashlib,json, re, struct, sys, zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
import dotr_rh2
out,disc=map(Path,sys.argv[1:]);report=json.loads((out/'campaign-provenance.json').read_text())
group=report['models']
with (disc/'DATA/MODEL.MRG').open('rb') as f:
    f.seek(group['source_offset']);merge=f.read(group['bytes'])
models={r['slot']:merge[r['offset']:r['offset']+r['resource_bytes']] for r in group['records']}
raw=(disc/'DATA/TEXEVE.MRG').read_bytes();effect=dotr_rh2.records(raw)[25]
indices=dotr_rh2.unswizzle_psmt8_pages(dotr_rh2.read_pixels(raw,effect),128,64)
header=(out/'generated/campaign_assets.h').read_text()
palette=[int(v,16) for v in re.search(r'c400_palette\[256\] = \{([^}]+)',header)[1].replace('u','').split(',')]
model_palette=[int(v,16) for v in re.search(r'campaign_palette\[256\] = \{([^}]+)',header)[1].replace('u','').split(',')]
assert len(model_palette)==report['model_palette_colors']<=256
assert struct.unpack_from('<I',raw,effect.offset+0x50)[0]==0x13
for i,color in enumerate(palette):
    # CSM1 swaps index bits 3 and 4; C400 has constant half-range RGB.
    physical=(i&~24)|((i&8)<<1)|((i&16)>>1)
    r,g,b,a=raw[effect.offset+effect.palette_offset+physical*4:][:4]
    assert (r,g,b)==(128,128,128) and a<=128
    assert color==((a*255//128)<<24)|0xffffff
sources=report['texture_sources']
assert len(sources)==15 and len(report['textures'])==10
for source in sources+[dict(name='C400',asset=report['effect_texture'])]:
    entry=report['textures'][source['asset']]
    data=(out/'disc/ASSETS'/(entry['name']+'.PVR')).read_bytes()
    assert len(data)==entry['bytes'] and f'{zlib.crc32(data):08x}'==entry['crc32']
    width,height=entry['width'],entry['height'];side=min(width,height)
    if entry['name']!='C400':
        slot=int(re.fullmatch(r'M(\d+)T\d+',source['name'])[1]);b=models[slot]
        rec=next(r for r in dotr_rh2.records(b) if r.offset==source['source_offset'])
        rgba=dotr_rh2.rgba_pixels(b,rec,True,True,False)
    # Decode Morton addresses independently from encoder's spread helper.
    for pos in range(width*height):
        block,local=divmod(pos,side*side);x=y=0
        for bit in range(side.bit_length()-1):
            y|=((local>>(2*bit))&1)<<bit
            x|=((local>>(2*bit+1))&1)<<bit
        if width>=height:x+=block*side
        else:y+=block*side
        if entry['name']=='C400':assert data[pos]==indices[y*width+x]
        else:
            color=model_palette[data[pos]]
            actual=(color>>16&255,color>>8&255,color&255,color>>24)
            off=(y*width+x)*4
            assert actual==tuple(rgba[off:off+4]),(entry['name'],x,y)
packed_geometry=(out/'disc/ASSETS/STONE.BIN').read_bytes()
indexed=report['indexed_geometry'];unique=indexed['unique_vertices'];vertex_bytes=unique*32
assert len(packed_geometry)==report['geometry_bytes']==vertex_bytes+report['vertices']*2
assert zlib.crc32(packed_geometry)==int(re.search(r'CAMPAIGN_VERTEX_CRC 0x([0-9a-f]+)',header)[1],16)
corner_ids=struct.unpack('<'+'H'*report['vertices'],packed_geometry[vertex_bytes:])
assert all(i<unique for i in corner_ids)
geometry=b''.join(packed_geometry[i*32:i*32+32] for i in corner_ids)
assert len(geometry)==indexed['expanded_bytes']==report['vertices']*32
assert hashlib.sha256(geometry).hexdigest()==indexed['expanded_sha256']
assert report['texture_bytes']==sum(t['bytes'] for t in report['textures'])==499712
next_vertex=next_strip=0
for model in report['converted_models']:
    assert model['first_vertex']==next_vertex and model['first_strip']==next_strip
    for i in range(next_vertex,next_vertex+model['vertices']):
        v=struct.unpack_from('<8f',geometry,i*32)
        assert all(model['minimum'][k]<v[k]<model['maximum'][k] for k in range(3))
        assert abs(sum(n*n for n in v[3:6])-1)<0.002001
    next_vertex+=model['vertices'];next_strip+=model['strips']
assert next_vertex==report['vertices'] and next_strip==report['strips']
print('CAMPAIGN ASSET PASS: all 15 source textures lossless PAL8; 6 aliases; C400 palette/indices; model bounds and unit normals; CRCs verified')
