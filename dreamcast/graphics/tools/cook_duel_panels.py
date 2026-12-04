"""Cook the first practice panels' original large digits and mini portraits."""
import argparse
import json
from pathlib import Path
import struct
import tempfile

from cook_card_frame import Iso
from cook_practice import ELF
from monster_inventory import digest, image_reader

PATH = "/cd/UI/DUELPNL.PVR"
PORTRAIT_ROWS = (60, 0)
PORTRAIT_HASHES = (
    "240d9b41bf87782ad647970268e3faa4e29a896f949a7304b8737e1724c319ac",
    "1a9d5572eae36cfcae676bfde5abd5ec64e2b757e7e8645faa65386e5f2649cf",
)


def read_digit_codes(read):
    def word(at):
        if not 0 <= at < 74252:
            raise ValueError("digit text word outside the retail message table")
        return struct.unpack("<H", read(0x2D49D4 + 2 * at, 2))[0]

    def offset(message):
        if not 0 <= message < 3073:
            raise ValueError("digit reference outside the retail message table")
        return struct.unpack("<I", read(0x2D19D0 + 4 * message, 4))[0]

    codes = []

    def trace(at, depth):
        if depth > 8 or len(codes) >= 13:
            raise ValueError("digit text exceeded its expected extent")
        opcode = word(at)
        code = opcode & 8191
        if opcode & 0x4000:
            start = offset(word(at + 1) & 0x3FFF) + ((code >> 6) & 127)
            remaining = code & 63
            while remaining:
                words = trace(start, depth + 1)
                if word(start + words - 1) & 0x8000:
                    break
                remaining -= words
                if remaining < 0:
                    raise ValueError("digit reference cuts an instruction")
                start += words
            return 2
        if opcode & 0x2000 or code >= 369:
            raise ValueError("expected a full-width duel digit")
        codes.append(code)
        return 1

    at = offset(0x15)
    for _ in range(16):
        step = trace(at, 0)
        if word(at + step - 1) & 0x8000:
            if codes != [0x46, *range(0x3D, 0x46), 0x1E, 0x50, 0x14F]:
                raise ValueError("unexpected digits and punctuation in message 0x15")
            return codes[:10]
        at += step
    raise ValueError("unterminated digit text")


def twiddled(x, y, side):
    local_x = x % side
    local_y = y % side
    interleaved = sum(((local_y >> i) & 1) << (2 * i) |
                      ((local_x >> i) & 1) << (2 * i + 1)
                      for i in range(side.bit_length() - 1))
    return (x // side + y // side) * side * side + interleaved


def encode_digits(read):
    codes = read_digit_codes(read)
    surface = bytearray(128 * 64 // 2)
    for i, code in enumerate(codes):
        glyph = read(0x2F8DEC + code * 242, 242)
        for y in range(22):
            for x in range(22):
                index = (glyph[y * 11 + x // 2] >> (4 * (x & 1))) & 15
                at = twiddled(24 * (i % 5) + x, 24 * (i // 5) + y, 64)
                surface[at // 2] |= index << (4 * (at & 1))

    # SzMsg_DrawRect uses RGB 255, alpha 128 for the large LP digits.
    # Preserve all the original palette opacity levels and bake RGB modulation.
    color = read(0x293078, 4)
    if color != bytes((255, 255, 255, 128)):
        raise ValueError("unexpected retail digit modulation")
    palette = []
    for opacity, gray in zip(read(0x2CFC70, 16), read(0x2CFCA0, 16)):
        alpha = min(255, (opacity * 255 + 64) // 128)
        rgb = min(255, (gray * 255) >> 7)
        palette.append(alpha << 24 | rgb * 0x010101)
    return surface, palette, codes


def encode_portraits(disc):
    offset, length = disc.find("DATA/PICMINI.MRG")
    if max(PORTRAIT_ROWS) * 4096 + 4096 > length:
        raise ValueError("retail portrait archive omits an enrolled row")
    surface = bytearray(128 * 32 * 2)
    for slot, (row, identity) in enumerate(zip(PORTRAIT_ROWS, PORTRAIT_HASHES)):
        record = disc.read(offset + row * 2, 4096)
        if (digest(record) != identity or record[:4] != b"RH2\0" or
                struct.unpack_from("<4H", record, 80) != (19, 2, 40, 32) or
                struct.unpack_from("<I", record, 32)[0] != 800 or
                struct.unpack_from("<2I", record, 848) != (40, 32)):
            raise ValueError(f"unexpected linear portrait row {row}")
        original = struct.unpack_from("<256H", record, 288)
        for y in range(32):
            for x in range(40):
                index = record[896 + y * 40 + x]
                csm1 = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
                color = original[csm1]
                argb = (color & 0x83E0) | ((color & 31) << 10) | ((color >> 10) & 31)
                at = twiddled(64 * slot + x, y, 32)
                struct.pack_into("<H", surface, 2 * at, argb)
    return surface


def cook(path):
    with path.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
        if digest(elf) != ELF:
            raise ValueError("unexpected NTSC-U player-panel source")
        digits, palette, codes = encode_digits(image_reader(elf))
        portraits = encode_portraits(disc)
    native_palette = struct.pack("<16I", *palette).ljust(2048, b"\0")
    payload = native_palette + digits + portraits
    spans = []
    for kind, width, height, start, size in (
            ("palette", 16, 1, 0, 2048), ("PAL4", 128, 64, 2048, 4096),
            ("ARGB1555", 128, 32, 6144, 8192)):
        spans.append(dict(kind=kind, width=width, height=height, offset=start, bytes=size,
                          sha256=digest(payload[start:start + size])))
    manifest = dict(schema="dotrdc-duel-panels-v1", path=PATH, source_elf_sha256=ELF,
                    portrait_archive="DATA/PICMINI.MRG", portrait_rows=PORTRAIT_ROWS,
                    portrait_sha256=PORTRAIT_HASHES, digit_message=0x15, glyph_codes=codes,
                    package_bytes=len(payload), sha256=digest(payload), ranges=spans)
    return payload, manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("new_directory", type=Path)
    args = parser.parse_args()
    if args.new_directory.exists():
        parser.error("output directory already exists")
    payload, manifest = cook(args.iso)
    with tempfile.TemporaryDirectory(dir=args.new_directory.parent) as tmp:
        root = Path(tmp) / "duel-panels"
        root.mkdir()
        (root / "DUELPNL.PVR").write_bytes(payload)
        (root / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
        root.rename(args.new_directory)


if __name__ == "__main__":
    main()
