"""Cook the exact two leader-base images from retail TEXSYS category 3, slot 5."""
import argparse
import json
from pathlib import Path
import struct

from cook_card_frame import Iso, SOURCE
from cook_duel_card_skins import encode_palette, pal32
from cook_practice import ELF
from monster_inventory import digest, extent, image_reader
from rh2_surface import representation, twiddled_indices

PATH = "/cd/UI/DUELBASE.PVR"
RECORD_OFFSET = 1004080
RECORD_BYTES = 34096
RECORD_SHA = "a538e73dc07684ca09c1683fabbd7a5c7fe47939fcc20c149626d44519b158d0"
ICON_TABLE = 0x290000
WIDTH, HEIGHT = 256, 128
SECTOR = 2048


def cook(iso_path):
    with iso_path.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
        archive = disc.read(*disc.find("DATA/TEXSYS.MRG"))
    if digest(elf) != ELF or digest(archive) != SOURCE:
        raise ValueError("unexpected NTSC-U leader-base source")

    read = image_reader(elf)
    icons = [struct.unpack("<BB4H", read(ICON_TABLE + 10 * i, 10)) for i in range(2)]
    if icons != [(5, 0, 0, 0, 128, 128), (5, 0, 128, 0, 256, 128)]:
        raise ValueError("unexpected leader-base texture or side ranges")
    record = extent(archive, RECORD_OFFSET, RECORD_BYTES)
    if record[:4] != b"RH2\0" or digest(record) != RECORD_SHA:
        raise ValueError("unexpected retail leader-base record")
    if struct.unpack_from("<4H", record, 80) != (19, 2, WIDTH, HEIGHT):
        raise ValueError("unexpected indexed source geometry")
    tex0, tex1, clamp = struct.unpack_from("<3Q", record, 48)
    if ((tex0 >> 20) & 63, (tex0 >> 51) & 15, (tex0 >> 55) & 63) != (19, 2, 0):
        raise ValueError("expected PSMT8 and CSM1 RGBA5551")

    indices = twiddled_indices(record, WIDTH, HEIGHT)
    palette = encode_palette(record)
    source = struct.pack(f"<{len(indices)}H", *(palette[i] for i in indices))
    _, exact = representation(source, WIDTH, HEIGHT, point_only=True)
    palette_data = struct.pack("<256I", *(pal32(word) for word in palette))
    package = palette_data.ljust(SECTOR, b"\0") + indices
    return package, {
        "path": PATH, "bytes": len(package), "sha256": digest(package),
        "source_elf_sha256": ELF, "source_archive_sha256": SOURCE,
        "source": {"category": 3, "slot": 5, "offset": RECORD_OFFSET, "bytes": RECORD_BYTES,
                   "sha256": RECORD_SHA, "tex0": hex(tex0), "tex1": hex(tex1), "clamp": hex(clamp)},
        "texture": {"width": WIDTH, "height": HEIGHT, "format": "twiddled-pal8-argb8888",
                    "vram_bytes": len(indices), "palette_entries": len(palette),
                    "side_rects": [row[2:] for row in icons], "decoded_rgba1555_sha256": digest(source)},
        "ranges": [
            {"member": "palette", "offset": 0, "logical_bytes": len(palette_data),
             "stored_bytes": SECTOR, "sha256": digest(palette_data)},
            {"member": "surface", "offset": SECTOR, "logical_bytes": len(indices),
             "stored_bytes": len(indices), "sha256": digest(indices)},
        ],
        "exact_alternatives": exact["candidates"],
        "exact_vq_vectors": exact["exact_vectors"],
    }


def emit_ranges(manifest):
    lines = [
        f'enum {{ DUEL_BASE_BYTES = {manifest["bytes"]}, DUEL_BASE_WIDTH = {WIDTH}, DUEL_BASE_HEIGHT = {HEIGHT} }};',
        'enum { DUEL_BASE_PALETTE, DUEL_BASE_SURFACE, DUEL_BASE_RANGE_COUNT };',
        'static const dotr_model_extent_t duel_base_ranges[DUEL_BASE_RANGE_COUNT] = {',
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
    (args.output / "DUELBASE.PVR").write_bytes(package)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (args.output / "duel_base_ranges.inc").write_text(emit_ranges(manifest))


if __name__ == "__main__":
    main()
