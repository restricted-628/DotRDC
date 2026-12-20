#!/usr/bin/env python3
"""Check payloads against source pixels using a recursive Morton decoder."""
import json
from pathlib import Path
import struct
import sys
import zlib
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from build_pvr_assets import dotr_rh2, twiddle


def coordinates(width, height):
    def square(x, y, side):
        if side == 1:
            yield x, y
        else:
            half = side // 2
            for dx, dy in [(0, 0), (0, half), (half, 0), (half, half)]:
                yield from square(x + dx, y + dy, half)
    side = min(width, height)
    for y in range(0, height, side):
        for x in range(0, width, side):
            yield from square(x, y, side)


assert struct.unpack('<8H', twiddle(list(range(8)), 4, 2)) == (0, 4, 1, 5, 2, 6, 3, 7)
assert struct.unpack('<8H', twiddle(list(range(8)), 2, 4)) == (0, 2, 1, 3, 4, 6, 5, 7)
out = Path(sys.argv[1])
manifest = json.loads((out / 'textures.json').read_text())
raw = Path(manifest['source']).read_bytes()
records = dotr_rh2.records(raw)
palette_bytes = (out / 'disc/ASSETS' / manifest['palette']['file']).read_bytes()
assert len(palette_bytes) == 2048
assert f'{zlib.crc32(palette_bytes):08x}' == manifest['palette']['crc32']
palette = struct.unpack('<512I', palette_bytes)
images = [dotr_rh2.rgba_pixels(raw, rec, True, True, False) for rec in records[:2]]
coverage = [bytearray(rec.width * rec.height) for rec in records[:2]]
for texture in manifest['textures']:
    record_index = texture['source_record']
    record = records[record_index]
    data = (out / 'disc/ASSETS' / (texture['name'] + '.PVR')).read_bytes()
    assert len(data) == texture['width'] * texture['height'] == texture['bytes']
    assert len(data) % 2048 == 0 and f'{zlib.crc32(data):08x}' == texture['crc32']
    assert texture['format'] == 'PAL8' and texture['palette_bank'] == record_index
    for index, (x, y) in zip(data, coordinates(texture['width'], texture['height'])):
        x += texture['source_x']; y += texture['source_y']
        assert x < record.width and y < record.height
        at = y * record.width + x
        assert coverage[record_index][at] == 0, 'overlapping tile'
        coverage[record_index][at] = 1
        r, g, b, a = images[record_index][at*4:at*4+4]
        expected_alpha = 255 if record_index == 0 or a >= 128 else 0
        argb = palette[texture['palette_bank'] * 256 + index]
        assert (argb >> 24, (argb >> 16) & 255, (argb >> 8) & 255, argb & 255) == (expected_alpha, r, g, b)
    print(f"PVR ASSET PASS: {texture['name']} exact source RGB, established alpha, Morton order and CRC")
assert all(all(image) for image in coverage), 'tile coverage has holes'
assert sum(t['bytes'] for t in manifest['textures']) == 352256
print('PVR ASSET PASS: complete non-overlapping 640x448 title and 256x256 menu; 344 KiB indices + 2 KiB palettes')
