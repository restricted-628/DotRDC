"""Cook first-practice command and field labels from the verified retail disc."""
import argparse
import json
from pathlib import Path
import struct

from cook_card_frame import Iso
from cook_duel_panels import twiddled
from cook_practice import ELF
from monster_inventory import digest, image_reader
from prepare_duel_panel_layout import layout

PATH = "/cd/UI/DUELGUID.PVR"
MAPLE_ATLAS_SHA = "0b2db5c3d433bd1371032b336802e5a160a7151bcf6ecbe8c1e5bf11942fc6e5"
MAPLE_LAYOUT_SHA = "64ac11d5c57fd65acbeea4776327abd96a6a9f5d4c4dfbf9f3fe1bbaf7d58001"
GUIDE_TEXTURE_SHA = "c9fc6c0f099f7ac4439370dd9b48ed391e9ef4fa705208402bb16b6472bed89d"
MAPLE_PALETTE = (
    0, 0xFF25313E, 0xFFF0F3F6, 0xFFA4AFB9, 0xFFFFFFFF, 0x9010171E,
    0xFFD7333C, 0xFFFF8077, 0xFF266DCB, 0xFF7BBCFF, 0xFFDCAE16, 0xFFFFDF72,
    0xFF249D51, 0xFF78DB99, 0xFFD6DEE5, 0xFF16222E,
)
BUTTONS = {
    247: "Y", 248: "X", 249: "A", 250: "B", 255: "START", 256: "surrender",
    258: "L", 259: "R", 260: "release_L", 261: "release_R", 265: "up_down",
}


# Crop bounds derived from the pinned glyph art. These cells let the native
# build generate the layout from the retail ELF without the first-port files.
BUTTON_CROPS = {
    "A": (1, 1, 21, 21), "B": (1, 1, 21, 21), "X": (1, 1, 21, 21),
    "Y": (1, 1, 21, 21), "L": (1, 2, 21, 20), "R": (1, 2, 21, 20),
    "START": (1, 2, 20, 20), "release_L": (1, 2, 21, 21),
    "release_R": (1, 2, 21, 21), "up_down": (8, 3, 15, 19),
    "surrender": (1, 1, 22, 21),
}


def guide_rows(read):
    continuations = {184: "A", 192: "Y"}
    rows = []
    for i in range(21):
        row = []
        for j in range(4):
            code, message = struct.unpack("<2H", read(0x291180 + (4 * i + j) * 4, 4))
            # Maple crops already position each glyph in a 22px cell.
            # The high bits offset a different controller's artwork.
            icon = code & 1023
            if icon not in BUTTONS and icon != 1023:
                raise ValueError(f"unmapped retail guide icon {icon}")
            key = BUTTONS.get(icon)
            if (i, j) == (8, 3):
                # State 0x43 uses Up/Down for combo order and B to leave.
                if key is not None or message != 190:
                    raise ValueError("unexpected hand-cancel guide preimage")
                key, message = "B", 185
            elif key is None and message != 65535:
                # Ent and Ref continue the preceding A and Y actions.
                # Draw one Maple glyph per action, on the first line.
                expected = continuations.get(message)
                if not expected or not row or row[-1][0] != expected:
                    raise ValueError(f"guide {i} row {j} has no Maple button for {message}")
            row.append((key, message if message != 65535 else None, 0, 0))
        rows.append(row)
    return rows


def label_glyphs(read, message):
    def word(at):
        if not 0 <= at < (0x2F8DEC - 0x2D49D4) // 2:
            raise ValueError("message word outside retail table")
        return struct.unpack("<H", read(0x2D49D4 + 2 * at, 2))[0]

    def offset(message_id):
        if not 0 <= message_id < (0x2D49D4 - 0x2D19D0) // 4:
            raise ValueError("message ID outside retail table")
        return struct.unpack("<I", read(0x2D19D0 + 4 * message_id, 4))[0]

    newline = word(offset(0)) & 8191
    glyphs = []

    def trace(at, depth=0):
        if depth >= 8 or len(glyphs) >= 53:
            raise ValueError("guide label exceeds original line capacity")
        op = word(at)
        code = op & 8191
        if op & 0x4000:
            start = offset(word(at + 1) & 0x3FFF) + (code >> 6)
            remaining = code & 63
            while remaining:
                step = trace(start, depth + 1)
                if word(start + step - 1) & 0x8000:
                    break
                remaining -= step
                if remaining < 0:
                    raise ValueError("message reference ends inside an instruction")
                start += step
            return 2
        if code >= 369 or code == newline:
            raise ValueError(f"expected single-line guide text for message {message}")
        glyphs.append((code, 12 if op & 0x2000 else 22))
        return 1

    at = offset(message)
    for _ in range(53):
        step = trace(at)
        if word(at + step - 1) & 0x8000:
            break
        at += step
    else:
        raise ValueError("unterminated guide label")

    return glyphs


