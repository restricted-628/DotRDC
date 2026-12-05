"""Cook the two static opening speaker labels from the authored DotR font."""

import argparse
from pathlib import Path

from cook_campaign_dialogue_pages import ELF, image_reader, recipe, render, sha


def cook(executable, output):
    if sha(executable) != ELF:
        raise ValueError("unexpected campaign executable")
    read = image_reader(executable)
    alphas, colors = read(0x2CFC70, 16), read(0x2CFCA0, 16)
    if alphas[0] or any(a > 128 for a in alphas):
        raise ValueError("unexpected speaker font alpha")
    palette = [(a * 255 + 64) // 128 << 24 | c * 0x010101
               for a, c in zip(alphas, colors, strict=True)]
    lines = ["static const uint32_t speaker_palette[16] = {",
             "    " + ", ".join(f"0x{color:08x}" for color in palette), "};"]
    shapes = []
    for message in (196, 197):
        payload, shape = render(read, recipe(read, message))
        if shape["line_count"] != 1 or shape["text_width"] >= 324:
            raise ValueError("speaker name requires authored squeeze")
        lines.append(f"_Alignas(32) static const uint8_t speaker_{message}[] = {{")
        lines.extend("    " + ", ".join(f"0x{b:02x}" for b in payload[i:i+16]) + ","
                     for i in range(0, len(payload), 16))
        lines.append("};")
        shapes.append(f"    {{speaker_{message}, {shape['width']}, {shape['height']}, {shape['text_width']}, {shape['text_height']}}},")
    lines.extend(("static const speaker_plan_t speaker_plan[2] = {", *shapes, "};", ""))
    output.write_text("\n".join(lines))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    cook(args.executable.read_bytes(), args.output)
