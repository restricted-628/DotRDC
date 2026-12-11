"""Cook the extra C509/C547 cells for a single active homing effect.

The existing DUELMOTE, DUELHIT and DUELNUM owners supply the other cells.
A 64x64 surface followed by twelve 32x32 surfaces is one exact 32 KiB read.
"""
import argparse
import struct
from pathlib import Path

from cook_duel_panels import twiddled
from cook_practice import ELF
from cook_tutorial_curse import ARCHIVE_SHA
from monster_inventory import Iso, digest, extent, words
from rh2_surface import twiddled_indices


PINS = {
    0: "a30ec3ccad578404daf353f960668127a006cac967d7679c43b7a8099fc99dcb",
    7: "12a0476472d154b0da0aa5d1e8fbffea9477b07f89c6ed5162b9f19d096295c7",
    13: "4bfbb3055db4ee389a40d21043822c70c6a2273d7d15a2e41faa06de3b62da77",
    15: "5a7f6cd351d260c8aeb2f039eb49ecb38e6fc23a45016d652f69fcbf97b0b6af",
}


def records(path):
    with path.open("rb") as f:
        disc = Iso(f)
        if digest(disc.read(*disc.find("SLUS_205.15"))) != ELF:
            raise ValueError("unexpected executable")
        raw = disc.read(*disc.find("DATA/TEXEFF.MRG"))
    if digest(raw) != ARCHIVE_SHA:
        raise ValueError("unexpected effect archive")
    result = {}
    offset = 0
    for i in range(16):
        size, = words(raw, offset+8, 1)
        record = bytes(extent(raw, offset, size))
        if i in PINS:
            if digest(record) != PINS[i]:
                raise ValueError(f"unexpected category 4 member {i}")
            result[i] = record
        offset += size
    return result


def cook(path):
    inputs = records(path)
    data, palette = {}, {}
    for i, raw in inputs.items():
        tex0, = struct.unpack_from("<Q", raw, 48)
        w, h = 1 << (tex0 >> 26 & 15), 1 << (tex0 >> 30 & 15)
        data[i] = twiddled_indices(raw, w, h), min(w, h)
        off, length = words(raw, 24, 2)
        if length != 608:
            raise ValueError("not a 16-bit CLUT")
        colors = struct.unpack_from("<256H", raw, off+96)
        palette[i] = []
        for index in range(256):
            c = colors[(index & ~24) | (index & 8) << 1 | (index & 16) >> 1]
            palette[i].append((c & 0x83e0) | (c & 31) << 10 | (c >> 10 & 31))

    def cell(i, x0, y0, width, side):
        out = bytearray(2*side*side)
        for y in range(side):
            for x in range(side):
                u, v = x0+min(x,width-1), y0+y
                source = i
                if i == 13 and v >= 128:
                    # Real region clamp, not wrap at TEX0.TH. For the single
                    # C547 request set, SzText loads sheet 15 immediately after
                    # 13. Its first indexed page is addressed using 13's CLUT.
                    source, v = 15, v-128
                    if not (u<128 and v<64):
                        raise ValueError("out of the verified following page")
                indices, pitch = data[source]
                color = palette[i][indices[twiddled(u,v,pitch)]]
                struct.pack_into("<H",out,2*twiddled(x,y,side),color)
        return out

    return b"".join([cell(7,0,0,64,64),
                     *(cell(0,(n%4)*32,32,32,32) for n in (6,7)),
                     *(cell(13,(n//4)*20,64+(n%4)*32,20,32) for n in range(10))])


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("disc",type=Path)
    p.add_argument("output",type=Path)
    args = p.parse_args()
    payload = cook(args.disc)
    args.output.write_bytes(payload)
    print(len(payload),digest(payload))
