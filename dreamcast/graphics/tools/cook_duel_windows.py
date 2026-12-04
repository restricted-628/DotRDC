"""Cook the two retail duel-window texture slots as exact PAL8 surfaces."""
import argparse
import json
from pathlib import Path
import struct
import tempfile

from cook_card_frame import Iso, RECORDS, SOURCE, source_index
from cook_practice import ELF
from monster_inventory import digest

DISC_PATH = "/cd/UI/DUELHUD.PVR"
SIDE = 256
SECTOR = 2048


def encode_palette(data, record):
    words = struct.unpack_from("<256H", data, record + 624)
    palette = []
    for index in range(256):
        csm1 = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
        word = words[csm1]
        red, green, blue = (((word >> shift) & 31) * 255 // 31 for shift in (0, 5, 10))
        alpha = 255 if word & 0x8000 else 0
        palette.append((alpha << 24) | (red << 16) | (green << 8) | blue)
    return struct.pack("<256I", *palette)


def encode(iso_path):
    with iso_path.open("rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        data = iso.read(*iso.find("DATA/TEXSYS.MRG"))
    if digest(elf) != ELF or digest(data) != SOURCE:
        raise ValueError("unexpected NTSC-U duel-window source")

    spread = [sum(((value >> bit) & 1) << (2 * bit) for bit in range(8))
              for value in range(SIDE)]
    bank_payload = bytearray()
    texture_payloads = []
    source_records = []
    for slot, record in sorted(RECORDS.items()):
        length, = struct.unpack_from("<I", data, record + 8)
        signature = data[record:record + 4]
        dimensions = struct.unpack_from("<4H", data, record + 80)
        if (signature != b"RH2\0" or dimensions != (19, 2, SIDE, SIDE)
                or length != 1136 + 8 * (96 + 8192) or record + length > len(data)):
            raise ValueError(f"unexpected duel-window texture slot {slot}")
        bank_payload.extend(encode_palette(data, record))

        surface = bytearray(SIDE * SIDE)
        for y in range(SIDE):
            for x in range(SIDE):
                surface[spread[y] | (spread[x] << 1)] = source_index(data, record, x, y)
        source_records.append(dict(slot=slot, source_offset=record, source_bytes=length,
                                   source_sha256=digest(data[record:record + length])))
        texture_payloads.append((slot, surface))

    if len(bank_payload) != SECTOR:
        raise ValueError("expected one sector of separate palettes")
    package = bytearray(bank_payload)
    ranges = [dict(kind="palette_argb8888", offset=0, bytes=SECTOR, sha256=digest(bank_payload))]
    for bank, (slot, surface) in enumerate(texture_payloads):
        ranges.append(dict(kind="PAL8", slot=slot, palette_offset=bank * 1024,
                           x=0, y=0, width=SIDE, height=SIDE,
                           offset=len(package), bytes=len(surface), sha256=digest(surface)))
        package.extend(surface)
    return package, dict(schema="dotrdc-duel-windows-v1", path=DISC_PATH,
                         source_elf_sha256=ELF, source_archive="DATA/TEXSYS.MRG",
                         source_archive_sha256=SOURCE, source_category=3,
                         source_records=source_records, package_bytes=len(package),
                         sha256=digest(package), ranges=ranges)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("new_directory", type=Path)
    args = parser.parse_args()
    output = args.new_directory
    if output.exists():
        parser.error("output directory already exists")
    package, manifest = encode(args.iso)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        root = Path(tmp) / "duel"
        root.mkdir()
        (root / "DUELHUD.PVR").write_bytes(package)
        (root / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
        root.rename(output)


if __name__ == "__main__":
    main()
