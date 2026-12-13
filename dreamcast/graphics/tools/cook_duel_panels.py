"""Cook the practice panels' original large digits and mini portraits."""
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
LATER_PORTRAIT_PAIRS = ((58, 0), (60, 21))
PORTRAIT_HASHES = {
    60: "240d9b41bf87782ad647970268e3faa4e29a896f949a7304b8737e1724c319ac",
    0: "1a9d5572eae36cfcae676bfde5abd5ec64e2b757e7e8645faa65386e5f2649cf",
    21: "8df8cfa3e097dabadbe6f5cd0b109e95c1701f797ff0d3408bee38490e19850f",
    58: "3627e5b9b6e401bc69ed488c998ef0c9e24096620cb152cd5418426184b3d23d",
}
PICMINI_SHA256 = "9524d421606bbb1ae3758d148938def8403b35576c026317a25267b4146177ca"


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


def encode_pairs(records):
    surface = bytearray(128 * 32 * 2)
    for slot, (record, width) in enumerate(records):
        original = struct.unpack_from("<256H", record, 288)
        for y in range(32):
            for x in range(40):
                index = record[896 + y * width + min(x, width - 1)]
                csm1 = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
                color = original[csm1]
                argb = (color & 0x83E0) | ((color & 31) << 10) | ((color >> 10) & 31)
                at = twiddled(64 * slot + x, y, 32)
                struct.pack_into("<H", surface, 2 * at, argb)
    return surface


def encode_portraits(read_row, rows):
    records = []
    for row in rows:
        record = read_row(row)
        if (digest(record) != PORTRAIT_HASHES[row] or record[:4] != b"RH2\0" or
                struct.unpack_from("<4H", record, 80) != (19, 2, 40, 32) or
                struct.unpack_from("<I", record, 32)[0] != 800 or
                struct.unpack_from("<2I", record, 848) != (40, 32)):
            raise ValueError(f"unexpected linear portrait row {row}")
        records.append((record, 40))
    return encode_pairs(records)


def cook(path):
    with path.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
        if digest(elf) != ELF:
            raise ValueError("unexpected NTSC-U player-panel source")
        digits, palette, codes = encode_digits(image_reader(elf))
        offset, length = disc.find("DATA/PICMINI.MRG")
        if (max(PORTRAIT_ROWS) + 1) * 4096 > length:
            raise ValueError("retail portrait archive omits an enrolled row")
        portraits = encode_portraits(lambda row: disc.read(offset + row * 2, 4096), PORTRAIT_ROWS)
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
                    portrait_sha256=[PORTRAIT_HASHES[row] for row in PORTRAIT_ROWS], digit_message=0x15, glyph_codes=codes,
                    package_bytes=len(payload), sha256=digest(payload), ranges=spans)
    return payload, manifest


def cook_later_portraits(path):
    archive = path.read_bytes()
    if digest(archive) != PICMINI_SHA256:
        raise ValueError("unexpected NTSC-U DATA/PICMINI.MRG")
    payload = bytearray()
    ranges = []
    for rows in LATER_PORTRAIT_PAIRS:
        surface = encode_portraits(lambda row: archive[row * 4096:(row + 1) * 4096], rows)
        ranges.append(dict(kind="ARGB1555", width=128, height=32, rows=rows,
                           source_sha256=[PORTRAIT_HASHES[row] for row in rows],
                           offset=len(payload), bytes=len(surface), sha256=digest(surface)))
        payload.extend(surface)
    return payload, dict(schema="dotrdc-duel-panel-portraits-v1", path="/cd/UI/DUELPT2.PVR",
                         source="DATA/PICMINI.MRG", source_sha256=PICMINI_SHA256,
                         package_bytes=len(payload), sha256=digest(payload), ranges=ranges)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="NTSC-U ISO, or extracted PICMINI.MRG with --later-portraits")
    parser.add_argument("--later-portraits", action="store_true", help="cook the Lesson 2 and 3 pairs")
    parser.add_argument("new_directory", type=Path)
    args = parser.parse_args()
    if args.new_directory.exists():
        parser.error("output directory already exists")
    payload, manifest = (cook_later_portraits if args.later_portraits else cook)(args.source)
    with tempfile.TemporaryDirectory(dir=args.new_directory.parent) as tmp:
        root = Path(tmp) / "duel-panels"
        root.mkdir()
        (root / Path(manifest["path"]).name).write_bytes(payload)
        (root / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
        root.rename(args.new_directory)


if __name__ == "__main__":
    main()
