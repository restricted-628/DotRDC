"""Cook the point-sampled C604 numeral region from the authenticated DUELFX."""

import argparse
import json
from pathlib import Path

from cook_duel_panels import twiddled
from monster_inventory import digest


DUELFX_SHA = "d1e3ddb6ca8f0eee4d438afc867eaed539ed3a753315e85c5aed789de479a46d"
WIDTH, HEIGHT = 16, 256
FILE_NAME = "UI/DUELNUM.PVR"
SECTOR = 2048
PALETTE_BANK = 61
# Authored fixed U [0,10], animated V [0,208]. Keep the edge texels.
USED_WIDTH, USED_HEIGHT = 11, 209


def cook(source):
    if digest(source) != DUELFX_SHA:
        raise ValueError("unexpected DUELFX source")
    indices = sorted({source[SECTOR + twiddled(x, y, 256)]
                      for y in range(USED_HEIGHT) for x in range(USED_WIDTH)})
    if indices[0] != 48 or len(indices) > 16:
        raise ValueError("numeral palette cannot fit PAL4")
    index_map = {source_index: i for i, source_index in enumerate(indices)}
    colors = bytearray()
    for index in indices:
        b, g, r, a = source[(index - 48) * 4:(index - 47) * 4]
        colors.extend((b * 0x60 // 128, g * 0x50 // 128, min(255, r * 0xb0 // 128), a))

    pixels = bytearray(WIDTH * HEIGHT // 2)
    for y in range(USED_HEIGHT):
        for x in range(USED_WIDTH):
            index = source[SECTOR + twiddled(x, y, 256)]
            at = twiddled(x, y, WIDTH)
            pixels[at // 2] |= index_map[index] << (4 * (at & 1))
    members = [bytes(colors).ljust(SECTOR, b"\0"), bytes(pixels)]
    payload = b"".join(members)
    return payload, {
        "schema": "dotrdc-tutorial-numerals-v1", "file": FILE_NAME, "bytes": len(payload),
        "sha256": digest(payload), "duelfx_sha256": DUELFX_SHA,
        "size": [WIDTH, HEIGHT], "sampled_extent": [USED_WIDTH, USED_HEIGHT],
        "palette": {"bank": PALETTE_BANK, "source_indices": indices, "prefix_bytes": 64},
        "ranges": [{"role": role, "offset": i * SECTOR, "bytes": SECTOR, "sha256": digest(member)}
                   for i, (role, member) in enumerate(zip(("palette", "numerals"), members, strict=True))],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("duelfx", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    payload, manifest = cook(args.duelfx.read_bytes())
    path = args.output / FILE_NAME
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(payload)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
