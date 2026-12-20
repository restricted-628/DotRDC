#!/usr/bin/env python3
"""Encode the local title/menu as headerless, sector-sized native PVR payloads."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import dotr_rh2


def spread(value):
    result = 0
    for bit in range(10):
        result |= ((value >> bit) & 1) << (bit * 2)
    return result


def twiddle(words, width, height):
    assert len(words) == width * height
    assert width > 0 and not width & (width - 1)
    assert height > 0 and not height & (height - 1)
    side = min(width, height)
    output = bytearray(width * height * 2)
    for y in range(height):
        for x in range(width):
            index = (spread(y % side) | spread(x % side) << 1)
            index += (x // side + y // side) * side * side
            struct.pack_into('<H', output, index * 2, words[y * width + x])
    return bytes(output)


def write_changed(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def build(source, out):
    raw = source.read_bytes()
    records = dotr_rh2.records(raw)
    assert (records[0].width, records[0].height) == (640, 448)
    assert (records[1].width, records[1].height) == (256, 256)
    palettes = []
    rasters = []
    color_counts = []
    for bank, record in enumerate(records[:2]):
        rgba = dotr_rh2.rgba_pixels(raw, record, True, True, False)
        palette = []
        lookup = {}
        indices = bytearray()
        for i in range(0, len(rgba), 4):
            r, g, b, a = rgba[i:i+4]
            # Retain the established menu alpha mask, and all source RGB bits.
            a = 255 if bank == 0 or a >= 128 else 0
            color = (a << 24) | (r << 16) | (g << 8) | b
            if color not in lookup:
                lookup[color] = len(palette)
                palette.append(color)
            indices.append(lookup[color])
        assert len(palette) <= 256
        color_counts.append(len(palette))
        palettes.extend(palette + [0] * (256 - len(palette)))
        rasters.append(indices)
    palette_bytes = struct.pack('<512I', *palettes)
    write_changed(out / 'disc/ASSETS/COLORS.PAL', palette_bytes)
    entries = []
    rows = []
    # Exact coverage of 640x448 with six native power-of-two rectangles.
    tiles = [(x, y, w, h) for y, h in [(0, 256), (256, 128), (384, 64)]
             for x, w in [(0, 512), (512, 128)]]
    specs = [(f'TITLE{i}', 0, x, y, w, h) for i, (x, y, w, h) in enumerate(tiles)]
    specs.append(('MENU', 1, 0, 0, 256, 256))
    for name, bank, sx, sy, width, height in specs:
        record = records[bank]
        payload = bytearray(width * height)
        side = min(width, height)
        for y in range(height):
            for x in range(width):
                offset = (spread(y % side) | (spread(x % side) << 1))
                offset += (x // side + y // side) * side * side
                payload[offset] = rasters[bank][(sy+y) * record.width + sx+x]
        assert len(payload) % 2048 == 0
        crc = zlib.crc32(payload)
        write_changed(out / 'disc/ASSETS' / (name + '.PVR'), payload)
        entries.append(dict(name=name, format='PAL8', palette_bank=bank, width=width, height=height,
                            source_record=bank, source_x=sx, source_y=sy,
                            bytes=len(payload), sectors=len(payload)//2048, crc32=f'{crc:08x}',
                            sha256=hashlib.sha256(payload).hexdigest(), header_bytes=0, twiddled=True))
        rows.append(f'    {{"/cd/ASSETS/{name}.PVR", {len(payload)}u, 0x{crc:08x}u, {width}, {height}, {sx}, {sy}, {bank}}},')
    header = ['/* Generated native PAL8 assets. */', '#pragma once',
              '#define GAME_TEXTURE_COUNT 7', '#define TITLE_TILE_COUNT 6', '#define MENU_TEXTURE_INDEX 6',
              '#define GAME_PALETTE_BYTES 2048u', f'#define GAME_PALETTE_CRC 0x{zlib.crc32(palette_bytes):08x}u',
              'typedef struct title_asset { const char *path; unsigned bytes, crc, width, height, x, y, bank; } title_asset_t;',
              'static const title_asset_t title_assets[GAME_TEXTURE_COUNT] = {', *rows, '};']
    write_changed(out / 'generated/title_assets.h', ('\n'.join(header)+'\n').encode())
    manifest = dict(source=str(source), source_sha256=hashlib.sha256(raw).hexdigest(), textures=entries,
                    palette=dict(file='COLORS.PAL', format='ARGB8888', bytes=len(palette_bytes),
                                 crc32=f'{zlib.crc32(palette_bytes):08x}', colors_per_bank=color_counts),
                    game_texture_bytes=sum(entry['bytes'] for entry in entries),
                    color_quantization=False, menu_alpha='binary threshold 128, as in previous renderer')
    write_changed(out / 'textures.json', (json.dumps(manifest, indent=2)+'\n').encode())
    print('PVR assets: 6 title tiles + menu PAL8, 344 KiB texture bytes + 2 KiB palettes; no color quantization')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('texetc', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.texetc, args.output)
