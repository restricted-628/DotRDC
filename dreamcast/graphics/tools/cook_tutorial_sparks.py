"""Cook the C604 point-sampled spark cell from the verified DUELFX pack."""

import argparse
from hashlib import sha256
import json
from pathlib import Path

SOURCE_SHA = "d1e3ddb6ca8f0eee4d438afc867eaed539ed3a753315e85c5aed789de479a46d"
LEFT, TOP, SIZE = 176, 64, 32
ORIGINAL_START, ORIGINAL_COUNT = 48, 33
TINT_FIRST, TINT_COUNT = 224, 31
PALETTE_BYTES = TINT_COUNT * 4
SECTOR = 2048
TEXEL_OFFSET = SECTOR


def twiddle(x, y, bits):
    return sum((((x >> b) & 1) * 2 + ((y >> b) & 1)) << (2 * b) for b in range(bits))


def cook(source):
    raw = source.read_bytes()
    if sha256(raw).hexdigest() != SOURCE_SHA:
        raise ValueError("unexpected DUELFX pack")

    palette = [raw[i * 4:i * 4 + 4] for i in range(ORIGINAL_COUNT)]
    if palette[:2] != [b"\x00\x00\x00\x00", b"\x00\x00\x00\xff"]:
        raise ValueError("unexpected shared transparent and black entries")

    tinted = bytearray()
    for blue, green, red, alpha in palette[2:]:
        # Source GS MODULATE saturates each channel before additive alpha.
        tinted.extend((blue * 0x60 // 128, green * 0x50 // 128,
                       min(255, red * 0xb0 // 128), alpha))

    texels = bytearray(SIZE * SIZE)
    for y in range(SIZE):
        for x in range(SIZE):
            source_index = raw[SECTOR + twiddle(LEFT + x, TOP + y, 8)]
            if not ORIGINAL_START <= source_index < ORIGINAL_START + ORIGINAL_COUNT:
                raise ValueError("unexpected spark color index")
            texels[twiddle(x, y, 5)] = source_index if source_index < 50 else source_index - 50 + TINT_FIRST
    return bytes(tinted).ljust(SECTOR, b"\0") + bytes(texels).ljust(SECTOR, b"\0")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("duelfx", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    data = cook(args.duelfx)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELSPRK.PVR").write_bytes(data)
    manifest = {
        "file": "UI/DUELSPRK.PVR",
        "bytes": len(data),
        "sha256": sha256(data).hexdigest(),
        "source": {"file": "UI/DUELFX.PVR", "sha256": SOURCE_SHA, "xywh": [LEFT, TOP, SIZE, SIZE]},
        "palette": {"bank": 3, "relative_first": TINT_FIRST, "count": TINT_COUNT,
                    "offset": 0, "bytes": PALETTE_BYTES,
                    "stored_bytes": SECTOR, "sha256": sha256(data[:PALETTE_BYTES]).hexdigest()},
        "texture": {"offset": TEXEL_OFFSET, "bytes": SIZE * SIZE, "width": SIZE,
                    "height": SIZE, "format": "pal8-twiddled", "filter": "point",
                    "stored_bytes": SECTOR, "sha256": sha256(data[TEXEL_OFFSET:TEXEL_OFFSET+SIZE*SIZE]).hexdigest()},
    }
    (args.output / "duel-spark.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
