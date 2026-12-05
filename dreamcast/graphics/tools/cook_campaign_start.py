"""Extract the approved native Start glyph into one staged sector."""
import argparse
import json
from pathlib import Path
import struct

from cook_campaign_dialogue_pages import ELF, image_reader, sha
from cook_duel_guide import (
    BUTTON_CROPS, GUIDE_TEXTURE_SHA, MAPLE_PALETTE, crop, guide_rows, label_image, place,
)
from cook_duel_panels import twiddled

PATH = "UI/CAMSTART.PVR"


def cook(executable, guide, output):
    raw, source = executable.read_bytes(), guide.read_bytes()
    if sha(raw) != ELF or sha(source) != GUIDE_TEXTURE_SHA:
        raise ValueError("unexpected Start glyph inputs")
    read = image_reader(raw)
    rows = guide_rows(read)
    guide_ids = sorted({msg for row in rows for _, msg, _, _ in row if msg is not None})
    crops = {message: crop(message, label_image(read, message, 44)[0]) for message in guide_ids}
    crops.update({message: crop(message, label_image(read, message, 84)[0]) for message in range(0x47, 0x51)})
    rects, width, height = place({**BUTTON_CROPS, **crops})
    x0, y0, w, h, _, _ = rects["START"]
    if (w, h) != (19, 18):
        raise ValueError("unexpected native Start extent")

    tile = bytearray(32 * 32 // 2)
    for y in range(h):
        for x in range(w):
            at = twiddled(x0 + x, y0 + y, min(width, height))
            index = source[at // 2] >> (4 * (at & 1)) & 15
            to = twiddled(x, y, 32)
            tile[to // 2] |= index << (4 * (to & 1))
    sector = (struct.pack("<16I", *MAPLE_PALETTE) + tile).ljust(2048, b"\0")
    path = output / PATH
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(sector)
    result = dict(path="/cd/" + PATH, bytes=len(sector), sha256=sha(sector),
                  guide_sha256=GUIDE_TEXTURE_SHA, source_rect=[x0, y0, w, h],
                  width=32, height=32, palette_bytes=64, texture_bytes=len(tile))
    (output / "start-ranges.json").write_text(json.dumps(result, indent=2) + "\n")
    print(result["sha256"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("guide", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    cook(args.executable, args.guide, args.out)
