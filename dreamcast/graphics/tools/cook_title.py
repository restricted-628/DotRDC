"""Cook the NTSC-U title background and menu sheet as sector-exact PAL8 ranges."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import tempfile

from cook_gallery import Iso, index_order

SOURCE = "5f0890347e09941399ab5a9c4a7c02e2cb0c5e630d65963abe1f3627f9d0ced4"
DIMS = ((640, 448), (256, 256))
PAGE_BYTES = 128 * 64


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_title(iso_name):
    with iso_name.open("rb") as stream:
        disc = Iso(stream)
        data = disc.read(*disc.find("DATA/TEXETC.MRG"))
    if digest(data) != SOURCE:
        raise ValueError("unexpected NTSC-U TEXETC.MRG")
    return data


def encode(data):
    records = []
    source_info = []
    palette_payload = bytearray()
    offset = 0
    for width, height in DIMS:
        length = struct.unpack_from("<I", data, offset + 8)[0]
        record = memoryview(data)[offset:offset + length]
        if bytes(record[:4]) != b"RH2\0" or struct.unpack_from("<2H", record, 84) != (width, height):
            raise ValueError("unexpected title surface")
        palette_offset = struct.unpack_from("<I", record, 24)[0] + 96
        packets = struct.unpack_from("<I", record, 32)[0]
        palette = struct.unpack_from("<256H", record, palette_offset)
        for i in range(256):
            word = palette[(i & ~24) | ((i & 8) << 1) | ((i & 16) >> 1)]
            r, g, b = (((word >> shift) & 31) * 255 // 31 for shift in (0, 5, 10))
            a = 255 if word & 0x8000 else 0
            palette_payload.extend(struct.pack("<I", a << 24 | r << 16 | g << 8 | b))
        source_info.append(dict(offset=offset, bytes=length, sha256=digest(record)))
        records.append((record, packets))
        offset += length

    # Reuse the gallery's verified 128x64 GS-page addressing. The lookup's
    # first 64 rows refer to one source page, irrespective of its image stride.
    order = index_order()
    spread = [sum(((i >> b) & 1) << (2*b) for b in range(9)) for i in range(512)]
    package = bytearray(palette_payload)
    ranges = [dict(kind="palette", offset=0, bytes=len(package), sha256=digest(package))]
    tiles = [(0,x,y,w,h) for y,h in ((0,256),(256,128),(384,64)) for x,w in ((0,512),(512,128))]
    for bank, left, top, width, height in [*tiles, (1,0,0,256,256)]:
        record, packets = records[bank]
        payload = bytearray(width * height)
        side = min(width, height)
        for y in range(height):
            sy = top + y
            for x in range(width):
                sx = left + x
                page = (sy // 64) * (DIMS[bank][0] // 128) + sx // 128
                source_byte = order[(spread[sx % 128] << 1) | spread[sy % 64]]
                square = (x // side + y // side) * side * side
                native = square + (spread[y % side] | (spread[x % side] << 1))
                payload[native] = record[packets + page*(PAGE_BYTES+96) + 96 + source_byte]
        ranges.append(dict(kind="PAL8", source=bank, palette_offset=bank*1024,
                           x=left, y=top, width=width, height=height, offset=len(package),
                           bytes=len(payload), sha256=digest(payload)))
        package.extend(payload)
    return package, dict(source_sha256=SOURCE, records=source_info, path="UI/TITLE.PVR",
                         package_bytes=len(package), sha256=digest(package), ranges=ranges)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("new_directory", type=Path)
    args = parser.parse_args()
    package, manifest = encode(read_title(args.iso))
    output = args.new_directory
    if output.exists():
        parser.error("output directory already exists")
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        root = Path(tmp) / "title"
        root.mkdir()
        (root / "TITLE.PVR").write_bytes(package)
        (root / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
        root.rename(output)


if __name__ == "__main__":
    main()
