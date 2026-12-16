"""Build one direct-upload sector for B540's bilinear sword-trail texture."""
import argparse
import struct
from pathlib import Path

from cook_duel_panels import twiddled
from cook_practice import ELF
from cook_tutorial_curse import ARCHIVE_SHA
from monster_inventory import Iso, digest
from rh2_surface import raster


def effect_atlas(path):
    with path.open("rb") as file:
        disc = Iso(file)
        if digest(disc.read(*disc.find("SLUS_205.15"))) != ELF:
            raise ValueError("wrong executable")
        archive = disc.read(*disc.find("DATA/TEXEFF.MRG"))
    if digest(archive) != ARCHIVE_SHA:
        raise ValueError("wrong effect texture archive")
    offset = 0
    for _ in range(16):  # LkInitTex2 requests category 4, zero-based ID 15
        if archive[offset:offset+4] != b"RH2\0":
            raise ValueError("missing RH2 member")
        size, = struct.unpack_from("<I", archive, offset+8)
        record = archive[offset:offset+size]
        offset += size
    if digest(record) != "5a7f6cd351d260c8aeb2f039eb49ecb38e6fc23a45016d652f69fcbf97b0b6af":
        raise ValueError("wrong sword-trail texture")
    return raster(record, 256, 256)


def cook(path):
    atlas = effect_atlas(path)
    # Authored U=142..173, V=84 maps to U=6..37, V=4. Keep real
    # neighbours on every side. 64x16 ARGB1555 is one complete GD sector.
    surface = bytearray(2048)
    for y in range(16):
        for x in range(64):
            src = 2 * twiddled(136+x,80+y,256)
            dst = 2 * twiddled(x,y,16)
            surface[dst:dst+2] = atlas[src:src+2]
    if digest(surface) != "8f1c1cb5ab4b0094435321eb95ba0d6c27f0b6e5bc583c85ed4561481727e8a4":
        raise ValueError("unexpected Dreamcast texture payload")
    return surface


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    surface = cook(args.disc)
    args.output.write_bytes(surface)
    print(f"{len(surface)} bytes, SHA-256 {digest(surface)}")
