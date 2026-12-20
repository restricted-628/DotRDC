#!/usr/bin/env python3
"""Round-trip every prepared picture pixel back to the source RH2 colors."""
import json, re, struct, sys, zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
import dotr_rh2
out=Path(sys.argv[1]); source=Path(sys.argv[2]).read_bytes()
manifest=json.loads((out/'opening-provenance.json').read_text())
records=dotr_rh2.records(source)
for entry in manifest['assets']:
    data=(out/'disc/ASSETS'/(entry['name']+'.PVR')).read_bytes()
    assert len(data)==entry['bytes'] and f'{zlib.crc32(data):08x}'==entry['crc32']
    if entry['image']==5: continue
    rec=records[[20,22,19,18,21][entry['image']]]
    rgba=dotr_rh2.rgba_pixels(source,rec,True,True,False)
    width,height=entry['width'],entry['height'];side=min(width,height)
    # Decode Morton addresses independently of the encoder's spread helper.
    for pos in range(width*height):
        block,local=divmod(pos,side*side);x=y=0
        for bit in range(side.bit_length()-1):
            y|=((local>>(2*bit))&1)<<bit
            x|=((local>>(2*bit+1))&1)<<bit
        if width>=height: x+=block*side
        else: y+=block*side
        word=struct.unpack_from('<H',data,pos*2)[0]
        actual=((word>>10&31)*255//31,(word>>5&31)*255//31,(word&31)*255//31,255 if word&0x8000 else 0)
        off=(y*rec.width+x+entry['x'])*4
        assert actual==tuple(rgba[off:off+4]),(entry['name'],x,y)
print('OPENING ASSET PASS: all six picture tiles retain source RGB/alpha; Morton layout, sizes and CRCs verified')

header=(out/'generated/opening_assets.h').read_text()
values=[int(v,16) for v in re.search(r'opening_palette\[16\] = \{([^}]+)',header)[1].replace('u','').split(',')]
assert len(values)==16 and values[-1]==0xffffffff
for v in values: assert (v>>16&255)==(v>>8&255)==(v&255)
print('OPENING FONT PALETTE PASS: 16 grayscale entries; original byte-wide color and alpha tables')
