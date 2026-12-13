"""Cook the three introductory lessons’ authored text into a shared PAL4 atlas and recipes."""
import argparse
import re
from pathlib import Path
import struct

from cook_campaign_dialogue_pages import GLYPHS, recipe, twiddled
from cook_duel_banner_font import CELL, atlas_size
from cook_practice import ELF
from monster_inventory import image_reader
from hashlib import sha256

# Replace only controller references. A stand-alone 1 in this specific
# cancellation line is the circle icon, not the number or punctuation.
FACE_KEYS = {2530: (365, "X"), 2546: (1, "B"),
             **{m: (367, "A") for m in (2533, 2545, 2547, 2552, 2555, 2614)}}
CONTROL_LINES = {
    2560: "To end your turn, press {START}.",
    2608: "Press {L} to toggle between Attack\nPosition and Defense Position.",
    2613: "Select a card for a move, then press\n{R} to turn it face-up or face-down.",
    2628: "Hold {L} and {R}, then press {START}\nto surrender.",
}
LETTERS = {**{chr(65+i): 86+i for i in range(26)}, **{chr(97+i): 115+i for i in range(26)},
           " ": 112, ",": 2, "-": 162, ".": 164}


def maple_page(message, original):
    if message in FACE_KEYS:
        code, key = FACE_KEYS[message]
        if sum(cell == (code, 22) for line in original for cell in line) != 1:
            raise ValueError(f"unexpected tutorial button {message}")
        return [[(key, 22) if c == code else (c, w) for c, w in line] for line in original]
    if message not in CONTROL_LINES:
        return original
    page = []
    for line in CONTROL_LINES[message].splitlines():
        cells = [(token[1:-1], 22) if token.startswith("{") else (LETTERS[token], 12)
                 for token in re.findall(r"\{[A-Z]+\}|.", line)]
        if sum(w for _, w in cells) > 576:
            raise ValueError("Maple control line exceeds the lesson window")
        page.append(cells)
    return page


