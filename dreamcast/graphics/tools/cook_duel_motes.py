"""Build C523's sixteen clamped sprite views from the supplied NTSC-U disc."""
import argparse
from pathlib import Path

from cook_duel_panels import twiddled
from cook_practice import ELF
from cook_tutorial_curse import ARCHIVE_SHA
from monster_inventory import Iso, digest, extent
from rh2_surface import raster

# record, sha256, width per frame, frame count; height is 32 for both sheets.
SHEETS = (
    (1, "265bd7ae4bd2da5cabe451bfde100f51a60d040b6af9726842aa7d9f7ff61dcc", 24, 10),
    (0, "a30ec3ccad578404daf353f960668127a006cac967d7679c43b7a8099fc99dcb", 32, 6),
)


def cook(path):
    with path.open("rb") as f:
        disc = Iso(f)
        if digest(disc.read(*disc.find("SLUS_205.15"))) != ELF:
            raise ValueError("unexpected executable")
        archive = disc.read(*disc.find("DATA/TEXEFF.MRG"))
    if digest(archive) != ARCHIVE_SHA:
        raise ValueError("unexpected effect archive")
    out = bytearray()
    for index, expected, width, count in SHEETS:
        record = extent(archive, 9088 * index, 9088)
        if digest(record) != expected:
            raise ValueError("unexpected texture record")
        source = raster(record, 128, 64)
        for i in range(count):
            x0, y0 = width*(i % (128//width)), 32*(i // (128//width))
            cell = bytearray(2048)
            for y in range(32):
                for x in range(32):
                    src = 2*twiddled(x0+min(x,width-1),y0+y,64)
                    dst = 2*twiddled(x,y,32)
                    cell[dst:dst+2] = source[src:src+2]
            out.extend(cell)
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = cook(args.disc)
    args.output.write_bytes(data)
    print(digest(data))
