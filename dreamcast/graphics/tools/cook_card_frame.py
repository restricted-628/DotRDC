"""Pack the memory-card frame, Maple A, save spiral and YES/NO glyphs in one PAL-independent surface."""
import argparse
import hashlib
from pathlib import Path
import math
import struct
import sys


sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from disc_map import Iso
from effect_entries import image_reader

SOURCE = "fc57de04e2597461c769d56cd7562bcefd28880a4bbccc6e14f923464fdea836"
ATLAS = 64
PAGE = 8192
RECORDS = {6: 1038176, 7: 1105616}


def source_index(data, record, x, y):
    """Read one index from the original 256-wide, page-sized GS transfers."""
    page = (y // 64) * 2 + x // 128
    x, y = x % 128, y % 64
    block = (y & ~15) * 128 + (x & ~15) * 2
    swizzled_y = (((y & ~3) >> 1) + (y & 1)) & 7
    swap = ((y + 2) >> 2 & 1) * 4
    byte = ((y >> 1) & 1) + ((x >> 2) & 2)
    offset = block + swizzled_y * 256 + ((x + swap) & 7) * 4 + byte
    return data[record + 1136 + page * (96 + PAGE) + 96 + offset]


def source_word(data, record, x, y):
    """Resolve a CSM1 color from its original index."""
    index = source_index(data, record, x, y)
    csm1 = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
    return struct.unpack_from("<H", data, record + 624 + 2*csm1)[0]


def interleave(x, y):
    addr = 0
    for bit in range(6):
        addr |= ((y >> bit) & 1) << (2*bit)
        addr |= ((x >> bit) & 1) << (2*bit+1)
    return addr


def areas(read):
    def icon(index):
        return struct.unpack("<5H", read(0x290080+10*index, 10))
    # Keep the contiguous 3-by-3 frame region including the unused center.
    first, last = icon(68), icon(76)
    yield "frame", (first[0], first[1], first[2], last[3], last[4]), (0, 0)
    for ch, at in zip("YESNO", ((0,40), (48,16), (15,40), (26,40), (43,40))):
        index = 74 + ord(ch) - ord("A")
        yield ch, struct.unpack("<5H", read(0x290b70+10*index, 10)), at


def maple_a_words(first_port):
    # Share the guide cooker's authenticated atlas decoder and button palette.
    from cook_duel_guide import MAPLE_PALETTE, maple_images

    glyph = maple_images(*(part.read_bytes() for part in first_port))["A"]
    colors = []
    for argb in MAPLE_PALETTE:
        alpha = 0x8000 if argb >> 24 >= 128 else 0
        rgb = [(((argb >> shift) & 255) * 31 + 127) // 255 for shift in (16, 8, 0)]
        colors.append(alpha | rgb[0] << 10 | rgb[1] << 5 | rgb[2])
    # Sample the first-port 22×22 art at the centers of the existing 16×16 slot.
    sample = [(2 * x + 1) * 22 // 32 for x in range(16)]
    for y, sy in enumerate(sample):
        for x, sx in enumerate(sample):
            yield x + 32, y, colors[glyph[sy][sx]]


def save_spiral_words():
    # Sample a tapered Archimedean curve, then pack centered crops of
    # increasing length in the free cells of the 64×64 atlas.
    stages = ((42, 30, 6, 44), (0, 32, 8, 74), (32, 30, 10, 132),
              (32, 16, 14, 191), (48, 0, 16, 241))
    turn = 2.15 * math.tau
    points = []
    for step in range(241):
        t = step / 240
        angle = t * turn
        radius = 0.35 + 5.75 * t
        points.append((7.5 + radius * math.cos(angle),
                       7.5 + radius * math.sin(angle), 0.64 + 0.49 * t))
    offsets = (-0.375, -0.125, 0.125, 0.375)
    for left, top, size, end in stages:
        start = (16 - size) // 2
        curve = points[:end]
        for i in range(size):
            for j in range(size):
                x, y = start + j, start + i
                coverage = sum(any((x + dx - px)**2 + (y + dy - py)**2 <= radius**2
                                   for px, py, radius in curve)
                               for dy in offsets for dx in offsets)
                word = 0
                if coverage >= 4:
                    shade = (31 * coverage + 8) // 16
                    word = 0x8000 | shade * 0x421
                if not (0 < i < size - 1 and 0 < j < size - 1) and word:
                    raise ValueError("save spiral stage clipped by its crop")
                yield left + j, top + i, word


def cook(iso_path, first_port):
    with iso_path.open("rb") as source:
        iso = Iso(source)
        read = image_reader(iso.read(*iso.find("SLUS_205.15")))
        data = iso.read(*iso.find("DATA/TEXSYS.MRG"))
    if hashlib.sha256(data).hexdigest() != SOURCE:
        raise ValueError("unexpected TEXSYS.MRG")
    output = bytearray(ATLAS*ATLAS*2)
    occupied = set()
    for name, (member, left, top, right, bottom), (dest_x, dest_y) in areas(read):
        if member not in RECORDS or not (0 <= left < right <= 256 and 0 <= top < bottom <= 256):
            raise ValueError(f"invalid source region {name}")
        for y in range(bottom-top):
            for x in range(right-left):
                dx, dy = dest_x+x, dest_y+y
                if dx >= ATLAS or dy >= ATLAS or (dx, dy) in occupied:
                    raise ValueError(f"overlapping or overflowing {name}")
                occupied.add((dx, dy))
                word = source_word(data, RECORDS[member], left+x, top+y)
                pvr = (word & 0x83e0) | ((word & 31) << 10) | ((word >> 10) & 31)
                struct.pack_into("<H", output, 2*interleave(dx,dy), pvr)
    for icon in (maple_a_words(first_port), save_spiral_words()):
        for x, y, word in icon:
            if (x, y) in occupied:
                raise ValueError("overlapping memory-card icon")
            occupied.add((x, y))
            struct.pack_into("<H", output, 2 * interleave(x, y), word)

    def texel(x, y):
        return struct.unpack_from("<H", output, 2*interleave(x, y))[0]
    for offset in (*range(14), *range(18,32)):
        for middle in range(15,18):
            if (texel(middle, offset) != texel(14, offset) or
                    texel(offset, middle) != texel(offset, 14)):
                raise ValueError("frame edge is not uniform along its stretch direction")
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("new_atlas", type=Path)
    parser.add_argument("--first-port", type=Path, nargs=2, required=True,
                        metavar=("ATLAS", "PROVENANCE"))
    args = parser.parse_args()
    result = cook(args.iso, args.first_port)
    with args.new_atlas.open("xb") as stream:
        stream.write(result)
