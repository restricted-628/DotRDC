"""Cook the first four authored lesson-one pages and their original window art metadata."""
import argparse
from pathlib import Path
import struct

from cook_campaign_dialogue_pages import recipe, render
from cook_practice import ELF
from monster_inventory import image_reader
from hashlib import sha256


def cook(source, output):
    data = source.read_bytes()
    if sha256(data).hexdigest() != ELF:
        raise ValueError("unexpected NTSC-U lesson source")
    read = image_reader(data)
    title = struct.unpack("<I", read(0x291130 + 15 * 4, 4))[0]
    if read(title, 9) != b"TUTORIAL\0":
        raise ValueError("lesson label does not match its source")
    lines = ["/* Private NTSC-U tutorial pages and exact source window records. */"]
    records = []
    for message in range(0x9DC, 0x9E0):
        raster, layout = render(read, recipe(read, message))
        name = f"practice_message_{message:x}"
        lines.append(f"static const uint8_t {name}[] = {{")
        for at in range(0, len(raster), 16):
            lines.append("    " + ", ".join(f"0x{b:02x}" for b in raster[at:at+16]) + ",")
        lines.append("};")
        shape = ", ".join(str(layout[key]) for key in ("width", "height", "text_width", "text_height"))
        records.append(f"    {{ {name}, {shape} }},")
    lines.extend(["static const practice_page_t lesson_pages[] = {", *records, "};"])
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
    output.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("header", type=Path)
    args = parser.parse_args()
    cook(args.elf, args.header)
