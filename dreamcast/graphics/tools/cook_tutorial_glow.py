"""Cook C604's two clamped glow views and its first radial cell."""

import argparse
from hashlib import sha256
import json
from pathlib import Path

SLASH_FIRST = 81

from cook_tutorial_sparks import ORIGINAL_COUNT, ORIGINAL_START, SECTOR, SOURCE_SHA, TINT_FIRST, twiddle

# name, source x/y, visible width/height, native texture width
VIEWS = (
    ("rotated", 142, 0, 34, 64, 64),
    ("ring", 142, 0, 32, 64, 32),
    ("radial0", 176, 32, 32, 32, 32),
    ("slash", 142, 0, 34, 64, 64),
)


def cook(source):
    raw = source.read_bytes()
    if sha256(raw).hexdigest() != SOURCE_SHA:
        raise ValueError("unexpected DUELFX pack")
    views = []
    layout = []
    offset = 0
    for name, left, top, width, height, texture_width in VIEWS:
        pixels = bytearray([ORIGINAL_START]) * (texture_width * height)
        side = min(texture_width, height)
        bits = side.bit_length() - 1
        for y in range(height):
            for x in range(width):
                source_index = raw[SECTOR + twiddle(left + x, top + y, 8)]
                if not ORIGINAL_START <= source_index < ORIGINAL_START + ORIGINAL_COUNT:
                    raise ValueError(f"unexpected {name} color index")
                region = (x // side + y // side) * side * side
                index = region + twiddle(x % side, y % side, bits)
                remap = SLASH_FIRST if name == "slash" else TINT_FIRST
                pixels[index] = source_index if source_index < 50 else source_index - 50 + remap
        stored = (len(pixels) + SECTOR - 1) // SECTOR * SECTOR
        layout.append({"role": name, "source_xywh": [left, top, width, height],
                       "offset": offset, "bytes": len(pixels), "stored_bytes": stored,
                       "sha256": sha256(pixels).hexdigest(), "pvr_size": [texture_width, height]})
        views.append(bytes(pixels).ljust(stored, b"\0"))
        offset += stored

    # Separate the authored activation tint at cook time. Its 31 entries
    # occupy the same range the effect owner previously remapped at load.
    ring = bytes(index if index < TINT_FIRST else index - TINT_FIRST + SLASH_FIRST for index in views[1])
    layout.append({"role": "activation_ring", "source_xywh": layout[1]["source_xywh"],
                   "offset": offset, "bytes": len(ring), "stored_bytes": len(ring),
                   "sha256": sha256(ring).hexdigest(), "pvr_size": layout[1]["pvr_size"]})
    views.append(ring)
    # C514 clamps a 59-wide bilinear image. Extrude its right edge into
    # the five padding columns so the last sample cannot blend with zero.
    crest = bytearray(64 * 32)
    for y in range(32):
        for x in range(64):
            idx = raw[SECTOR + twiddle(176 + min(x, 58), y, 8)]
            if not ORIGINAL_START <= idx < ORIGINAL_START + ORIGINAL_COUNT:
                raise ValueError("unexpected field crest color index")
            crest[(x // 32) * 1024 + twiddle(x % 32, y, 5)] = idx
    layout.append({"role": "field_crest", "source_xywh": [176, 0, 59, 32],
                   "offset": sum(map(len, views)), "bytes": len(crest), "stored_bytes": len(crest),
                   "sha256": sha256(crest).hexdigest(), "pvr_size": [64, 32]})
    views.append(crest)
    return b"".join(views), layout


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("duelfx", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    data, layout = cook(args.duelfx)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELGLOW.PVR").write_bytes(data)
    manifest = {"file": "UI/DUELGLOW.PVR", "bytes": len(data), "sha256": sha256(data).hexdigest(),
                "source_sha256": SOURCE_SHA, "palette": "DUELSPRK.PVR bank 3 plus dynamic slash 81–111",
                "members": layout}
    (args.output / "duel-glow.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
