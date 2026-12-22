"""Convert the authenticated name editor font data to one retained PAL4 atlas."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct

from cook_campaign_dialogue_pages import ELF, GLYPHS, image_reader, recipe
from cook_duel_panels import twiddled

TABLES = ((11, 12, 13), (14, 15, 16), (5, 6, 7))
SECTOR = 2048
CHUNK = 16384
CELL = 22
ASSET = "UI/CAMNAME.PVR"


def digest(data):
    return sha256(data).hexdigest()


def crop(read, code, advance, alphas):
    glyph = read(GLYPHS + code * 242, 242)
    rows = [[glyph[y * 11 + x // 2] >> (4 * (x & 1)) & 15 for x in range(advance)]
            for y in range(CELL)]
    ink = [(x, y) for y, row in enumerate(rows) for x, shade in enumerate(row) if alphas[shade]]
    if not ink:
        return 0, 0, 0, 0, b""
    left = min(x for x, _ in ink)
    top = min(y for _, y in ink)
    right = max(x for x, _ in ink) + 1
    bottom = max(y for _, y in ink) + 1
    pixels = bytes(shade if alphas[shade] else 0
                   for row in rows[top:bottom] for shade in row[left:right])
    return left, top, right - left, bottom - top, pixels


def pack_masks(masks, width, height):
    places = {}
    x = y = shelf_height = 0
    for mask in masks:
        w, h, _ = mask
        if x + w > width:
            x = 0
            y += shelf_height
            shelf_height = 0
        if y + h > height:
            return None
        places[mask] = (x, y)
        x += w
        shelf_height = max(shelf_height, h)
    return places


def encode(read):
    layout = struct.unpack("<9h", read(0x2999a0, 18))
    labels = [layout[i:i + 3] for i in range(0, len(layout), 3)]
    messages = [message for table in TABLES for message in table]
    messages.extend(row[2] for row in labels)
    decoded = {message: recipe(read, message) for message in messages}
    for table in TABLES:
        for message in table:
            if len(decoded[message]) != 6 or any(
                    len(row) != 5 or any(width != CELL for _, width in row)
                    for row in decoded[message]):
                raise ValueError(f"unexpected name grid message {message}")
    if any(len(decoded[message]) != 1 for _, _, message in labels):
        raise ValueError("unexpected footer wrapping")

    alphas, colors = read(0x2cfc70, 16), read(0x2cfca0, 16)
    if any(a > 128 for a in alphas) or alphas[0]:
        raise ValueError("unexpected font alpha")
    codes = sorted({glyph for rows in decoded.values() for row in rows for glyph in row})
    cropped = {glyph: crop(read, *glyph, alphas) for glyph in codes}
    masks = sorted({region[2:] for region in cropped.values() if region[2]},
                   key=lambda mask: (-mask[1], -mask[0], mask[2]))
    powers = (64, 128, 256, 512)
    for _, _, width, height in sorted((w * h, abs(w - h), w, h) for w in powers for h in powers):
        places = pack_masks(masks, width, height)
        if places is not None:
            break
    else:
        raise ValueError("name editor masks exceed the atlas budget")

    raster = bytearray(width * height // 2)
    for (w, h, pixels), (left, top) in places.items():
        for y in range(h):
            for x in range(w):
                index = twiddled(left + x, top + y, min(width, height))
                raster[index // 2] |= pixels[y * w + x] << (4 * (index & 1))

    regions = {}
    for glyph, (dx, dy, w, h, pixels) in cropped.items():
        u, v = places[(w, h, pixels)] if w else (0, 0)
        regions[glyph] = u, v, w, h, dx, dy
    # The live name glyph's white pass sets GS vertex RGB to 255.
    palette = bytes(channel for a, c in zip(alphas, colors, strict=True)
                    for channel in (*(min(255, c * 255 >> 7),) * 3, (a * 255 + 64) // 128))
    grid = [[[[regions[glyph] for glyph in row]
              for row in decoded[message]] for message in group] for group in TABLES]
    footer = [(x, y, [(*regions[glyph], glyph[1]) for glyph in decoded[message][0]])
              for x, y, message in labels]
    return bytes(raster), palette, width, height, grid, footer, regions



def extent(row):
    hexadecimal = ", ".join(f"0x{v:02x}" for v in bytes.fromhex(row["sha256"]))
    return f"{{ {row['offset']}, {row['bytes']}, {row['bytes']}, {{ {hexadecimal} }} }}"


def cbraces(value):
    if isinstance(value, (list, tuple)):
        return "{ " + ", ".join(cbraces(child) for child in value) + " }"
    return str(value)


def cook(executable, output):
    raw = executable.read_bytes()
    if digest(raw) != ELF:
        raise ValueError("unexpected name editor source executable")
    raster, palette, width, height, grid, footer, places = encode(image_reader(raw))
    if len(raster) % SECTOR:
        raise ValueError("texture payload must be sector aligned")

    output.mkdir(parents=True, exist_ok=True)
    chunks = [palette.ljust(SECTOR, b"\0")]
    chunks.extend(raster[i:i + CHUNK] for i in range(0, len(raster), CHUNK))
    package, ranges, at = b"".join(chunks), [], 0
    for data in chunks:
        ranges.append(dict(offset=at, bytes=len(data), sha256=digest(data)))
        at += len(data)
    asset = output / ASSET
    asset.parent.mkdir(exist_ok=True)
    asset.write_bytes(package)
    (output / "ranges.json").write_text(json.dumps(dict(
        schema="dotrdc-name-font-v1", path="/cd/" + ASSET, executable_sha256=ELF,
        bytes=len(package), sha256=digest(package), width=width, height=height,
        code_count=len(places), ranges=ranges), indent=2) + "\n")
    lines = [
        f"enum {{ NAME_FONT_W = {width}, NAME_FONT_H = {height}, NAME_FONT_BYTES = {len(package)} }};",
        "static const dotr_model_extent_t font_ranges[] = {",
        *(f"    {extent(row)}," for row in ranges),
        "};",
        "static const dotr_name_uv_t grid_uv[3][3][6][5] = {",
        *(f"    {cbraces(table)}," for table in grid),
        "};",
        "static const dotr_name_footer_t footer[] = {",
        *(f"    {{ {x}, {y}, {len(run)}, {cbraces([[glyph[:6], glyph[6]] for glyph in run])} }},"
          for x, y, run in footer),
        "};",
    ]
    (output / "campaign_name_font.inc").write_text("\n".join(lines) + "\n")
    print(digest(package), f"{width}x{height}", len(raster), f"{len(places)} distinct glyphs")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    cook(args.executable, args.output)
