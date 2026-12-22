"""Cook the authored starter score and leader names, with retained-window caption coordinates."""
import argparse
import json
from pathlib import Path
import struct
import sys
import tempfile

from cook_campaign_dialogue_pages import ELF, image_reader, recipe, render, sha
from cook_duel_panels import twiddled
from prepare_campaign_dialogue import extent

sys.path.append(str(Path(__file__).resolve().parents[2] / "storage" / "tools"))
from pack_data_afs import align, pack

PORTRAIT_PLAN = "fed8221c89b9122a03b1ad7a955e9c413011687849398492903ae86ae5c4ecb4"
PATH = "UI/CAMSTAT.AFS"
FONT = 0x2F8DEC
WINDOW_FONT = 0x290B70
WINDOW_FONT_WIDTH = 0x2BE952
CAPTIONS = ((0x30F0BB, 11), (0x30F0C7, 12), (0x30F0D4, 19), (0x30F0E8, 14))


def score(read):
    # Taku_Camp_Number_Disp selects 22x22 cells within SzMsg message 7.
    grid = recipe(read, 7)
    if tuple(map(len, grid)) != (5, 5, 5, 5, 5, 5):
        raise ValueError("unexpected campaign score grid")
    out = bytearray(128 * 128 // 2)
    for row in range(5):
        for col, (code, advance) in enumerate(grid[row]):
            if advance != 22:
                raise ValueError("unexpected proportional score glyph")
            glyph = read(FONT + code * 242, 242)
            for y in range(22):
                for x in range(22):
                    shade = (glyph[y * 11 + x//2] >> (4 * (x & 1))) & 15
                    index = twiddled(col * 22 + x, row * 22 + y, 128)
                    out[index//2] |= shade << (4 * (index & 1))
    return out


def captions(read):
    spacing = read(WINDOW_FONT_WIDTH, 1)[0]
    result = []
    for address, count in CAPTIONS:
        line = read(address, count)
        pen = 0
        glyphs = []
        for character in line:
            if character == 32:
                pen += spacing
                continue
            if not 65 <= character <= 90:
                raise ValueError("unexpected campaign caption character")
            index = 37 + character - 65
            slot, left, top, right, bottom = struct.unpack("<5H", read(WINDOW_FONT + 10 * index, 10))
            if slot not in (6, 7) or not (0 <= left < right <= 256 and 0 <= top < bottom <= 256):
                raise ValueError("caption glyph outside the retained window atlases")
            # Convert the original fixed-advance, centered glyph to 12.4.
            glyphs.append([pen * 16 + (spacing - (right - left)) * 8,
                           slot, left, top, right, bottom])
            pen += spacing
        result.append(glyphs)
    return result


def emit(receipt, out):
    lines = [f"enum {{ STARTER_STATS_FILE_BYTES = {receipt['bytes']} }};",
             "static const starter_stats_asset_t starter_stats_assets[] = {"]
    for member in receipt["members"]:
        lines.append(f"    {{ {member['row']}, {extent(member)}, "
                     f"{member['width']}, {member['height']}, "
                     f"{member['text_width']}, {member['text_height']} }},")
    lines.append("};")
    out.write_text("\n".join(lines) + "\n")
    lines = []
    for i, glyphs in enumerate(receipt["window_captions"]):
        lines.append(f"static const starter_caption_glyph_t starter_caption_{i}[] = {{")
        lines.extend("    { " + ", ".join(str(x) for x in glyph) + " }," for glyph in glyphs)
        lines.append("};")
    lines.append("static const starter_caption_t starter_captions[] = {")
    lines.extend(f"    {{ starter_caption_{i}, sizeof(starter_caption_{i}) / sizeof(*starter_caption_{i}) }},"
                 for i in range(len(receipt["window_captions"])))
    lines.append("};")
    (out.parent / "campaign_starter_captions.generated.h").write_text("\n".join(lines) + "\n")


def cook(executable, portraits, output):
    raw = executable.read_bytes()
    plan = portraits.read_bytes()
    if sha(raw) != ELF or sha(plan) != PORTRAIT_PLAN:
        raise ValueError("unexpected campaign source or D07 portrait plan")
    offers = json.loads(plan)["starter_offer_cards"]
    rows = sorted({row for offer in offers for row in offer})
    if len(offers) != 16 or len(rows) != 17:
        raise ValueError("unexpected game offer inventory")
    read = image_reader(raw)
    path = output / PATH
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dotr-camstat-") as work:
        members = []

        def add(row, pixels, shape):
            source = Path(work) / str(row)
            source.write_bytes(pixels)
            members.append((source, dict(row=row, bytes=len(pixels), sha256=sha(pixels), **shape)))

        add(0xffff, score(read), dict(width=128, height=128, text_width=110, text_height=110))
        for row in rows:
            pixels, shape = render(read, recipe(read, row + 0x140))
            if shape["line_count"] != 1:
                raise ValueError(f"unexpected multiline deck leader name {row}")
            add(row, pixels, {key: shape[key] for key in ("width", "height", "text_width", "text_height")})
        receipt = pack(path, members)
    for member in receipt["members"]:
        member["sector_bytes"] = align(member["bytes"])
    receipt.update(schema="dotrdc-campaign-starter-stats-v1", path="/cd/" + PATH,
                   executable_sha256=ELF, portrait_plan_sha256=PORTRAIT_PLAN,
                   palette_source="/cd/UI/CAMDIAL.AFS member 0",
                   window_captions=captions(read))
    (output / "campaign_starter_stats.json").write_text(json.dumps(receipt, indent=2) + "\n")
    emit(receipt, output / "campaign_starter_stats.generated.h")
    return receipt


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("portrait_plan", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    rec = cook(args.executable, args.portrait_plan, args.output)
    print(rec["sha256"], rec["bytes"], len(rec["members"]))
