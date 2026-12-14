"""Extend the verified card font in its unused cells, leaving Practice alone."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

# Tabs, leader abilities, modal copy and every card's special text.
MESSAGES = (*range(101,114), 124, *range(146,167), 170, 173, *range(1174,2028),
            *range(71,81), *range(136,141), 3, 4, *range(129,136), *range(141,146),
            *range(125,129), # Trade confirmation, exit, warning and notice
            95, 96, *range(115,124), *range(258,282)) # Duel result, options and rule notices


def recipes(read):
    words = struct.unpack("<74252H", read(0x2d49d4, 74252*2))
    offsets = struct.unpack("<3073I", read(0x2d19d0, 3073*4))
    newline = words[offsets[0]] & 8191

    def decode(message):
        result = []
        def one(at, depth):
            if depth > 32 or len(result) >= 1024:
                raise ValueError(f"oversize Deck Edit message {message}")
            op = words[at]
            code = op & 8191
            if op & 0x4000:
                pos = offsets[words[at+1] & 0x3fff] + (code >> 6)
                end = pos + (code & 63)
                while pos < end:
                    pos += one(pos, depth+1)
                    if pos > end:
                        raise ValueError("split message instruction")
                    if words[pos-1] & 0x8000:
                        break
                return 2
            if code >= 369:
                raise ValueError("unsupported glyph")
            result.append(None if code == newline else (code, 12 if op & 0x2000 else 22))
            return 1
        pos = offsets[message]
        while True:
            pos += one(pos, 0)
            if words[pos-1] & 0x8000:
                break
        return result

    # Same order as cook_duel_banner_font. Do not renumber existing card names.
    base = (*range(28,30), *range(31,69), *range(81,95), *range(320,1174))
    glyphs = sorted({item[0] for m in base for item in decode(m) if item} | {335})
    lines = {m:decode(m) for m in MESSAGES}
    glyphs += sorted({item[0] for line in lines.values() for item in line if item} - set(glyphs))
    if len(glyphs) > 100:
        raise ValueError("Deck Edit exceeds the 256x256 font")
    lookup = {g:i for i,g in enumerate(glyphs)}
    tokens = bytearray()
    offsets_by_line = {}
    records = bytearray(2028*6)
    for m, line in lines.items():
        coded = bytes(127 if not item else lookup[item[0]] | (128 if item[1]==12 else 0) for item in line)
        if coded not in offsets_by_line:
            offsets_by_line[coded] = len(tokens)
            tokens.extend(coded)
        widths = [0]
        for item in line:
            if not item:
                widths.append(0)
            else:
                widths[-1] += item[1]
        struct.pack_into("<HHH", records, m*6, offsets_by_line[coded], len(coded), max(widths))
    return glyphs, records, tokens


def emit(lines, read):
    _, records, tokens = recipes(read)
    for name, data in (("dotr_deck_messages",records), ("dotr_deck_tokens",tokens)):
        lines.extend((f'.section .rodata.{name},"a",@progbits', '.balign 4',
                      f'.global _{name}', f'_{name}:'))
        lines.extend('.byte '+','.join(map(str,data[i:i+32])) for i in range(0,len(data),32))


def cook(elf):
    from cook_duel_banner_font import cook as banner, image_reader, twiddled
    pixels, original, _ = banner(elf)
    read = image_reader(elf)
    glyphs, records, tokens = recipes(read)
    count = len(original["glyph_codes"])
    if glyphs[:count] != original["glyph_codes"] or len(pixels)!=32768:
        raise ValueError("unexpected card atlas")
    for i, glyph in enumerate(glyphs):
        raster = read(0x2f8dec+glyph*242,242)
        for y in range(22):
            for x in range(22):
                index = twiddled(i%10*24+x,i//10*24+y,256)
                value = raster[y*11+x//2] >> (4*(x&1)) & 15
                shift = (index&1)*4
                if i<count and pixels[index//2] >> shift & 15 != value:
                    raise ValueError("card atlas preimage")
                pixels[index//2] |= value << shift
    return pixels, dict(path="/cd/UI/DECKFONT.PVR", bytes=len(pixels), glyphs=len(glyphs),
                        messages=len(MESSAGES), recipe_bytes=len(records)+len(tokens),
                        sha256=hashlib.sha256(pixels).hexdigest())


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf",type=Path)
    parser.add_argument("out",type=Path)
    args=parser.parse_args()
    if args.elf.suffix.lower()==".iso":
        from cook_duel_panels import Iso
        with args.elf.open("rb") as stream:
            disc=Iso(stream)
            elf=disc.read(*disc.find("SLUS_205.15"))
    else:
        elf=args.elf.read_bytes()
    pixels, manifest=cook(elf)
    args.out.mkdir(exist_ok=True,parents=True)
    (args.out/"DECKFONT.PVR").write_bytes(pixels)
    (args.out/"deck-font.json").write_text(json.dumps(manifest,indent=2)+"\n")
    print(manifest)