def label_image(read, message, limit):
    glyphs = [(read(0x2F8DEC + code * 242, 242), advance)
              for code, advance in label_glyphs(read, message)]
    width = sum(w for _, w in glyphs)
    if width <= 0:
        raise ValueError("empty guide label")
    scale = struct.unpack("<f", struct.pack("<f", limit / width))[0] if width > limit else 1.0
    # The stock rectangle truncates binary32 width*scale and center offset.
    f32 = lambda value: struct.unpack("<f", struct.pack("<f", value))[0]
    pixels_wide = int(f32(width * scale))
    center = int(f32((width >> 1) * scale))
    image = []
    for y in range(22):
        source = [glyph[y * 11 + x // 2] >> (4 * (x & 1)) & 15
                  for glyph, w in glyphs for x in range(w)]
        # Resample the point-filtered rectangle at each output pixel center.
        image.append(bytes(source[(2 * x + 1) * width // (2 * pixels_wide)]
                           for x in range(pixels_wide)))
    return image, center


def maple_images(atlas, provenance):
    if digest(atlas) != MAPLE_ATLAS_SHA or digest(provenance) != MAPLE_LAYOUT_SHA:
        raise ValueError("unexpected first-port Maple art inputs")
    meta = json.loads(provenance)
    width, height = meta["width"], meta["height"]
    if len(atlas) != width * height // 2 or meta["elf_sha256"] != ELF:
        raise ValueError("first-port atlas identity mismatch")

    def texel(x, y):
        index = twiddled(x, y, min(width, height))
        return (atlas[index // 2] >> (4 * (index & 1))) & 15

    images = {}
    for code, name in enumerate(("A", "B", "X", "Y", "L", "R", "START"), 6144):
        pos = meta["glyph_codes"].index(code)
        x0, y0 = 24 * (pos % (width // 24)), 24 * (pos // (width // 24))
        images[name] = [bytes(texel(x0 + x, y0 + y) for x in range(22)) for y in range(22)]

    def arrow(column, y, direction):
        image = [[0] * 22 for _ in range(22)]
        for i in range(4):
            for x in range(column - i, column + i + 1):
                image[y + direction*i][x] = 4
        return image

    for name in ("L", "R"):
        image = arrow(11, 17, 1)
        image[:17] = [images[name][min(21, y*22 // 17)] for y in range(17)]
        images["release_" + name] = image
    image = arrow(11, 3, 1)
    other = arrow(11, 18, -1)
    images["up_down"] = [bytes(max(a, b) for a, b in zip(row, other[y]))
                         for y, row in enumerate(image)]
    images["surrender"] = [
        bytes(images["L"][2*y][::2] + images["R"][2*y][::2]) if y < 11 else
        images["START"][2*(y-11)] for y in range(22)
    ]
    return images


def crop(name, pixels):
    # The original overlay font's palette makes indices 0–4 transparent.
    threshold = 5 if isinstance(name, int) else 1
    all_ink = [(x, y) for y, row in enumerate(pixels) for x, v in enumerate(row)
               if v >= threshold]
    return (min(x for x, _ in all_ink), min(y for _, y in all_ink),
            max(x for x, _ in all_ink) + 1, max(y for _, y in all_ink) + 1)


def place(crops):
    width = 256
    shelf_height = max(y1 - y0 for _, y0, _, y1 in crops.values())
    shelf_ends = []
    rects = {}
    for name, (x0, y0, x1, y1) in sorted(crops.items(), key=lambda item: item[1][0] - item[1][2]):
        w = x1 - x0
        shelf = next((i for i, end in enumerate(shelf_ends) if end + w <= width),
                     len(shelf_ends))
        if shelf == len(shelf_ends):
            shelf_ends.append(0)
        u, v = shelf_ends[shelf], shelf * shelf_height
        shelf_ends[shelf] += w
        rects[name] = (u, v, w, y1 - y0, x0, y0)

    height = max(8, 1 << (len(shelf_ends) * shelf_height - 1).bit_length())
    if height > 256:
        raise ValueError("guide atlas exceeds shared staging scratch")
    return rects, width, height


def pack(images, rects, width, height):
    raster = bytearray(width * height // 2)
    for name, pixels in images.items():
        u, v, w, h, x, y = rects[name]
        for row, values in enumerate(pixels[y:y + h], v):
            for col, index in enumerate(values[x:x + w], u):
                at = twiddled(col, row, min(width, height))
                raster[at // 2] |= index << (4 * (at & 1))
    return raster


def cook(read, out, buttons=None):
    rows = guide_rows(read)
    guide_ids = sorted({msg for row in rows for _, msg, _, _ in row if msg is not None})
    field_ids = range(0x47, 0x51)
    images = {}
    fields = {}
    for message in guide_ids:
        images[message], _ = label_image(read, message, 44)
    for message in field_ids:
        images[message], fields[message] = label_image(read, message, 84)
    crops = {**BUTTON_CROPS, **{name: crop(name, image) for name, image in images.items()}}
    rects, width, height = place(crops)
    length = width * height // 2
    if buttons is not None:
        if {name: crop(name, image) for name, image in buttons.items()} != BUTTON_CROPS:
            raise ValueError("first-port Maple crop mismatch")
        texture = pack({**buttons, **images}, rects, width, height)
        if digest(texture) != GUIDE_TEXTURE_SHA:
            raise ValueError("guide texture differs from the approved native payload")
        (out / "DUELGUID.PVR").write_bytes(texture)

    assets = [f"enum {{ DUEL_GUIDE_WIDTH = {width}, DUEL_GUIDE_HEIGHT = {height}, "
              f"DUEL_GUIDE_BYTES = {length} }};\n",
              "static const uint32_t duel_guide_button_palette[16] = {\n    " +
              ", ".join(f"0x{v:08x}u" for v in MAPLE_PALETTE) + "\n};\n"]
    (out / "duel_guide_assets.inc").write_text("".join(assets))
    (out / "duel_guide_extent.inc").write_text(
        "static const dotr_model_extent_t duel_guide_extent = {\n"
        f"    .logical_bytes = {length}, .stored_bytes = {length},\n"
        "    .sha256 = {" + ", ".join(f"0x{b:02x}" for b in bytes.fromhex(GUIDE_TEXTURE_SHA)) + "}\n};\n"
    )

    # The packed Start tile has its own caption under the triangle. Only
    # change the views, keeping the atlas bytes and action labels intact.
    u, v, *_ = rects["START"]
    rects["START"] = (u + 2, v, 16, 10, 3, 6)
    u, v, *_ = rects["surrender"]
    rects["surrender"] = (u, v, 21, 16, 1, 3)

    def tile(name):
        return "{" + ", ".join(map(str, rects[name] if name is not None else (0,) * 6)) + "}"

    lines = [layout(read, guide_only=True), "static const guide_row_t guide_rows[21][4] = {\n"]
    for row in rows:
        lines.append("    {" + ", ".join(f"{{{tile(a)}, {tile(b)}, {x}, {y}}}"
                                        for a, b, x, y in row) + "},\n")
    lines.append("};\nstatic const field_label_t field_labels[10] = {\n")
    for message in field_ids:
        lines.append(f"    {{{tile(message)}, {fields[message]}}},\n")
    lines.append("};\n")
    # Named views into the *same* packed Maple cells for prompts outside the
    # duel guide. Never recover coordinates from an unrelated guide row.
    for key in ("A", "B", "X", "Y", "L", "R", "START", "up_down"):
        lines.append(f"static const guide_tile_t maple_{key} = {tile(key)};\n")
    (out / "duel_guide_layout.inc").write_text("".join(lines))
    manifest = dict(schema="dotrdc-duel-guide-v1", path=PATH, bytes=length, sha256=GUIDE_TEXTURE_SHA,
                    source_elf_sha256=ELF, maple_atlas_sha256=MAPLE_ATLAS_SHA,
                    maple_provenance_sha256=MAPLE_LAYOUT_SHA, texture="PAL4_TWIDDLED",
                    width=width, height=height, guide_rows=rows, field_messages=list(field_ids))
    (out / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--first-port", type=Path, nargs=2, metavar=("ATLAS", "PROVENANCE"),
                        help="also cook the disc payload using the pinned Maple art")
    args = parser.parse_args()
    with args.iso.open("rb") as source:
        disc = Iso(source)
        elf = disc.read(*disc.find("SLUS_205.15"))
    if digest(elf) != ELF:
        raise ValueError("unexpected retail guide source")
    buttons = maple_images(*(part.read_bytes() for part in args.first_port)) if args.first_port else None
    args.output.mkdir(parents=True, exist_ok=True)
    cook(image_reader(elf), args.output, buttons)


if __name__ == "__main__":
    main()
