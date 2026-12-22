"""Repack native card dialogs with Dreamcast copy in the original DotR font."""

import argparse
from hashlib import sha256
import json
from pathlib import Path


RETAIL_PACK = {
    "ranges.json": "f4b86806e9128332a762ac1d1b775eb44284914390cf1f123a20ae44af608917",
    "CARDTEXT.PVR": "9511c06a8ef6ad99bc21fc9e06520f123dec975624c412e95de20463f338d611",
    "palettes.bin": "83a63edd370580327412234ebf17e9772b5601257431bb0e2978e3929d8cdfcf",
}
FONT_SHA256 = "5259813b638b329299de3923f96a0a166b41ae7715c89b5efc5f91842ce2f534"
GLYPHS = {c: 86 + i for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZ")}
GLYPHS.update({c: 115 + i for i, c in enumerate("abcdefghijklmnopqrstuvwxyz")})
GLYPHS.update({" ": 112, ".": 164, "!": 153, "?": 337})

CHECKING = ("Checking VMU...", "Do not remove the VMU.")
NO_VMU = ("No VMU detected.", "Insert a VMU and try again.")
CORRUPT = ("The VMU data is corrupted.", "Try another VMU.")
NO_SPACE = ("There is not enough free space on the VMU.",)
NO_SAVE = ("There is no save data on the VMU.",)
LOAD = ("Loading...", "Do not remove the VMU", "or turn off the Dreamcast.")
SAVE = ("Saving...", "Do not remove the VMU", "or turn off the Dreamcast.")
UNFORMATTED = ("The VMU is not formatted.", "Format this VMU?")
FORMATTING = ("Formatting VMU...", "Do not remove the VMU", "or turn off the Dreamcast.")
COPY = {
    0x9B2: CHECKING, 0x9B3: CHECKING,
    0x9B5: NO_VMU, 0x9B6: NO_VMU,
    0x9B8: CORRUPT, 0x9B9: CORRUPT,
    0x9BA: NO_SPACE, 0x9BD: NO_SPACE,
    0x9BB: (*NO_SPACE, "Try another VMU or delete unneeded data.",
            "Press a button to start the game anyway."),
    0x9BF: NO_SAVE, 0x9C1: NO_SAVE,
    0x9C3: LOAD, 0x9C4: LOAD,
    0x9C5: ("Loading...", "Do not remove either VMU", "or turn off the Dreamcast."),
    0x9C9: ("Save?",),
    0x9CA: UNFORMATTED, 0x9CB: UNFORMATTED,
    0x9CE: FORMATTING, 0x9CF: FORMATTING,
    0x9D0: ("VMU formatting complete.",),
    0x9D1: ("VMU formatting complete.",),
    0x9D2: ("VMU formatting failed.",),
    0x9D3: ("VMU formatting failed.",),
    0x9D4: SAVE, 0x9D5: SAVE,
    0x9D6: ("Saving...", "Do not remove either VMU", "or turn off the Dreamcast."),
    0x9D7: ("Save complete.",),
    0x9D8: ("Save failed.",),
    0x9D9: ("This slot already contains a save.", "Overwrite this save?"),
    0x9DA: ("Load complete.", "Do not remove either VMU while trading."),
    0x9DB: ("Save failed.", "A VMU was removed while trading."),
}


def checked(path, digest):
    data = path.read_bytes()
    if sha256(data).hexdigest() != digest:
        raise ValueError(f"unexpected asset {path}")
    return data


def raster(font, lines):
    glyph_width = 12
    glyph_height = 22
    row_bytes = max(map(len, lines)) * glyph_width // 2
    rows = []
    for line in lines:
        codes = [GLYPHS[c] for c in line]
        for y in range(glyph_height):
            starts = [(c * glyph_height + y) * 11 for c in codes]
            row = b"".join(font[start:start + glyph_width // 2] for start in starts)
            rows.append(row.ljust(row_bytes, b"\0"))
    return b"".join(rows), row_bytes * 2, len(rows)


def twiddle(raw, width, height):
    tw = 1 << (width - 1).bit_length()
    # PAL4 uploads use exact sector-sized extents, including texture padding.
    th = max(1 << (height - 1).bit_length(), 4096 // tw)
    side = min(tw, th)
    morton = [sum(((x >> bit) & 1) << (bit * 2)
                  for bit in range(side.bit_length() - 1)) for x in range(side)]
    data = bytearray(tw * th // 2)
    for y in range(height):
        for x in range(width):
            pixel = y * width + x
            nibble = (raw[pixel // 2] >> (4 * (pixel % 2))) & 15
            tile = x // side + y // side
            address = tile * side * side + 2 * morton[x % side] + morton[y % side]
            data[address // 2] |= nibble << (4 * (address % 2))
    return data, tw, th


def cook(source, font_path, output):
    font = checked(font_path, FONT_SHA256)
    original = {name: checked(source / name, digest) for name, digest in RETAIL_PACK.items()}
    rows = {row["id"]: row for row in json.loads(original["ranges.json"])}
    rows[0x9C9] = {"id": 0x9C9, "jobs": [2]}
    if set(COPY) - rows.keys():
        raise ValueError("missing card dialog descriptors")
    package = bytearray()
    for message, row in sorted(rows.items()):
        if message in COPY:
            raw, w, h = raster(font, COPY[message])
            data, tw, th = twiddle(raw, w, h)
            row.update(w=w, h=h, texture_width=tw, texture_height=th, refs=[],
                       bytes=len(data), logical_sha256=sha256(raw).hexdigest(),
                       sha256=sha256(data).hexdigest())
        else:
            offset = row["offset"]
            data = original["CARDTEXT.PVR"][offset:offset + row["bytes"]]
        if len(data) % 2048:
            raise ValueError(f"unaligned card dialog {message:#x}")
        row["offset"] = len(package)
        package.extend(data)
    output.mkdir()
    (output / "CARDTEXT.PVR").write_bytes(package)
    (output / "palettes.bin").write_bytes(original["palettes.bin"])
    (output / "ranges.json").write_text(json.dumps([rows[message] for message in sorted(rows)], indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("font", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    cook(args.source, args.font, args.output)
