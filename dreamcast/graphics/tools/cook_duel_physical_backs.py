"""Cook the small physical card backs admitted by campaign mode 11."""
import argparse
import json
from pathlib import Path
import struct

from cook_card_frame import Iso
from cook_duel_card_skins import encode_palette, HEIGHT, pal32, SECTOR, TABLE, WIDTH
from cook_duel_panels import twiddled
from cook_practice import ELF
from monster_inventory import digest, extent, image_reader
from rh2_surface import indexed_uploads, storage_order

PATH = "/cd/UI/DUELBACK.PVR"
ARCHIVE_SHA = "5f0890347e09941399ab5a9c4a7c02e2cb0c5e630d65963abe1f3627f9d0ced4"
RECORD_SHA = "4d968d751ff1cd0551e3520ff3b2f48ba47956422910361b894ab6e529f71e73"
SOURCE_WIDTH, SOURCE_HEIGHT = 512, 384


def campaign_back_record(read, archive):
    if digest(archive) != ARCHIVE_SHA:
        raise ValueError("unexpected NTSC-U card-back archive")
    offsets = struct.unpack("<4I", read(0x293CC0, 16))
    if offsets != (0, 360448, 563200, 698368):
        raise ValueError("unexpected TEXETC group spans")
    group = extent(archive, offsets[1], offsets[2] - offsets[1])
    count, = struct.unpack_from("<I", group, 8)
    record = extent(group, 0, count)
    if record[:4] != b"RH2\0" or digest(record) != RECORD_SHA:
        raise ValueError("unexpected campaign category-9 ID 0 record")
    if struct.unpack_from("<4H", record, 80) != (19, 2, SOURCE_WIDTH, SOURCE_HEIGHT):
        raise ValueError("unexpected indexed source geometry")
    return offsets[1], record


def cook(iso_path):
    with iso_path.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
        archive = disc.read(*disc.find("DATA/TEXETC.MRG"))
    if digest(elf) != ELF:
        raise ValueError("unexpected NTSC-U card-back executable")
    read = image_reader(elf)
    offset, record = campaign_back_record(read, archive)
    palette = encode_palette(record)
    transparent = next(i for i, color in enumerate(palette) if color == 0)
    palette_data = struct.pack("<256I", *(pal32(word) for word in palette))
    package = bytearray(palette_data.ljust(SECTOR, b"\0"))
    ranges = [{"offset": 0, "logical_bytes": 1024, "stored_bytes": SECTOR,
               "sha256": digest(palette_data)}]

    uploaded, direct = indexed_uploads(record, SOURCE_WIDTH, SOURCE_HEIGHT)
    if direct:
        raise ValueError("expected GS page uploads")
    order = storage_order(SOURCE_WIDTH, 512)
    roles = []
    for side in range(2):
        slot, pad, x0, y0, x1, y1 = struct.unpack("<BB4H", read(TABLE + (8 + side) * 10, 10))
        if (slot, pad, x0, y0, x1, y1) != (4, 0, 360, side*180, 480, side*180+180):
            raise ValueError("unexpected small-card source rectangle")
        indices = bytearray([transparent]) * (WIDTH * HEIGHT)
        for y in range(y1 - y0):
            for x in range(x1 - x0):
                indices[twiddled(x, y, WIDTH)] = uploaded[order[twiddled(x+x0, y+y0, 512)]]
        roles.append({"side": side, "slice": [x0, y0, x1, y1],
                      "decoded_rgba1555_sha256": digest(struct.pack(
                          f"<{len(indices)}H", *(palette[i] for i in indices)))})
        ranges.append({"offset": len(package), "logical_bytes": len(indices),
                       "stored_bytes": len(indices), "sha256": digest(indices)})
        package.extend(indices)
    return package, {
        "path": PATH, "bytes": len(package), "sha256": digest(package),
        "source_elf_sha256": ELF, "source_archive_sha256": ARCHIVE_SHA,
        "source": {"mode": 11, "set": 16, "category": 9, "id": 0,
                   "offset": offset, "size": len(record), "sha256": RECORD_SHA},
        "roles": roles, "ranges": ranges,
    }


def emit_ranges(manifest):
    lines = [
        f'enum {{ DUEL_CARD_BACK_FILE_BYTES = {manifest["bytes"]} }};',
        'static const dotr_model_extent_t duel_card_back_ranges[3] = {',
    ]
    for entry in manifest["ranges"]:
        sha = ", ".join(f"0x{v:02x}" for v in bytes.fromhex(entry["sha256"]))
        lines.append(f'    {{.offset = {entry["offset"]}, .logical_bytes = {entry["logical_bytes"]},'
                     f' .stored_bytes = {entry["stored_bytes"]}, .sha256 = {{{sha}}}}},')
    return "\n".join(lines + ['};', ''])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    package, manifest = cook(args.iso)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELBACK.PVR").write_bytes(package)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (args.output / "duel_card_back_ranges.inc").write_text(emit_ranges(manifest))


if __name__ == "__main__":
    main()
