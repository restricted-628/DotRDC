"""Prepare the NTSC-U gallery for point sampling using per-picture PVR VQ books."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from disc_map import Iso
from effect_entries import image_reader

ROW_BYTES = 18432
ROWS = 871
SOURCE_SHA256 = "374d4361f2c0fe5fa7396f5d81f2448c2a097e5187e9d9a1d07f1297d8b0dfdc"


def spread(value):
    return sum(((value >> bit) & 1) << (2 * bit) for bit in range(7))


def index_order():
    order = [None] * (128 * 128)
    for y in range(128):
        local_y = y % 64
        for x in range(128):
            block = (local_y & ~15) * 128 + (x & ~15) * 2
            column_y = (((local_y & ~3) >> 1) + (local_y & 1)) & 7
            swap = ((local_y + 2) >> 2 & 1) * 4
            column_x = (x + swap) & 7
            byte = (local_y >> 1 & 1) + (x >> 2 & 2)
            source = (y // 64) * 8192 + block + column_y * 256 + column_x * 4 + byte
            order[spread(y) | (spread(x) << 1)] = source
    if sorted(order) != list(range(128 * 128)):
        raise ValueError("gallery swizzle is not a permutation")
    return order


def cook_row(row, order):
    if (len(row) != ROW_BYTES or row[:4] != b'RH2\0'
            or struct.unpack_from('<I', row, 8)[0] != 17424
            or struct.unpack_from('<8I', row, 16) != (96,144,240,608,848,16576,17424,0)
            or struct.unpack_from('<4H', row, 80) != (19,2,128,128)):
        raise ValueError("unsupported gallery row")
    palette = struct.unpack_from('<256H', row, 336)
    book = bytearray(2048)
    for index in range(256):
        csm1 = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
        word = palette[csm1]
        native = (word & 0x83e0) | ((word & 31) << 10) | ((word >> 10) & 31)
        struct.pack_into('<4H', book, index * 8, native, native, native, native)
    first = 848 + 96
    second = first + 8192 + 96
    indices = row[first:first+8192] + row[second:second+8192]
    return bytes(book) + bytes(indices[offset] for offset in order)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso', type=Path)
    parser.add_argument('new_directory', type=Path)
    args = parser.parse_args()
    with args.iso.open('rb') as stream:
        disc = Iso(stream)
        image_reader(disc.read(*disc.find('SLUS_205.15')))
        source = disc.read(*disc.find('DATA/PICTURE.MRG'))
    if len(source) != ROWS * ROW_BYTES or hashlib.sha256(source).hexdigest() != SOURCE_SHA256:
        raise ValueError("unrecognized NTSC-U gallery data")
    dest = args.new_directory
    if dest.exists():
        raise FileExistsError(dest)
    args.new_directory.parent.mkdir(parents=True, exist_ok=True)
    order = index_order()
    with tempfile.TemporaryDirectory(dir=dest.parent) as temp:
        staging = Path(temp) / 'gallery'
        staging.mkdir()
        whole = hashlib.sha256()
        rows = []
        with (staging / 'PICTURE.VQ').open('wb') as output:
            for row_id in range(ROWS):
                offset = row_id * ROW_BYTES
                row = source[offset:offset+ROW_BYTES]
                payload = cook_row(row, order)
                output.write(payload)
                whole.update(payload)
                rows.append(dict(row=row_id, offset=offset, crc32=zlib.crc32(payload),
                                 sha256=hashlib.sha256(payload).hexdigest()))
        manifest = dict(version=1, format='ARGB1555_VQ_POINT_256', logical_width=128,
                        logical_height=128, row_bytes=ROW_BYTES, rows=rows,
                        source_sha256=SOURCE_SHA256, sha256=whole.hexdigest())
        (staging / 'ranges.json').write_text(json.dumps(manifest, indent=2) + '\n')
        staging.rename(dest)


if __name__ == '__main__':
    main()
