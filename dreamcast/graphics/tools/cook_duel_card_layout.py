"""Prepare the small card's authored stars, stat digits and two labels."""
import argparse
from pathlib import Path
import struct

from cook_card_frame import Iso, RECORDS, SOURCE, source_word
from cook_duel_guide import label_image
from cook_duel_panels import read_digit_codes
from cook_practice import ELF
from monster_inventory import digest, image_reader


def emit_matrix(name, rows):
    text = [f"static const uint8_t {name}[{len(rows)}][242] = {{"]
    for row in rows:
        if len(row) != 242:
            raise ValueError("card font tiles must be packed 22x22 PAL4")
        text.append("    {")
        for i in range(0, len(row), 22):
            text.append("        " + ", ".join(f"{value:#04x}" for value in row[i:i + 22]) + ",")
        text.append("    },")
    text.append("};")
    return text


def prepare(read, archive):
    name, attr, stars, picture, atk_label, atk, def_label, defense = (
        struct.unpack_from("<2H", read(0x2BED50 + 4*i, 4)) for i in range(8)
    )
    if name != (0, 0) or attr != (0, 0):
        raise ValueError("small face source unexpectedly requires name or attribute art")
    slot, _, x0, y0, x1, y1 = struct.unpack("<BB4H", read(0x290080 + 32*10, 10))
    if slot != 6 or (x1 - x0, y1 - y0) != (8, 8):
        raise ValueError("unexpected small card star")
    source = [source_word(archive, RECORDS[6], x, y) for y in range(y0, y1) for x in range(x0, x1)]
    star = [(v & 0x83E0) | ((v & 31) << 10) | ((v >> 10) & 31) for v in source]
    ink = read(0x2BE940, 4)
    if ink != bytes((0, 0, 0, 96)):
        raise ValueError("small-card font modulation changed")
    alpha = read(0x2CFC70 + 2*16, 16)
    digits = [read(0x2F8DEC + i*242, 242) for i in read_digit_codes(read)]
    labels = []
    for message in (0xA1, 0xA2):
        image, _ = label_image(read, message, 22)
        pixels = b"".join(row.ljust(22, b"\0") for row in image)
        labels.append(bytes(pixels[i] | pixels[i+1] << 4 for i in range(0, len(pixels), 2)))

    for x, y, w, h in ((*picture, 96, 96), (*stars, 96, 8),
                       (*atk_label, 22, 22), (*def_label, 22, 22),
                       (atk[0]+20, atk[1], 82, 22), (defense[0]+20, defense[1], 82, 22)):
        if x+w > 120 or y+h > 180:
            raise ValueError("small-card layer exceeds its authored canvas")

    out = ["/* Private generated NTSC-U small-card sources. */",
           f"enum {{ ART_X = {picture[0]}, ART_Y = {picture[1]}, STAR_X = {stars[0]}, STAR_Y = {stars[1]} }};",
           f"enum {{ ATK_X = {atk[0]}, ATK_Y = {atk[1]}, DEF_X = {defense[0]}, DEF_Y = {defense[1]} }};",
           f"enum {{ ATK_LABEL_X = {atk_label[0]}, ATK_LABEL_Y = {atk_label[1]}, "
           f"DEF_LABEL_X = {def_label[0]}, DEF_LABEL_Y = {def_label[1]} }};",
           "static const uint16_t star_argb[64] = {"]
    out.extend("    " + ", ".join(f"{v:#06x}" for v in star[i:i+8]) + "," for i in range(0, 64, 8))
    out += ["};", "static const uint8_t text_alpha[16] = {" +
            ", ".join(str(v*ink[3] >> 7) for v in alpha) + "};"]
    out += emit_matrix("stat_tiles", digits + labels)
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with args.iso.open("rb") as f:
        disc = Iso(f)
        elf = disc.read(*disc.find("SLUS_205.15"))
        archive = disc.read(*disc.find("DATA/TEXSYS.MRG"))
    if digest(elf) != ELF or digest(archive) != SOURCE:
        raise ValueError("unexpected retail card layout source")
    args.output.write_text(prepare(image_reader(elf), archive))


if __name__ == "__main__":
    main()
