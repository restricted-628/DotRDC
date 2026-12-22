"""Cook the C500 lightning, ring and spark crops from the verified DUELFX input."""

import argparse
from hashlib import sha256
import json
from pathlib import Path

from cook_tutorial_sparks import ORIGINAL_COUNT, ORIGINAL_START, SECTOR, SOURCE_SHA, TINT_FIRST, twiddle

SIZE = 128
# Last two fields select edge behavior and the source-modulated palette.
VIEWS = (
    ("bolt0", 10, 0, 44, 128, 1, 0, True, True),
    ("bolt1", 54, 0, 44, 128, 47, 0, True, True),
    ("ring", 142, 0, 32, 64, 93, 1, True, False),
    ("spark", 208, 64, 32, 32, 93, 67, False, False),
)


def cook(source):
    raw = source.read_bytes()
    if sha256(raw).hexdigest() != SOURCE_SHA:
        raise ValueError("unexpected DUELFX pack")
    texture = bytearray([ORIGINAL_START]) * (SIZE * SIZE)
    occupied = set()
    for name, x, y, w, h, u, v, linear, tint in VIEWS:
        # Supply a duplicate edge for each linear tap touching a crop
        # boundary. The full-height bolts clamp vertically in hardware.
        first = -1 if linear else 0
        for row in range(max(first, -v), min(h + 1, SIZE - v)):
            for col in range(first, w + 1):
                sx = x + (min(w - 1, max(0, col)) if linear else col)
                sy = y + (min(h - 1, max(0, row)) if linear else row)
                index = raw[SECTOR + twiddle(sx, sy, 8)]
                if not ORIGINAL_START <= index < ORIGINAL_START + ORIGINAL_COUNT:
                    raise ValueError(f"unexpected {name} palette index")
                at = twiddle(u + col, v + row, 7)
                if at in occupied:
                    raise ValueError(f"overlapping {name} crop")
                occupied.add(at)
                texture[at] = index - 50 + TINT_FIRST if tint and index >= 50 else index
    return bytes(texture)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("duelfx", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    data = cook(args.duelfx)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELBOLT.PVR").write_bytes(data)
    manifest = {"file": "UI/DUELBOLT.PVR", "sha256": sha256(data).hexdigest(), "bytes": len(data),
                "source": SOURCE_SHA, "size": [SIZE, SIZE], "views": VIEWS}
    (args.output / "duel-bolt.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
