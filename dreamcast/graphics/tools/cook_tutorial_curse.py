"""Cook the exact two C500 model cells from the NTSC-U effect archive."""

import argparse
import json
from pathlib import Path
import struct

from cook_duel_panels import twiddled
from cook_practice import ELF
from monster_inventory import Iso, digest, extent
from rh2_surface import raster


ARCHIVE_SHA = "3500384a115f8f7207b5ffdf9b793f3798363b4c7dcd40689d29a271a53b5209"
RECORD_SHA = "cc44fd63a4d1962492c4a348bdee99010ac4d32c6b58c6a9585882f12c67ac7a"
RECORD_OFFSET = 27264
RECORD_BYTES = 9088
OUTPUT = "UI/DUELCRS.PVR"
ORIGINS = (64, 96)
WIDTH, HEIGHT = 32, 64
SECTOR = 2048
PALETTE_BANK, PALETTE_FIRST = 3, 81
PALETTE_COLORS = 127


def cook(disc_path):
    with disc_path.open("rb") as file:
        disc = Iso(file)
        if digest(disc.read(*disc.find("SLUS_205.15"))) != ELF:
            raise ValueError("unexpected NTSC-U executable")
        archive = disc.read(*disc.find("DATA/TEXEFF.MRG"))
    if digest(archive) != ARCHIVE_SHA:
        raise ValueError("unexpected TEXEFF archive")
    record = extent(archive, RECORD_OFFSET, RECORD_BYTES)
    if digest(record) != RECORD_SHA:
        raise ValueError("unexpected TEXEFF category 4 texture 3")
    source = struct.unpack("<8192H", raster(record, 128, 64))

    cells = []
    for origin in ORIGINS:
        cell = [0] * (WIDTH * HEIGHT)
        for y in range(HEIGHT):
            for x in range(WIDTH):
                cell[twiddled(x, y, WIDTH)] = source[twiddled(origin + x, y, 64)]
        cells.append(cell)

    colors = sorted(set().union(*cells))
    if len(colors) != PALETTE_COLORS:
        raise ValueError("C500 palette count changed")
    indices = {value: PALETTE_FIRST + i for i, value in enumerate(colors)}
    # Match the existing DUELFX palette's ARGB1555 to ARGB8888 conversion.
    palette = b"".join(bytes(((word & 31) << 3, ((word >> 5) & 31) << 3,
                             ((word >> 10) & 31) << 3, (word >> 15) * 255))
                       for word in colors)
    images = [bytes(indices[word] for word in cell) for cell in cells]
    members = [palette.ljust(SECTOR, b"\0"), *images]
    if any(len(member) != SECTOR for member in members):
        raise ValueError("unexpected C500 staging extent size")
    payload = b"".join(members)
    return payload, {
        "schema": "dotrdc-tutorial-curse-v1",
        "file": OUTPUT,
        "bytes": len(payload),
        "sha256": digest(payload),
        "original": {"archive": "DATA/TEXEFF.MRG", "archive_sha256": ARCHIVE_SHA,
                     "category": 4, "id": 3, "offset": RECORD_OFFSET, "bytes": RECORD_BYTES,
                     "sha256": RECORD_SHA, "elf_sha256": ELF},
        "palette": {"bank": PALETTE_BANK, "first": PALETTE_FIRST,
                    "count": PALETTE_COLORS, "bytes": len(palette), "sha256": digest(palette)},
        "surfaces": [{"width": WIDTH, "height": HEIGHT, "source_x": x, "source_y": 0,
                      "layout": "twiddled PAL8", "filter": "bilinear", "clamp": "uv",
                      "argb1555_sha256": digest(struct.pack("<2048H", *cell))}
                     for x, cell in zip(ORIGINS, cells, strict=True)],
        "ranges": [{"role": role, "offset": i * SECTOR, "bytes": SECTOR, "sha256": digest(member)}
                   for i, (role, member) in enumerate(zip(("palette", "frame0", "frame1"), members,
                                                           strict=True))],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    payload, manifest = cook(args.disc)
    path = args.output / OUTPUT
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(payload)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
