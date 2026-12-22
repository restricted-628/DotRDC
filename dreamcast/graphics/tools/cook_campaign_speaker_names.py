"""Cook the two static opening speaker labels from the authored DotR font."""

import argparse
from pathlib import Path
import struct

from cook_campaign_dialogue_pages import ELF, image_reader, recipe, render, sha


def maple_strip(guide):
    # Same named cells as the Practice HUD. Direct color avoids using
    # the C401 ribbon's palette while the speaker prompt is blinking.
    from cook_duel_guide import GUIDE_TEXTURE_SHA, MAPLE_PALETTE, twiddled
    if sha(guide) != GUIDE_TEXTURE_SHA:
        raise ValueError("unrecognized Maple guide")
    strip = bytearray(64 * 32 * 2)
    for y in range(20):
        for x in range(60):  # A, B, X
            i = twiddled(58 + x, 100 + y, 128)
            c = MAPLE_PALETTE[guide[i // 2] >> (4 * (i & 1)) & 15]
            word = sum((((c >> (8*k) & 255) + 8) // 17) << (4*k) for k in range(4))
            struct.pack_into("<H", strip, 2 * twiddled(x, y, 32), word)
    return strip


def cook(executable, output, start=None, guide=None):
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
    pack = bytearray()
    for message in (196, 197):
        payload, shape = render(read, recipe(read, message))
        if shape["line_count"] != 1 or shape["text_width"] >= 324:
            raise ValueError("speaker name requires authored squeeze")
        if start is None:
            lines.append(f"_Alignas(32) static const uint8_t speaker_{message}[] = {{")
            lines.extend("    " + ", ".join(f"0x{b:02x}" for b in payload[i:i+16]) + ","
                         for i in range(0, len(payload), 16))
            lines.append("};")
            address = f"speaker_{message}"
        else:
            if len(payload) != shape["width"] * shape["height"] // 2 or len(payload) % 32:
                raise ValueError("invalid PAL4 speaker surface")
            address = len(pack)
            pack.extend(payload)
        shapes.append(f"    {{{address}, {shape['width']}, {shape['height']}, {shape['text_width']}, {shape['text_height']}}},")
    lines.extend(("static const speaker_plan_t speaker_plan[2] = {", *shapes, "};", ""))
    if start is not None:
        button = start.read_bytes()
        if sha(button) != "1aedd7dd7eb454886b48a2a33a786297211687d0fe127bc69ca3f88704a9d87d":
            raise ValueError("unexpected Maple Start asset")
        lines.extend(("static const uint32_t start_palette[16] = {",
                      "    " + ", ".join(f"0x{c:08x}" for c in struct.unpack_from("<16I", button)), "};"))
        lines.append(f"enum {{ START_OFFSET = {len(pack)} }};")
        pack.extend(button[64:64 + 512])
        if guide:
            lines.append(f"#define MAPLE_STRIP_OFFSET {len(pack)}")
            pack.extend(maple_strip(guide.read_bytes()))
        digest = ", ".join(f"0x{b:02x}" for b in bytes.fromhex(sha(pack)))
        stored = (len(pack) + 2047) & ~2047
        lines.append(f"static const dotr_model_extent_t label_range = {{0, {len(pack)}, {stored}, {{{digest}}}}};")
        (output.parent / "UI").mkdir(exist_ok=True)
        (output.parent / "UI/CAMLABEL.PVR").write_bytes(pack.ljust(stored, b"\0"))
    output.write_text("\n".join(lines))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--iso", action="store_true")
    parser.add_argument("--start", type=Path, help="pack both names and the native Maple Start tile")
    parser.add_argument("--guide", type=Path, help="verified Practice DUELGUID.PVR for Maple A/B/X")
    args = parser.parse_args()
    if args.iso:
        from cook_card_frame import Iso
        with args.executable.open("rb") as stream:
            disc = Iso(stream)
            executable = disc.read(*disc.find("SLUS_205.15"))
    else:
        executable = args.executable.read_bytes()
    cook(executable, args.output, args.start, args.guide)
