"""Precompose the first two campaign conversations from the retail font."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile

from cook_practice import ELF
from cook_duel_panels import twiddled
from monster_inventory import image_reader

sys.path.append(str(Path(__file__).resolve().parents[2] / "storage" / "tools"))
from pack_data_afs import align, pack

TABLE, WORDS, GLYPHS = 0x2D19D0, 0x2D49D4, 0x2F8DEC
MESSAGES = range(0x7ED, 0x804)
PATH = "UI/CAMDIAL.AFS"
PLAYER_NAME, PLAYER_NAME_WITH_INITIAL = 0x8000, 0x8001


def sha(data):
    return hashlib.sha256(data).hexdigest()


def u16(read, address):
    return struct.unpack("<H", read(address, 2))[0]


def offset(read, message):
    if not 0 <= message < (WORDS - TABLE) // 4:
        raise ValueError("message reference outside retail table")
    return struct.unpack("<I", read(TABLE + message * 4, 4))[0]


def recipe(read, message, *, keep_player_name=False):
    used = set()

    def word(index):
        if not 0 <= index < (GLYPHS - WORDS) // 2:
            raise ValueError("message instruction outside retail table")
        used.add(index)
        return u16(read, WORDS + index * 2)

    delimiter = u16(read, WORDS + offset(read, 0) * 2) & 0x1fff
    lines = [[]]

    def trace(index, depth=0):
        if depth >= 8 or len(lines) > 17 or len(lines[-1]) > 53:
            raise ValueError("message exceeds the bounded SzMsg layout")
        opcode = word(index)
        code = opcode & 0x1fff
        if opcode & 0x4000:
            target = word(index + 1) & 0x3fff
            cursor = offset(read, target) + (code >> 6)
            remaining = code & 63
            if keep_player_name and target == 2:
                relative = cursor - offset(read, 2)
                token = {(2, 12): PLAYER_NAME, (0, 14): PLAYER_NAME_WITH_INITIAL}.get((relative, remaining))
                if token is None:
                    raise ValueError(f"unexpected player-name slice in {message:#x}")
                lines[-1].append((token, 0))
                return 2
            while remaining:
                size = trace(cursor, depth + 1)
                if word(cursor + size - 1) & 0x8000:
                    break
                if size > remaining:
                    raise ValueError("reference ends inside a message instruction")
                remaining -= size
                cursor += size
            return 2
        if code == delimiter:
            lines.append([])
        else:
            if code >= 369:
                raise ValueError("message glyph outside the retail font")
            lines[-1].append((code, 12 if opcode & 0x2000 else 22))
        return 1

    cursor = offset(read, message)
    for _ in range(17 * 53 * 2):
        size = trace(cursor)
        if word(cursor + size - 1) & 0x8000:
            break
        cursor += size
    else:
        raise ValueError("unterminated message")
    # Both name setters can mutate those words during play. A page that
    # references either range cannot be replaced with a fixed raster.
    # The player writer touches word 0 and twelve words from 2.
    # The other side's loaded name occupies twelve consecutive words.
    for name, count in ((2, 14), (4, 12)):
        start = offset(read, name)
        if not used.isdisjoint(range(start, start + count)):
            raise ValueError(f"message {message:#x} references the live player name")
    return lines


def render(read, lines):
    width = max(sum(w for _, w in row) for row in lines)
    height = 22 * len(lines)
    tex_w, tex_h = (max(8, 1 << n.bit_length()) for n in (width, height))
    linear = bytearray(width // 2 * height)
    for line, row in enumerate(lines):
        at = 0
        for code, advance in row:
            glyph = read(GLYPHS + code * 242, 242)
            for y in range(22):
                start = (line * 22 + y) * (width // 2) + at
                linear[start:start + advance // 2] = glyph[y * 11:y * 11 + advance // 2]
            at += advance // 2
    native = bytearray(tex_w * tex_h // 2)
    side = min(tex_w, tex_h)
    for y in range(height):
        for x in range(width):
            at = twiddled(x, y, side)
            shade = (linear[y * (width // 2) + x // 2] >> (4 * (x & 1))) & 15
            native[at // 2] |= shade << (4 * (at & 1))
    return bytes(native), {
        "width": tex_w, "height": tex_h, "text_width": width, "text_height": height,
        "line_widths": [sum(w for _, w in row) for row in lines],
        "untwiddled_sha256": sha(linear), "line_count": len(lines),
    }


def cook(executable, output):
    raw = executable.read_bytes()
    if sha(raw) != ELF:
        raise ValueError("unexpected opening dialogue source")
    read = image_reader(raw)
    alphas, colors = read(0x2CFC70, 16), read(0x2CFCA0, 16)
    if any(a > 128 for a in alphas):
        raise ValueError("unexpected over-unity font alpha")
    palette = bytes(channel for a, c in zip(alphas, colors, strict=True)
                    for channel in (c, c, c, (a * 255 + 64) // 128))
    destination = output / PATH
    destination.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix="dotr-camdial-") as working:
        rows = []

        def append(data, **meta):
            path = Path(working) / str(len(rows))
            path.write_bytes(data)
            rows.append((path, dict(bytes=len(data), sha256=sha(data), **meta)))

        append(palette, kind="palette")
        for message in MESSAGES:
            data, meta = render(read, recipe(read, message))
            append(data, kind="text", message=message, **meta)
        receipt = pack(destination, rows)
    receipt.update(schema="dotrdc-opening-dialogue-v1", path="/cd/" + PATH, reader_path=PATH,
                   executable_sha256=ELF, format="twiddled-pal4", palette="argb8888-font-zero")
    for row in receipt["members"]:
        row["sector_bytes"] = align(row["bytes"])
    (output / "ranges.json").write_text(json.dumps(receipt, indent=2) + "\n")
    return receipt


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    receipt = cook(args.executable, args.output)
    print(f"{receipt['sha256']}  {receipt['reader_path']} ({receipt['bytes']} bytes)")
