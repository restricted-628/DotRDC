"""Verify battle texture page addressing and read back the entire private native pack."""
from collections import Counter
from pathlib import Path
import argparse
import struct

from cook_battle_textures import AXES, addresses, extract, make_pack
from monster_inventory import digest
from rh2_surface import storage_order


def page_checks():
    x8, y8 = map(addresses, AXES[19])
    offsets = [x ^ y for y in y8 for x in x8]
    assert sorted(offsets) == list(range(8192))
    twiddled_raster = storage_order(128, 64, direct=True)
    assert [offsets[i] for i in twiddled_raster] == storage_order(128, 64)
    x4, y4 = map(addresses, AXES[20])
    assert sorted(x ^ y for y in y4 for x in x4) == list(range(16384))
    # Adjacent T4 texels 8 columns apart address adjacent CT32 bytes;
    # rows 2 apart can select the other nibble, not the next byte.
    assert [x4[x]^y4[y] for x,y in ((0,0),(8,0),(4,2),(32,0),(0,16))] == [0,2,1,4096,64]


def verify(blob, manifest):
    assert digest(blob) == manifest['sha256'] and len(blob) == manifest['bytes']
    assert (len(manifest['bindings']), len(manifest['images'])) == (1618, 234)
    assert len({(m,s) for m,s,_ in manifest['bindings']}) == 1618
    assert {sha for _,_,sha in manifest['bindings']} == manifest['images'].keys()
    assert len({m for m,_,_ in manifest['bindings']}) == 628
    spans = {}
    def read(span):
        start, n, stored = (span[k] for k in ('offset','bytes','stored'))
        assert (start % 2048, stored % 2048) == (0,0) and 0 < n <= stored < n+2048
        assert 0 <= start <= len(blob)-stored
        data = blob[start:start+n]
        assert digest(data) == span['sha256'] and not any(blob[start+n:start+stored])
        cursor = start
        for band in span['bands']:
            b, logical, sectors = (band[k] for k in ('offset','bytes','stored'))
            assert b == cursor and b % 2048 == 0 and 0 < logical <= sectors <= 32768
            assert sectors == (logical+2047)//2048*2048 and logical == min(32768, start+n-b)
            assert digest(blob[b:b+logical]) == band['sha256']
            cursor += sectors
        assert cursor == start+stored
        existing = spans.setdefault(start, (stored, span['sha256']))
        assert existing == (stored, span['sha256'])
        return data
    formats = Counter()
    for image in manifest['images'].values():
        w,h = image['width'],image['height']
        assert all(0 < authored <= uploaded <= dim for authored,uploaded,dim in
                   zip(image['authored'], image['uploaded'], (w,h)))
        texture = read(image['texture'])
        fmt = image['format']
        formats[fmt] += 1
        if fmt == 'pal8-argb8888':
            p = read(image['palette'])
            assert len(p) == 1024 and len(texture) == w*h
            decoded = b''.join(p[i*4:i*4+4] for i in texture)
        elif fmt == 'vq-argb1555':
            base = image['index_base']
            assert image['sample_address_bias'] == -8*base
            table = 8*(256-base)
            assert len(texture) == table+w*h//4
            assert min(texture[table:]) >= base
            decoded = b''.join(texture[(i-base)*8:(i+1-base)*8] for i in texture[table:])
        else:
            assert fmt == 'twiddled-argb1555' and len(texture) == 2*w*h
            decoded = texture
        assert digest(decoded) == image['decoded_sha256']
    next_offset = 0
    for offset,(stored,_) in sorted(spans.items()):
        assert next_offset == offset
        next_offset += stored
    assert next_offset == len(blob)
    return formats


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('iso', type=Path)
    p.add_argument('pack', type=Path, help='private output directory from cook_battle_textures.py')
    args = p.parse_args()
    import json
    page_checks()
    expected, manifest = make_pack(*extract(args.iso))
    actual = (args.pack/manifest['reader']).read_bytes()
    assert actual == expected
    assert json.loads((args.pack/'ranges.json').read_bytes()) == json.loads(json.dumps(manifest))
    print('all model slots and decoded payloads verified:', verify(actual, manifest))
