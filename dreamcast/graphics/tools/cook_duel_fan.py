"""Cook the two bilinear cells shared by the shrink/restore board overlays."""
import argparse
from pathlib import Path

from cook_duel_panels import twiddled
from cook_practice import ELF
from cook_tutorial_curse import ARCHIVE_SHA
from monster_inventory import Iso, digest, extent
from rh2_surface import raster


def cook(path):
    with path.open("rb") as f:
        disc = Iso(f)
        if digest(disc.read(*disc.find("SLUS_205.15"))) != ELF:
            raise ValueError("unexpected executable")
        archive = disc.read(*disc.find("DATA/TEXEFF.MRG"))
    if digest(archive) != ARCHIVE_SHA:
        raise ValueError("unexpected effect archive")
    record = extent(archive, 54528, 9088)  # category 4, member 6
    if digest(record) != "8f7691b8c9c943f819e1477f2ea315f1917c18b81c489c2198152a06ebfb0e29":
        raise ValueError("unexpected effect texture")
    atlas = raster(record, 128, 64)
    out = bytearray(4096)
    for cell in range(2):
        for y in range(32):
            for x in range(32):
                src = 2 * twiddled(x, cell * 32 + y, 64)
                dst = cell * 2048 + 2 * twiddled(x, y, 32)
                out[dst:dst+2] = atlas[src:src+2]
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("disc", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    data = cook(args.disc)
    args.output.write_bytes(data)
    print(digest(data))
