"""Prepare the five immutable small-card textures from the admitted PAL8 packs."""
import hashlib
import struct

PATH = "UI/HANDBASE.PVR"
SKINS = "2d55716abbe9eb8ffab369e41559f9f402251d531023755634cace0b3f5f0b47"
BACKS = "3a0b352bc5f335db8728befd939e0debd421b196c69d0a347239441ebb84d095"
BAND = 32768


def texel(x, y):
    """Twiddled index in two vertically stacked 128-square tiles."""
    index = (y >> 7) * 16384
    for bit in range(7):
        index |= ((y >> bit) & 1) << (2 * bit)
        index |= ((x >> bit) & 1) << (2 * bit + 1)
    return index


def expand(pack, identity, members):
    data = pack.read_bytes()
    if hashlib.sha256(data).hexdigest() != identity:
        raise ValueError(f"unexpected small-card source: {pack.name}")
    palette = [((a & 128) << 8) | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3)
               for b, g, r, a in struct.iter_unpack("4B", data[:1024])]
    for member in members:
        start = 2048 + member * BAND
        pixels = [palette[index] for index in data[start:start + BAND]]
        # Match duel_card_canvas.c including the bottom right bilinear guard.
        for y in range(180):
            pixels[texel(120, y)] = pixels[texel(119, y)]
        for x in range(121):
            pixels[texel(x, 180)] = pixels[texel(x, 179)]
        yield struct.pack("<32768H", *pixels)


def cook(ui, dest):
    # Selected CARDSKIN roles 7/8/9 alias ranges 5/6/7. Set 16 has its own palette.
    images = [*expand(ui / "CARDSKIN.PVR", SKINS, (5, 6, 7)),
              *expand(ui / "DUELBACK.PVR", BACKS, (0, 1))]
    payload = b"".join(images)
    lines = [f"enum {{ HAND_BASE_FILE_BYTES = {len(payload)} }};",
             "static const dotr_model_extent_t hand_base_ranges[][2] = {"]
    for index, image in enumerate(images):
        lines.append("    {")
        for start in (0, BAND):
            offset = index * len(image) + start
            digest = hashlib.sha256(image[start:start + BAND]).digest()
            sha = ", ".join(f"0x{value:02x}" for value in digest)
            lines.append(f"        {{{offset}, {BAND}, {BAND}, {{{sha}}}}},")
        lines.append("    },")
    lines.append("};")
    pack = dest / PATH
    pack.parent.mkdir(parents=True, exist_ok=True)
    pack.write_bytes(payload)
    header = dest / "hand_base_ranges.inc"
    header.write_text("\n".join(lines) + "\n")
    return pack, header


def cook_crops(ui, dest):
    """Keep complete Morton tiles only where the face needs its frame."""
    data = (ui/"CARDSKIN.PVR").read_bytes()
    if hashlib.sha256(data).hexdigest() != SKINS:
        raise ValueError("unexpected hand skin pack")
    blocks = sorted(texel(x, y) for y in range(0, 180, 8) for x in range(0, 120, 8)
                    if not (12 <= x and x+8 <= 108 and 19 <= y and y+8 <= 115))
    spans = []
    for offset in blocks:
        if spans and spans[-1][1] == offset:
            spans[-1][1] += 64
        else:
            spans.append([offset, offset+64])
    payload = bytearray(data[:2048])
    ranges = []
    for i in range(8):
        start = 2048+i*BAND
        pixels = data[start:start+BAND]
        if i < 5:
            pixels = b"".join(pixels[a:b] for a,b in spans)
            if len(pixels) != 7*2048:
                raise ValueError("hand frame no longer fits seven sectors")
        digest = ",".join(map(str, hashlib.sha256(pixels).digest()))
        ranges.append(f"    {{{len(payload)}, {len(pixels)}, {len(pixels)}, {{{digest}}}}},")
        payload.extend(pixels)
    pack = dest/"UI/HANDSKIN.BIN"
    pack.parent.mkdir(parents=True, exist_ok=True)
    pack.write_bytes(payload)
    table = dest/"hand_skin.inc"
    table.write_text(f"enum {{ HAND_SKIN_BYTES = {len(payload)} }};\n"
                     "static const dotr_model_extent_t hand_skins[] = {\n" +
                     "\n".join(ranges) + "\n};\n")
    layers = dest/"hand_crops.inc"
    # Source 128 -> 96 sample centres and destination twiddled X lanes.
    cols = [f"    {{{texel((2*x+1)*128//192,0)}, {texel(12+x,0)}}}," for x in range(96)]
    layers.write_text("static const uint16_t hand_spans[][2] = {\n" +
                      "".join(f"    {{{a}, {b}}},\n" for a,b in reversed(spans)) +
                      "};\nstatic const uint16_t hand_columns[96][2] = {\n" +
                      "\n".join(cols) + "\n};\n")
    return pack, table, layers
