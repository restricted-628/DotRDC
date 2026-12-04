"""Cook authored NTSC-U card-banner text as one PAL4 glyph atlas and recipes."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from cook_card_frame import Iso
from cook_duel_guide import label_glyphs
from cook_duel_panels import twiddled
from cook_practice import ELF
from monster_inventory import image_reader
from prepare_duel_panel_layout import layout

PATH = "/cd/UI/DUELFONT.PVR"
CELL = 24
GLYPH_SIZE = 22
CARD_BASE = 0x140
CARD_COUNT = 0x356
LABELS = (0x1C, 0x1D, *range(0x1F, 0x45), *range(0x51, 0x5F))
# The thirteenth glyph of the stock HUD digit string is used for infinite bind.
BIND_DASH = 0x14F
CONTROLLER = (0, 192, 48, 32)


def sha(data):
    return sha256(data).hexdigest()


def atlas_size(count):
    tiles = (128, 256, 512, 1024)
    return min((w * h, abs(w - h), w, h) for w in tiles for h in tiles
               if (w // CELL) * (h // CELL) >= count)[2:]


def controller_pixel(x, y):
    """Front-facing HKT-7700 in the existing Maple button palette."""
    def disk(cx, cy, rx, ry):
        return ((x - cx) * ry) ** 2 + ((y - cy) * rx) ** 2 <= (rx * ry) ** 2

    outer = (21, 18, 17, 16, 15, 13, 10, 10, 9, 9, 9, 9, 9, 9, 9,
             9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 11, 12, 12, 13, 14)
    side = min(x, 47 - x)
    # Lower arch between the handgrips, with the cord exiting at the bottom.
    arch = (20, 17, 16, 15, 14)
    body = y < len(outer) and side >= outer[y] and (y < 25 or side <= arch[y - 25])
    if not body:
        return 3 if 23 <= x <= 24 and y >= 25 else 0
    if side == outer[y] or (y >= 25 and side == arch[y - 25]):
        return 14
    # Stick, D-pad, and colored Y/B/A/X diamond.
    if disk(12, 10, 3.5, 3.5):
        if disk(12, 10, 2.5, 2.5):
            return 14
        return 3 if y > 10 else 4
    if (12 <= x <= 17 and 16 <= y <= 17) or (14 <= x <= 15 and 14 <= y <= 19):
        return 14 if y < 17 else 3
    for cx, cy, color in ((34, 10, 12), (37, 13, 8), (34, 16, 6), (31, 13, 10)):
        if disk(cx, cy, 1.25, 1.25):
            return color
    if (y == 21 and 23 <= x <= 24) or (y == 22 and 22 <= x <= 25) or (y == 23 and 21 <= x <= 26):
        return 3
    if 20 <= x <= 27 and 5 <= y <= 12:
        if x in (20, 27) or y in (5, 12):
            return 14
        return 1 if y < 9 else 3
    if ((x in (18, 29) and 2 <= y <= 12) or (x in (19, 28) and 13 <= y <= 14)
            or (x in (20, 27) and y == 15) or (21 <= x <= 26 and y == 16)):
        return 3
    if (22 <= x <= 25 and 2 <= y <= 3) or (x == 25 and y == 4):
        return 7
    if y < 5 or disk(23.5, 10, 12, 11):
        return 4
    return 2


def cook(elf):
    if sha(elf) != ELF:
        raise ValueError("unexpected NTSC-U banner source")
    read = image_reader(elf)
    cards = range(CARD_BASE, CARD_BASE + CARD_COUNT)
    recipes = {msg: label_glyphs(read, msg) for msg in (*LABELS, *cards)}
    glyphs = sorted({glyph for recipe in recipes.values() for glyph, _ in recipe} | {BIND_DASH})
    width, height = atlas_size(len(glyphs))
    raster = bytearray(width * height // 2)
    ctl_x, ctl_y, ctl_w, ctl_h = CONTROLLER
    if ctl_x + ctl_w > width or ctl_y + ctl_h > height or CELL * ((len(glyphs) + width // CELL - 1) // (width // CELL)) > ctl_y:
        raise ValueError("controller overlaps the banner glyphs")

    def put(x, y, shade):
        at = twiddled(x, y, min(width, height))
        raster[at // 2] |= shade << (4 * (at & 1))

    for i, code in enumerate(glyphs):
        left, top = CELL * (i % (width // CELL)), CELL * (i // (width // CELL))
        source = read(0x2F8DEC + code * 242, 242)
        for y in range(GLYPH_SIZE):
            for x in range(GLYPH_SIZE):
                shade = (source[y*11 + x//2] >> (4 * (x & 1))) & 15
                put(left+x, top+y, shade)
    for y in range(ctl_h):
        for x in range(ctl_w):
            put(ctl_x + x, ctl_y + y, controller_pixel(x, y))

    # Coalesce identical lines. The high bit records a half-width glyph.
    if len(glyphs) > 128:
        raise ValueError("banner glyph index exceeds its representation")
    index = {code: i for i, code in enumerate(glyphs)}
    offsets, tokens, messages = {}, [], {}
    for msg, recipe in recipes.items():
        line = tuple(index[code] | (0x80 if advance == 12 else 0)
                     for code, advance in recipe)
        if line not in offsets:
            offsets[line] = len(tokens)
            tokens.extend(line)
        messages[msg] = (offsets[line], sum(advance for _, advance in recipe), len(line))
    if len(tokens) > 65535:
        raise ValueError("banner glyph recipe offset exceeds its representation")
    manifest = {"path": PATH, "bytes": len(raster), "sha256": sha(raster), "elf_sha256": ELF,
                "format": "twiddled-pal4", "width": width, "height": height,
                "asset": "NTSC-U SzMsg: 22x22 glyphs, source font-0 digit palette",
                "maple_orientation": {"rect": CONTROLLER, "palette": "maple-buttons"},
                "glyph_codes": glyphs, "messages": len(messages), "unique_recipes": len(offsets),
                "recipe_tokens": len(tokens),
                "max_name_glyphs": max(messages[msg][2] for msg in cards),
                "max_type_glyphs": max(messages[msg][2] for msg in LABELS if msg <= 0x44),
                "max_rank_glyphs": max(messages[msg][2] for msg in LABELS if msg >= 0x51)}
    lines = [
        f'enum {{ DUEL_FONT_WIDTH = {width}, DUEL_FONT_HEIGHT = {height}, DUEL_FONT_BYTES = {len(raster)},',
        f'       DUEL_FONT_CELL = {CELL}, DUEL_FONT_GLYPH_SIZE = {GLYPH_SIZE},',
        f'       DUEL_FONT_BIND_DASH = {index[BIND_DASH]},',
        f'       DUEL_FONT_CARD_BASE = {CARD_BASE}, DUEL_FONT_CARD_COUNT = {CARD_COUNT} }};',
        f'enum {{ DUEL_CONTROLLER_U = {ctl_x}, DUEL_CONTROLLER_V = {ctl_y},',
        f'       DUEL_CONTROLLER_WIDTH = {ctl_w}, DUEL_CONTROLLER_HEIGHT = {ctl_h} }};',
        'const dotr_model_extent_t dotr_duel_banner_font_extent = {',
        f'    .logical_bytes = {len(raster)}, .stored_bytes = {len(raster)},',
        '    .sha256 = {' + ', '.join(f'0x{b:02x}' for b in sha256(raster).digest()) + '},',
        '};',
        'static const uint8_t duel_font_tokens[] = {',
    ]
    for i in range(0, len(tokens), 12):
        lines.append('    ' + ', '.join(f'0x{k:02x}' for k in tokens[i:i+12]) + ',')
    lines.append('};')
    lines += ['static const banner_font_line_t duel_font_labels[] = {',
              *[f'    [{msg}] = {{{at}, {w}, {n}}},' for msg in LABELS for at, w, n in (messages[msg],)], '};',
              'static const banner_font_line_t duel_font_names[] = {',
              *[f'    {{{at}, {w}, {n}}},' for msg in cards for at, w, n in (messages[msg],)], '};', '']
    return raster, manifest, "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with args.iso.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
    atlas, manifest, header = cook(elf)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELFONT.PVR").write_bytes(atlas)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (args.output / "duel_banner_font.inc").write_text(header)
    (args.output / "duel_banner_layout.inc").write_text(layout(image_reader(elf), banner_only=True))


if __name__ == "__main__":
    main()
