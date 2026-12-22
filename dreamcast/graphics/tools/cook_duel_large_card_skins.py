"""Cook authored full-size duel card base layers in bounded named extents."""
import argparse
import json
from pathlib import Path
import struct

from cook_card_frame import Iso, RECORDS, SOURCE, source_word
from cook_duel_banner_font import CARD_BASE, CARD_COUNT
from cook_duel_guide import label_image
from cook_duel_card_skins import RECORD, SECTOR, TABLE, encode_palette
from cook_duel_panels import read_digit_codes, twiddled
from cook_duel_physical_backs import ARCHIVE_SHA, campaign_back_record
from cook_practice import ELF
from monster_inventory import digest, extent, image_reader, words
from rh2_surface import indexed_uploads, storage_order

PATH = "/cd/UI/DUELLARG.PVR"
WIDTH, HEIGHT = 256, 368
CHUNK_ROWS = 128
PAGE_WIDTH, PAGE_HEIGHT = 512, 384
GLYPH_SIDE = 22
NAME_LIMIT = 192


def category_record(archive, slot):
    offset = slot * (RECORD // 4)
    length, = words(archive, offset + 8, 1)
    if length != RECORD // 4:
        raise ValueError("unexpected TEXSYS category-3 large-card span")
    return offset, extent(archive, offset, length)


def validated_bitmap(record):
    geometry = struct.unpack_from("<4H", record, 80)
    tex0, = struct.unpack_from("<Q", record, 0x30)
    psm, clut, clut_mode = (tex0 >> 20) & 63, (tex0 >> 51) & 15, (tex0 >> 55) & 63
    if (record[:4] != b"RH2\0" or geometry != (19, 2, PAGE_WIDTH, PAGE_HEIGHT) or
            (psm, clut, clut_mode) != (19, 2, 0)):
        raise ValueError("unexpected large-card indexed source")
    data, direct = indexed_uploads(record, PAGE_WIDTH, PAGE_HEIGHT)
    if direct:
        raise ValueError("expected large-card GS pages")
    return data, encode_palette(record)


def rgb1555(source):
    return (source & 0x83e0) | ((source & 31) << 10) | ((source >> 10) & 31)


def aux_layers(read, texsys):
    # Same exact source rectangles the stock large-card path samples.
    layers = [("star", 0x290080 + 31 * 10, 16)]
    layers += [(f"attribute-{i}", 0x290020 + i * 10, 24) for i in range(9)]
    output = []
    layouts = {}
    for name, address, side in layers:
        slot, _, x0, y0, x1, y1 = struct.unpack("<BB4H", read(address, 10))
        if slot not in RECORDS or (x1 - x0, y1 - y0) != (side, side):
            raise ValueError(f"unexpected large-card art bounds for {name}")
        texels = [rgb1555(source_word(texsys, RECORDS[slot], x, y))
                  for y in range(y0, y1) for x in range(x0, x1)]
        layouts[name] = {"slot": slot, "source_rect": [x0, y0, x1, y1],
                         "texel_offset": len(output), "side": side}
        output.extend(texels)
    layout_names = ("name", "attribute", "stars", "picture", "atk_label", "attack", "def_label", "defense")
    coords = dict(zip(layout_names, struct.iter_unpack("<2H", read(0x2BED70, 32))))
    return struct.pack(f"<{len(output)}H", *output), layouts, coords


def pack_mask(rows, width):
    output = bytearray()
    for row in rows:
        row = row.ljust(width + (width & 1), b"\0")
        output.extend(row[i] | row[i+1] << 4 for i in range(0, len(row), 2))
    return bytes(output)


def fonts(read):
    ink = read(0x2BE940, 4)
    if ink != bytes((0, 0, 0, 96)):
        raise ValueError("unexpected card text modulation")
    alpha = [value * ink[3] >> 7 for value in read(0x2CFC70 + 32, 16)]
    digits = [read(0x2F8DEC + code * 242, 242) for code in read_digit_codes(read)]
    for message in (0xA1, 0xA2):
        image, _ = label_image(read, message, GLYPH_SIDE)
        digits.append(pack_mask(image, GLYPH_SIDE))
    return b"".join(digits), alpha


def cook(iso_path):
    with iso_path.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
        texsys = disc.read(*disc.find("DATA/TEXSYS.MRG"))
        texetc = disc.read(*disc.find("DATA/TEXETC.MRG"))
    if digest(elf) != ELF or digest(texsys) != SOURCE:
        raise ValueError("unexpected NTSC-U large-card source")
    read = image_reader(elf)
    back_offset, back = campaign_back_record(read, texetc)
    records = [category_record(texsys, i) for i in range(4)] + [(back_offset, back)]
    order = storage_order(PAGE_WIDTH, 512)
    coordinate = [twiddled(n, 0, 512) for n in range(PAGE_WIDTH)]
    scanline = [twiddled(0, n, 512) for n in range(PAGE_HEIGHT)]

    package = bytearray()
    ranges = []

    def emit(data):
        stored = (len(data) + SECTOR - 1) // SECTOR * SECTOR
        entry = dict(offset=len(package), stored_bytes=stored, logical_bytes=len(data),
                     sha256=digest(data))
        ranges.append(entry)
        package.extend(data.ljust(stored, b"\0"))
        return len(ranges) - 1

    maps, palettes, source = [], [], []
    for i, (offset, record) in enumerate(records):
        bitmap, palette = validated_bitmap(record)
        maps.append(bitmap)
        palettes.append(palette)
        source.append(dict(archive="TEXSYS" if i < 4 else "TEXETC", offset=offset, bytes=len(record),
                           sha256=digest(record), palette=emit(struct.pack("<256H", *palette)),
                           category=3 if i < 4 else 9, slot=i if i < 4 else 0))

    images, roles, known = [], [], {}
    for role in range(12):
        physical_back = role >= 10
        table_role = role - 2 if physical_back else role
        slot, pad, x0, y0, x1, y1 = struct.unpack("<BB4H", read(TABLE + (10 + table_role) * 10, 10))
        if (pad != 0 or slot >= 4 or (x1 - x0, y1 - y0) != (WIDTH, HEIGHT) or
                not 0 <= x0 < x1 <= PAGE_WIDTH or not 0 <= y0 < y1 <= PAGE_HEIGHT):
            raise ValueError("unexpected large-card role rectangle")
        if physical_back and slot != 3:
            raise ValueError("physical back no longer shares the concealed rectangle")
        src = 4 if physical_back else slot
        key = (src, x0, y0)
        if key not in known:
            bitmap, palette = maps[src], palettes[src]
            row_data = bytes(bitmap[order[scanline[y] | coordinate[x]]]
                             for y in range(y0, y1) for x in range(x0, x1))
            chunks = []
            for row in range(0, HEIGHT, CHUNK_ROWS):
                end = min(HEIGHT, row + CHUNK_ROWS)
                chunks.append(dict(row=row, rows=end - row, range=emit(row_data[row*WIDTH:end*WIDTH])))
            decoded = [palette[index] for index in row_data]
            vectors = {(decoded[y*WIDTH + x], decoded[(y+1)*WIDTH + x],
                        decoded[y*WIDTH + x+1], decoded[(y+1)*WIDTH + x+1])
                       for y in range(0, HEIGHT, 2) for x in range(0, WIDTH, 2)}
            known[key] = len(images)
            images.append(dict(source=src, rect=[x0, y0, x1, y1], chunks=chunks,
                               argb1555_sha256=digest(struct.pack(f"<{len(decoded)}H", *decoded)),
                               colors=len(set(decoded)), exact_2x2_vectors=len(vectors)))
        # 8/9 use the concealed palette. 10/11 are real category-9 backs.
        roles.append(known[key])

    auxiliary, layers, coords = aux_layers(read, texsys)
    aux = emit(auxiliary)
    fixed_fonts, alpha = fonts(read)
    font_range = emit(fixed_fonts)
    names, known_masks = [], {}
    for message in range(CARD_BASE, CARD_BASE + CARD_COUNT):
        rows, _ = label_image(read, message, NAME_LIMIT)
        width = len(rows[0])
        data = pack_mask(rows, width)
        key = (width, data)
        if key not in known_masks:
            known_masks[key] = emit(data)
        names.append(dict(message=message, width=width, range=known_masks[key]))
    return package, dict(path=PATH, bytes=len(package), sha256=digest(package), source_elf=ELF,
                         source_archives={"TEXSYS": SOURCE, "TEXETC": ARCHIVE_SHA}, sources=source,
                         width=WIDTH, height=HEIGHT, crop_encoding="row-major palette indices",
                         palette_encoding="ARGB1555 little-endian", images=images, roles=roles, ranges=ranges,
                         composition=dict(coords=coords, argb1555_aux_range=aux, aux_layers=layers,
                                          digits_range=font_range, font_alpha=alpha, names=names))


def emit_layout(manifest):
    layout = manifest["composition"]
    lines = ["/* Private authored full-size card layout. */", "enum {"]
    for name, (x, y) in layout["coords"].items():
        lines.append(f"    LARGE_{name.upper()}_X = {x}, LARGE_{name.upper()}_Y = {y},")
    lines += ["};", "static const uint8_t large_card_alpha[] = {" +
              ", ".join(map(str, layout["font_alpha"])) + "};",
              "static const uint16_t large_picture_offsets[192] = {"]
    offsets = [twiddled(0, (2 * n + 1) // 3, 128) for n in range(192)]
    for start in range(0, len(offsets), 12):
        lines.append("    " + ", ".join(map(str, offsets[start:start+12])) + ",")
    return "\n".join(lines + ["};", ""])


def emit_ranges(manifest):
    images = manifest["images"]
    composition = manifest["composition"]
    lines = [f'enum {{ DUEL_LARGE_CARD_FILE_BYTES = {manifest["bytes"]},',
             f'       DUEL_LARGE_CARD_BADGE_RANGE = {composition["argb1555_aux_range"]},',
             f'       DUEL_LARGE_CARD_DIGIT_RANGE = {composition["digits_range"]},',
             f'       DUEL_LARGE_CARD_FIRST_NAME = {CARD_BASE} }};',
             "static const struct { uint16_t sector, bytes; uint8_t sha256[32]; } duel_large_card_ranges[] = {"]
    for entry in manifest["ranges"]:
        identity = ", ".join(f"0x{byte:02x}" for byte in bytes.fromhex(entry["sha256"]))
        sector, tail = divmod(entry["offset"], SECTOR)
        size = entry["logical_bytes"]
        if tail or sector > 65535 or not 0 < size <= 32768:
            raise ValueError("large-card extent does not fit the read descriptor")
        lines.append(f'    {{{sector}, {size}, {{{identity}}}}},')
    lines += ["};", "static const uint8_t duel_large_card_roles[] = {" +
              ", ".join(map(str, manifest["roles"])) + "};",
              "static const uint16_t duel_large_card_palettes[] = {" +
              ", ".join(str(manifest["sources"][image["source"]]["palette"]) for image in images) + "};",
              "static const uint16_t duel_large_card_rows[][3] = {"]
    for image in images:
        lines.append("    {" + ", ".join(str(chunk["range"]) for chunk in image["chunks"]) + "},")
    lines += ["};", "static const struct { uint16_t range, width; } duel_large_card_names[] = {"]
    for name in composition["names"]:
        lines.append(f'    {{{name["range"]}, {name["width"]}}},')
    return "\n".join(lines + ["};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    package, manifest = cook(options.iso)
    options.output.mkdir(parents=True, exist_ok=True)
    (options.output / "DUELLARG.PVR").write_bytes(package)
    (options.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (options.output / "duel_large_card_layout.inc").write_text(emit_layout(manifest))
    (options.output / "duel_large_card_ranges.inc").write_text(emit_ranges(manifest))


if __name__ == "__main__":
    main()
