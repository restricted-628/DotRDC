"""Cook shared C557/C612 flame and spark cells from the verified duel texture."""

import argparse
from hashlib import sha256
import json
from pathlib import Path

from cook_tutorial_sparks import ORIGINAL_COUNT, ORIGINAL_START, SECTOR, SOURCE_SHA, twiddle

SIZE = 128
# Each cell stores one border texel for the GS clamp-to-region linear taps.
VIEWS = (
    *[(128 + 32 * (i % 4), 192 + 32 * (i // 4), 32, 1 + 34 * (i % 3), 1 + 34 * (i // 3))
      for i in range(8)],
    (176, 96, 32, 69, 69),
    *[(240, 16 * i, 16, 103, 1 + 18 * i) for i in range(7)],
    (240, 112, 16, 1, 103),
)


def cook(source):
    raw = source.read_bytes()
    if sha256(raw).hexdigest() != SOURCE_SHA:
        raise ValueError("unexpected DUELFX pack")
    atlas = bytearray([ORIGINAL_START]) * (SIZE * SIZE)
    placed = set()
    for x, y, width, u, v in VIEWS:
        for row in range(-1, width + 1):
            for col in range(-1, width + 1):
                sx = x + min(width - 1, max(0, col))
                sy = y + min(width - 1, max(0, row))
                index = raw[SECTOR + twiddle(sx, sy, 8)]
                at = twiddle(u + col, v + row, 7)
                if at in placed or not ORIGINAL_START <= index < ORIGINAL_START + ORIGINAL_COUNT:
                    raise ValueError("invalid atlas placement or palette index")
                placed.add(at)
                atlas[at] = index
    return bytes(atlas)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("duelfx", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    data = cook(args.duelfx)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELHIT.PVR").write_bytes(data)
    manifest = {"file": "UI/DUELHIT.PVR", "sha256": sha256(data).hexdigest(), "bytes": len(data),
                "source": SOURCE_SHA, "size": [SIZE, SIZE], "views": VIEWS}
    (args.output / "duel-hit.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
