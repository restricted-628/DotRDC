"""Pack all message cells, including user-editable name characters, for direct VRAM reads."""
import argparse
from hashlib import sha256
from pathlib import Path

from cook_campaign_dialogue_pages import ELF, GLYPHS, image_reader
from cook_duel_panels import Iso, twiddled


def cook(elf, dest):
    if sha256(elf).hexdigest() != ELF:
        raise ValueError("unexpected map message source")
    read = image_reader(elf)
    atlas = bytearray(512 * 512 // 2)
    for code in range(369):
        glyph = read(GLYPHS + code * 242, 242)
        for y in range(22):
            for x in range(22):
                index = twiddled(code % 21 * 24 + x, code // 21 * 24 + y, 512)
                value = glyph[y*11 + x//2] >> (4*(x&1)) & 15
                atlas[index//2] |= value << (4*(index&1))
    lines = ["static const dotr_model_extent_t map_font_ranges[] = {"]
    for start in range(0, len(atlas), 32768):
        digest = sha256(atlas[start:start+32768]).digest()
        values = ",".join(str(n) for n in digest)
        lines.append(f"    {{.offset={start},.logical_bytes=32768,.stored_bytes=32768,.sha256={{{values}}}}},")
    lines.append("};")
    (dest / "UI").mkdir(parents=True, exist_ok=True)
    (dest / "UI/MAPFONT.PVR").write_bytes(atlas)
    (dest / "campaign_map_font.inc").write_text("\n".join(lines)+"\n")
    return sha256(atlas).hexdigest()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    if args.source.suffix.lower() == ".iso":
        with args.source.open("rb") as stream:
            disc = Iso(stream)
            data = disc.read(*disc.find("SLUS_205.15"))
    else:
        data = args.source.read_bytes()
    print(cook(data, args.dest))
