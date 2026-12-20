#!/usr/bin/env python3
"""Prepare retail card names and the map's leader miniatures."""
import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path

from build_pvr_assets import dotr_rh2, twiddle, write_changed
from extract_data import ELF_SHA
from maple_controls import ASCII

PICMINI_SHA = '9524d421606bbb1ae3758d148938def8403b35576c026317a25267b4146177ca'


def build(executable, disc, out):
    elf = executable.read_bytes()
    assert hashlib.sha256(elf).hexdigest() == ELF_SHA
    base = struct.unpack_from('<I', elf, 28)[0]
    stride, count = struct.unpack_from('<HH', elf, 42)
    segments = [struct.unpack_from('<8I', elf, base + i * stride) for i in range(count)]

    def load(address, layout):
        for kind, offset, start, _, size, *_ in segments:
            if kind == 1 and start <= address and address + struct.calcsize(layout) <= start + size:
                return struct.unpack_from(layout, elf, offset + address - start)[0]
        raise ValueError(hex(address))

    def message_offset(index):
        return load(0x2d19d0 + index * 4, '<I')

    def glyphs(offset, limit=256, depth=0):
        assert depth < 16
        while limit > 0:
            word = load(0x2d49d4 + offset * 2, '<H')
            code = word & 0x1fff
            if word & 0x4000:
                assert limit >= 2
                offset += 1
                limit -= 1
                word = load(0x2d49d4 + offset * 2, '<H')
                yield from glyphs(message_offset(word & 0x3fff) + (code >> 6), code & 63, depth + 1)
            else:
                yield code
            if word & 0x8000:
                return
            offset += 1
            limit -= 1

    alphabet = {v: k for k, v in ASCII.items() if k != '\n'}
    alphabet.update({143:'1', 144:'2', 145:'3', 149:'7', 152:'0', 155:'#', 158:'&', 361:'Alpha'})
    names = [''.join(alphabet[code] for code in glyphs(message_offset(0x140 + card)))
             for card in range(854)]
    assert names[0] == 'Blue-Eyes White Dragon' and names[34] == 'Twin-Headed Behemoth'

    source = (disc / 'DATA/PICMINI.MRG').read_bytes()
    assert hashlib.sha256(source).hexdigest() == PICMINI_SHA
    leader_count = 683
    miniature_bytes = 2048
    checksums, atlas = [], bytearray()
    for card, record in enumerate(dotr_rh2.records(source)[:leader_count]):
        assert (record.offset, record.width, record.height) == (card * 4096, 40, 33 if card == 52 else 32)
        rgba = dotr_rh2.rgba_pixels(source, record, False, True, True)
        raster = []
        for y in range(32):
            for x in range(32):
                # Keep the whole 40x32 image. The PVR quad restores its aspect.
                p = 4 * (((y * record.height + record.height // 2) // 32) * 40 + (x * 40 + 20) // 32)
                r, g, b, _ = rgba[p:p+4]
                raster.append(0x8000 | (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3))
        tile = twiddle(raster, 32, 32)
        assert len(tile) == miniature_bytes
        atlas.extend(tile)
        checksums.append(zlib.crc32(tile))
    assert len(checksums) == leader_count
    write_changed(out / 'disc/ASSETS/MAPLEAD.PVR', atlas)
    header = '#pragma once\n#include <stdint.h>\n'
    header += 'static const char *const campaign_card_names[] = {\n'
    header += ''.join(f'    {json.dumps(name)},\n' for name in names) + '};\n'
    header += f'#define MAP_LEADER_BYTES {miniature_bytes}\n#define MAP_LEADER_FILE_BYTES {len(atlas)}\n'
    header += 'static const uint32_t map_leader_crc[] = {\n'
    header += ''.join(f'    0x{crc:08x}u,\n' for crc in checksums) + '};\n'
    write_changed(out / 'generated/campaign_deck_assets.h', header.encode())
    print(f'DECK ASSETS {len(names)} names, {leader_count} leader portraits, {miniature_bytes} bytes per portrait')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('disc', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    build(args.executable, args.disc, args.out)
