"""Pack two reel sheets and three repeating tile views for PVR."""
import argparse
import struct
from pathlib import Path

from monster_inventory import Iso, digest
from rh2_surface import twiddled_indices
from cook_gallery import spread
from cook_duel_physical_backs import ARCHIVE_SHA


def cook(data):
    if digest(data) != ARCHIVE_SHA:
        raise ValueError("unexpected NTSC-U TEXETC archive")
    textures = []
    for offset in (563200, 630640):
        row = data[offset:offset + 67440]
        if (row[:4] != b'RH2\0' or struct.unpack_from('<4H',row,80) != (19,2,256,256)
                or struct.unpack_from('<II',row,24) != (528,608)):
            raise ValueError("unexpected reel sheet")
        clut = struct.unpack_from('<256H', row, 624)
        book = bytearray()
        for i in range(256):
            c = clut[(i & ~24) | ((i & 8) << 1) | ((i & 16) >> 1)]
            color = (c & 0x83e0) | ((c & 31) << 10) | ((c >> 10) & 31)
            book.extend(struct.pack('<4H', *([color]*4)))
        textures.append(book + twiddled_indices(row,256,256))
    # Each VQ code represents one exact texel, repeated 2x2. Wrap the small
    # tiles in hardware rather than tessellating the repeating backgrounds.
    base = textures[0]
    for mask, ybase in ((63,0), (31,64), (15,64)):
        tile = bytearray(4096)
        for y in range(64):
            sy = (y & mask) | ybase
            if mask == 15:
                sy = 64 + (y & 3) if y < 4 else 67
            for x in range(64):
                sx = (x & mask) | (32 if mask == 15 else 0)
                tile[2*spread(x)+spread(y)] = base[2048+2*spread(sx)+spread(sy)]
        textures.append(base[:2048] + tile)
    return textures


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    if args.source.suffix.lower() == ".iso":
        with args.source.open("rb") as stream:
            disc = Iso(stream)
            source = disc.read(*disc.find("DATA/TEXETC.MRG"))
    else:
        source = args.source.read_bytes()
    textures = cook(source)
    package = b"".join(textures)
    args.out.mkdir(parents=True,exist_ok=True)
    (args.out/"SLOT.PVR").write_bytes(package)
    print(len(package),digest(package))
    for t in textures:
        print(len(t),digest(t))
