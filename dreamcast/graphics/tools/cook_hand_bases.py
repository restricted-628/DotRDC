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
