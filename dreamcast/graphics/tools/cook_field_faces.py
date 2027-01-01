"""Fuse the exact field artwork and name samples; leave gallery VQ intact."""
from hashlib import sha256
import re
import struct

PATH = "UI/FLDFACE.BIN"
OLD = "UI/DUELLARG.PVR"
COUNT = 854
STRIDE = 3072


def spread(n):
    return sum(((n >> bit) & 1) << (2 * bit) for bit in range(7))


def mask(data, width, start):
    # Sample only columns/rows hit on the field's four-pixel grid.
    pitch = (width + 1) // 2
    if len(data) != 22 * pitch:
        raise ValueError("bad packed mask stride")
    return bytes((data[y*pitch + x//2] >> (4*(x & 1))) & 15
                 for y in range(2, 22, 4) for x in range(start, width, 4))


def clash_layers(header, chunk, names, badges, alpha):
    """Half-scale frames in upload order, followed by one name sector per card."""
    def values(name):
        block = header.split("duel_large_card_" + name, 1)[1].split("=", 1)[1].split(";", 1)[0]
        return list(map(int, re.findall(r"\d+", block)))

    roles, palettes, bands = map(values, ("roles", "palettes", "rows"))
    # Skip complete Morton blocks covered by the picture. The rest is
    # expanded forwards from byte 45056 in the existing 64 KiB hand slot.
    coords = sorted((((y // 128) << 14) + 2*spread(x) + spread(y & 127), x, y)
                    for y in range(184) for x in range(128)
                    if not (16 <= x < 112 and 44 <= y < 136))
    spans = []
    for src, (dst, x, y) in enumerate(coords):
        if 2*dst+1 >= 45056+src:
            raise ValueError("clash expansion overwrites unread indices")
        if not spans or spans[-1][1] != dst:
            spans.append([dst, dst])
        spans[-1][1] += 1
    if len(coords) != 14720 or len(roles) != 12:
        raise ValueError("unexpected clash frame layout")

    stars = [badges[y*16+x] for first in (0, 1) for y in range(1,16,2)
             for x in range(first,16,2)]
    attrs = [badges[256+a*576+y*24+x] for a in range(9)
             for y in range(1,24,2) for x in range(1,24,2)]
    payload = bytearray()
    for role in roles[:8]:
        pixels = b"".join(chunk(i) for i in bands[role*3:role*3+3])
        colors = chunk(palettes[role])
        if len(pixels) != 256*368 or len(colors) != 512:
            raise ValueError("incomplete clash frame")
        frame = bytes(pixels[(2*y+1)*256+2*x+1] for _, x, y in coords)
        frame += colors + struct.pack("<1424H", *stars, *attrs)
        payload.extend(frame.ljust(9*2048, b"\0"))

    # Average coverage, not palette indices. Retain thin strokes even
    # on odd-width names and keep the name independent of alternate art.
    for index, width in names:
        data = chunk(index)
        pitch = (width+1)//2
        def ink(x, y):
            if x >= width:
                return 0
            return alpha[(data[y*pitch+x//2] >> (4*(x&1))) & 15]
        name = bytes((ink(x,y)+ink(x+1,y)+ink(x,y+1)+ink(x+1,y+1)+2)//4
                     for y in range(0,22,2) for x in range(0,192,2))
        payload.extend(name.ljust(2048, b"\0"))
    return payload, spans


def cook(bundle, dest):
    # selected_inputs authenticates the archived private recipes and files.
    header = (bundle/"headers/duel_large_card_ranges.inc").read_text()
    detail = (bundle/"files"/OLD).read_bytes()
    gallery = (bundle/"files/DATA/PICTURE.VQ").read_bytes()
    ranges = [(int(i)*2048, int(n)) for i, n in re.findall(r"\{(\d+), (\d+), \{0x", header)]
    names = [(int(i), int(w)) for i, w in re.findall(r"\{(\d+), (\d+)\},", header.split("duel_large_card_names[] = {")[1])]
    if len(names) != COUNT or len(gallery) != 871*18432:
        raise ValueError("unexpected field name or picture table")

    def chunk(index):
        start, size = ranges[index]
        return detail[start:start+size]

    def role(name):
        return chunk(int(re.search(r"DUEL_LARGE_CARD_" + name + r"_RANGE = (\d+)", header)[1]))

    # The first sample is two texels into the illustration horizontally
    # and zero vertically (origin 32,86). Gather twiddled 128-square IDs.
    axis = [[spread((2*(4*i + first)+1)//3) for i in range(48)] for first in (2, 0)]
    offsets = [2048 + 2*x + y for y in axis[1] for x in axis[0]]
    payload = bytearray()
    for card, (index, width) in enumerate(names):
        picture = gallery[card*18432:(card+1)*18432]
        palette = [v | 0x8000 for v, in struct.iter_unpack("<H6x", picture[:2048])]
        art = bytes(picture[i] for i in offsets)
        if not 0 < width <= 192:
            raise ValueError("unexpected card label width")
        label = mask(chunk(index), width, 0)
        pitch = (width+3)//4
        name = b"".join(label[i:i+pitch].ljust(48, b"\0") for i in range(0,len(label),pitch))
        record = struct.pack("<256H", *palette) + art + name
        if len(record) != 3056:
            raise ValueError("bad field face record")
        payload.extend(record.ljust(STRIDE, b"\0"))

    # Two 3 KiB records occupy three sectors. Hash the exact two-sector
    # window of each, including its neighbour's overlapped 1 KiB.
    hashes = []
    for i in range(COUNT):
        start = (i*STRIDE) & ~2047
        hashes.append(sha256(payload[start:start+4096]).digest())
    layout = (bundle/"headers/duel_large_card_layout.inc").read_text()
    alpha = list(map(int, re.findall(r"\d+", layout.split("large_card_alpha[] = {")[1].split("}")[0])))
    badges = struct.unpack("<5440H", role("BADGE"))
    extra, spans = clash_layers(header, chunk, names, badges, alpha)
    payload.extend(extra)
    target = dest/PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(payload)

    def table(name, rows, ctype="uint8_t"):
        return (f"static const {ctype} {name}[][{len(rows[0])}] = {{\n" +
                "".join("    {" + ",".join(map(str, row)) + "},\n" for row in rows) + "};\n")

    recipe = dest/"field_faces.inc"
    recipe.write_text(table("field_face_hash", hashes))
    stars = [[badges[y*16+x] for y in range(2,16,4) for x in range(first,16,4)]
             for first in range(4)]
    attrs = [[badges[256+a*576+y*24+x] for y in range(2,24,4) for x in range(2,24,4)]
             for a in range(9)]
    digits = role("DIGIT")
    # Numeric columns alternate two alignments. Labels start at x=110.
    glyphs = [mask(digits[i*242:(i+1)*242],22,first).ljust(30, b"\0")
              for first in (1,3) for i in range(10)]
    glyphs.extend(mask(digits[i*242:(i+1)*242],22,0) for i in (10,11))
    layers = dest/"field_layers.inc"
    columns = ",".join(str(2 * spread(x)) for x in range(8, 56))
    layers.write_text("static const uint16_t field_columns[] = {" + columns + "};\n" +
                      table("field_stars", stars, "uint16_t") +
                      table("field_attrs", attrs, "uint16_t") + table("field_masks", glyphs) +
                      table("clash_spans", spans, "uint16_t"))
    return target, recipe, layers
