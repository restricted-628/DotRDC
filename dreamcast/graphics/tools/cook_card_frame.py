"""Pack the retail memory-card frame, indicator and YES/NO glyphs in one PAL-independent surface."""
import argparse
import hashlib
from pathlib import Path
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
    for i, at in enumerate(((32,0), (48,0), (32,16))):
        yield f"indicator{i}", icon(190+i), at
    for ch, at in zip("YESNO", ((0,40), (48,16), (15,40), (26,40), (43,40))):
        index = 74 + ord(ch) - ord("A")
        yield ch, struct.unpack("<5H", read(0x290b70+10*index, 10)), at


def cook(iso_path):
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
    args = parser.parse_args()
    result = cook(args.iso)
    with args.new_atlas.open("xb") as stream:
        stream.write(result)
