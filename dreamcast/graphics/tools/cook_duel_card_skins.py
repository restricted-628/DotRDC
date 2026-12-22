"""Cook all stock small-card skins, independently of live art and card stats."""
import argparse
import json
from pathlib import Path
import struct

from cook_card_frame import Iso, SOURCE
from cook_duel_panels import twiddled
from cook_practice import ELF
from monster_inventory import digest, extent, image_reader, words
from rh2_surface import indexed_uploads, representation, storage_order

PATH = "/cd/UI/CARDSKIN.PVR"
RECORD = 803264
SOURCE_WIDTH, SOURCE_HEIGHT = 512, 384
WIDTH, HEIGHT = 128, 256
SECTOR = 2048
TABLE = 0x28FF30


def encode_palette(record):
    at, packet_bytes = words(record, 24, 2)
    if packet_bytes != 608:
        raise ValueError("unexpected small-card CSM1 palette length")
    original = struct.unpack("<256H", extent(record, at + 96, 512))
    palette = []
    for index in range(256):
        color = original[(index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)]
        palette.append((color & 0x83E0) | ((color & 31) << 10) | ((color >> 10) & 31))
    return palette


def pal32(word):
    a = 255 if word & 0x8000 else 0
    r, g, b = (((word >> shift) & 31) * 255 // 31 for shift in (10, 5, 0))
    return a << 24 | r << 16 | g << 8 | b


def open_skin_source(path):
    with path.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
        archive = disc.read(*disc.find("DATA/TEXSYS.MRG"))
    if digest(elf) != ELF or digest(archive) != SOURCE:
        raise ValueError("unexpected retail ELF or TEXSYS")
    length, = words(archive, RECORD + 8, 1)
    record = extent(archive, RECORD, length)
    if record[:4] != b"RH2\0" or struct.unpack_from("<4H", record, 80) != (19, 2, 512, 384):
        raise ValueError("unexpected small-card texture source")
    tex0, = struct.unpack_from("<Q", record, 0x30)
    if ((tex0 >> 20) & 63, (tex0 >> 51) & 15, (tex0 >> 55) & 63) != (19, 2, 0):
        raise ValueError("expected an indexed texture and its CSM1 16-bit palette")
    return image_reader(elf), record


def cook(iso_path):
    read, record = open_skin_source(iso_path)
    uploaded, direct = indexed_uploads(record, SOURCE_WIDTH, SOURCE_HEIGHT)
    if direct:
        raise ValueError("expected GS page uploads for the 512×384 texture")
    # The power-of-two coordinate table also describes the logical 384
    # source rows. Every used page offset must lie inside the upload.
    order = storage_order(SOURCE_WIDTH, 512)
    palette = encode_palette(record)
    transparent = next(i for i, color in enumerate(palette) if color == 0)
    table = [struct.unpack("<BB4H", read(TABLE + i * 10, 10)) for i in range(10)]
    ranges = []
    payloads = []
    roles = []

    for role, (slot, padding, x0, y0, x1, y1) in enumerate(table):
        if (slot != 4 or padding != 0 or x1 - x0 != 120 or y1 - y0 != 180 or
                not 0 <= x0 < x1 <= SOURCE_WIDTH or not 0 <= y0 < y1 <= SOURCE_HEIGHT):
            raise ValueError(f"invalid authored small-card rectangle {role}")
        indices = bytearray([transparent]) * (WIDTH * HEIGHT)
        for y in range(y1 - y0):
            for x in range(x1 - x0):
                source = order[twiddled(x0 + x, y0 + y, 512)]
                indices[twiddled(x, y, WIDTH)] = uploaded[source]
        decoded = struct.pack(f"<{len(indices)}H", *(palette[i] for i in indices))
        raw, rgba = representation(decoded, WIDTH, HEIGHT, point_only=True)
        index_layout = dict(format="pal8-shared-argb8888", logical_width=WIDTH, logical_height=HEIGHT,
                            width=WIDTH, height=HEIGHT, payload_bytes=len(indices),
                            upload_bytes=len(indices), sector_bytes=len(indices),
                            palette_entries=256, decoded_sha256=digest(decoded))
        # Compare actual VRAM bytes before on-disc read sizes. The source
        # supplies a single shared palette for every PAL8 candidate.
        content, layout = min(((raw, rgba), (indices, index_layout)),
                              key=lambda item: (item[1]["upload_bytes"], item[1]["sector_bytes"]))
        content = bytes(content).ljust(layout["upload_bytes"], b"\x00")
        signature = (layout["format"], digest(content))
        same = next((i for i, entry in enumerate(ranges) if entry["signature"] == signature), None)
        if same is None:
            same = len(ranges)
            ranges.append(dict(signature=signature, layout=layout))
            payloads.append(content)
        roles.append(dict(table_index=role, slice=[x0, y0, 120, 180], range=same,
                          decoded_sha256=digest(decoded), exact_rgba_options=rgba["candidates"],
                          pal8=index_layout))

    package = bytearray()
    palette_range = None
    if any(entry["layout"]["format"] == "pal8-shared-argb8888" for entry in ranges):
        data = struct.pack("<256I", *(pal32(word) for word in palette)).ljust(SECTOR, b"\x00")
        palette_range = dict(offset=0, stored_bytes=SECTOR, logical_bytes=1024,
                             sha256=digest(data[:1024]), stored_sha256=digest(data))
        package.extend(data)
    for entry, content in zip(ranges, payloads):
        layout = entry["layout"]
        entry.update(offset=len(package), logical_bytes=len(content),
                     stored_bytes=layout["sector_bytes"], sha256=digest(content))
        del entry["signature"]
        package.extend(content.ljust(layout["sector_bytes"], b"\x00"))

    return package, dict(schema="dotrdc-duel-card-skins-v1", path=PATH, bytes=len(package),
                         sha256=digest(package), source_elf_sha256=ELF, source_archive_sha256=SOURCE,
                         source_record_offset=RECORD, source_record_bytes=len(record),
                         source_record_sha256=digest(record), source_rect_table=TABLE,
                         sampling="point during assembly of the original small card",
                         palette=palette_range, roles=roles, ranges=ranges)


def emit_ranges(manifest):
    """Emit private named-reader descriptors for the exact selected package."""
    palette, members = manifest["palette"], manifest["ranges"]
    if (palette is None or palette["logical_bytes"] != 1024 or
            any(member["layout"]["format"] != "pal8-shared-argb8888" or
                member["logical_bytes"] != WIDTH * HEIGHT for member in members)):
        raise ValueError("the hand reader requires the selected shared PAL8 skin package")

    def initializer(member):
        digest_bytes = ", ".join(f"0x{byte:02x}" for byte in bytes.fromhex(member["sha256"]))
        return (f'{{.offset = {member["offset"]}, .logical_bytes = {member["logical_bytes"]}, '
                f'.stored_bytes = {member["stored_bytes"]}, .sha256 = {{{digest_bytes}}}}}')

    roles = ", ".join(str(role["range"]) for role in manifest["roles"])
    entries = [f'    {initializer(member)},' for member in members]
    return "\n".join([
        f'enum {{ DUEL_CARD_SKIN_FILE_BYTES = {manifest["bytes"]} }};',
        f'static const dotr_model_extent_t duel_card_skin_palette = {initializer(palette)};',
        f'static const uint8_t duel_card_skin_roles[] = {{{roles}}};',
        'static const dotr_model_extent_t duel_card_skin_ranges[] = {',
        *entries, '};', '',
    ])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    package, manifest = cook(args.iso)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "CARDSKIN.PVR").write_bytes(package)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (args.output / "duel_card_skin_ranges.inc").write_text(emit_ranges(manifest))


if __name__ == "__main__":
    main()