def cook(source, output, *, iso=False):
    if iso:
        from cook_card_frame import Iso
        with source.open("rb") as stream:
            disc = Iso(stream)
            data = disc.read(*disc.find("SLUS_205.15"))
    else:
        data = source.read_bytes()
    if sha256(data).hexdigest() != ELF:
        raise ValueError("unexpected NTSC-U lesson source")
    read = image_reader(data)
    title = struct.unpack("<I", read(0x291130 + 15 * 4, 4))[0]
    if read(title, 9) != b"TUTORIAL\0":
        raise ValueError("lesson label does not match its source")
    lines = ["/* Private NTSC-U tutorial glyphs, recipes and exact window records. */"]
    # Lessons 1 and 2 use direct ranges. Lesson 3 adds 0x9DC to each
    # table range from 0x94 through 0x12F. The sole option remap within
    # those ranges is 0x9F7 -> 3054. Card names use 0x140 + card ID.
    # The abbreviated battle and leader-hit actions open plain windows
    # with direct message IDs for terrain, curse, leader hit and crush.
    # C509/C547 open direct message 267; one C547 caller names card 814.
    effect_messages = (260, 264, 267, 270, 276, 0x140 + 814)
    messages = [*range(0x9DC, 0xB0C), 3054, 0x140, 0x17C, 0x17A, 0x2B0, 0x15D,
                *effect_messages]
    recipes = [maple_page(message, recipe(read, message)) for message in messages]
    glyphs = sorted({code for page in recipes for row in page for code, _ in row if isinstance(code, int)})
    if len(glyphs) > 128:
        raise ValueError("lesson exceeds the glyph token representation")
    width, height = atlas_size(len(glyphs))
    pitch = width // CELL
    atlas = bytearray(width * height // 2)
    visible = {}
    for index, code in enumerate(glyphs):
        source = read(GLYPHS + code * 242, 242)
        left, top = CELL * (index % pitch), CELL * (index // pitch)
        for y in range(22):
            for x in range(22):
                shade = (source[y * 11 + x // 2] >> (4 * (x & 1))) & 15
                at = twiddled(left + x, top + y, min(width, height))
                atlas[at // 2] |= shade << (4 * (at & 1))
        visible[code] = any(source)
    lines.append(f"enum {{ LESSON_ATLAS_W = {width}, LESSON_ATLAS_H = {height}, LESSON_CELL = {CELL} }};")
    if (width, height) != (256, 256):
        raise ValueError("lesson atlas no longer fits the selected PAL4 surface")
    ui = output.parent / "UI"
    ui.mkdir(exist_ok=True)
    (ui / "LESSON.PVR").write_bytes(atlas)
    index = {code: i for i, code in enumerate(glyphs)}
    records, words, buttons = [], [], []
    for message, page in zip(messages, recipes, strict=True):
        text_width = max(sum(w for _, w in row) for row in page)
        offset, count = len(words), 0
        for y, row in enumerate(page):
            x = 0
            for code, advance in row:
                if isinstance(code, str):
                    buttons.append((message, x, y * 22, code))
                elif visible[code]:
                    words.append((x, y * 22, index[code] | (0x80 if advance == 12 else 0)))
                    count += 1
                x += advance
        records.append(f"    {{ {message:#x}, {offset}, {count}, {text_width}, {22 * len(page)} }},")
    if len(words) > 65535 or any(x > 65535 or y > 255 for x, y, _ in words):
        raise ValueError("lesson exceeds the placement representation")
    lines.append("static const practice_glyph_t lesson_placements[] = {")
    for at in range(0, len(words), 4):
        lines.append("    " + " ".join(f"{{ {x}, {y}, {token} }}," for x, y, token in words[at:at+4]))
    lines.extend(["};", "static const practice_page_t lesson_pages[] = {", *records, "};"])
    lines.append("static const practice_button_t lesson_buttons[] = {")
    for message, x, y, key in buttons:
        lines.append(f"    {{ {message}, {x}, {y}, DOTR_KEY_{key} }},")
    lines.append("};")
    alphas, colors = read(0x2CFC70, 16), read(0x2CFCA0, 16)
    palette = [(((alpha * 255 + 64) // 128) << 24) | color * 0x010101
               for alpha, color in zip(alphas, colors, strict=True)]
    lines.append("static const uint32_t lesson_palette[] = {")
    lines.append("    " + ", ".join(f"0x{word:08x}" for word in palette))
    lines.append("};")
    lines.append("static const practice_border_t lesson_border[2][9] = {")
    for style in (1, 11):
        rows = [struct.unpack("<BB4H", read(0x290080 + (59 + style * 9 + i) * 10, 10))
                for i in range(9)]
        lines.append("    {")
        for slot, _, u0, v0, u1, v1 in rows:
            lines.append(f"        {{ {slot}, {u0}, {v0}, {u1}, {v1} }},")
        lines.append("    },")
    lines.append("};")
    margins = [read(0x2BE9C0 + s * 4, 4) for s in (1, 11)]
    lines.append("static const uint8_t lesson_margins[2][4] = {")
    for sizes in margins:
        lines.append("    { " + ", ".join(str(v) for v in sizes) + " },")
    lines.append("};")
    lines.append("static const practice_border_t lesson_title[8] = {")
    for ch in "TUTORIAL":
        slot, _, u0, v0, u1, v1 = struct.unpack("<BB4H", read(0x290B70 + (74 + ord(ch)-65) * 10, 10))
        lines.append(f"    {{ {slot}, {u0}, {v0}, {u1}, {v1} }},")
    lines.append("};")
    lines.append("static const uint8_t lesson_ink[2][8] = {")
    for color in (13, 2):
        lines.append("    { " + ", ".join(str(v) for v in read(0x2BE840 + color * 8, 8)) + " },")
    lines.append("};")
    lines.append(f"enum {{ LESSON_TITLE_HEIGHT = {read(0x2BE951 + 2 * 2, 1)[0]} }};")
    lines.append("static const practice_border_t lesson_hand[2] = {")
    for offset in (0x290814, 0x29081E):
        slot, _, u0, v0, u1, v1 = struct.unpack("<BB4H", read(offset, 10))
        if slot != 6:
            raise ValueError("tutorial hand parts must share the held slot-6 surface")
        lines.append(f"    {{ {slot}, {u0}, {v0}, {u1}, {v1} }},")
    lines.append("};")
    output.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--iso", action="store_true", help="read the verified ELF from the original disc")
    parser.add_argument("header", type=Path)
    args = parser.parse_args()
    cook(args.source, args.header, iso=args.iso)
