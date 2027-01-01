"""Cook 64-by-128 twiddled field-card bases from the authenticated large-card pack."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from cook_duel_large_card_skins import HEIGHT, WIDTH, SECTOR, twiddled

PATH = "/cd/UI/DUELFLD.PVR"
STEP = 4
OUT_W, ROWS, OUT_H = WIDTH // STEP, HEIGHT // STEP, 128


def digest(data):
    return hashlib.sha256(data).hexdigest()


def base_texture(indices, palette):
    surface = [0] * (OUT_W * OUT_H)
    for y in range(ROWS):
        source_y = STEP * y + STEP // 2
        for x in range(OUT_W):
            source_x = STEP * x + STEP // 2
            surface[twiddled(x, y % 64, 64) + (y // 64) * 4096] = palette[indices[source_y * WIDTH + source_x]]
    from field_edges import extend
    image = bytearray(struct.pack(f"<{len(surface)}H", *surface))
    extend(image)
    return bytes(image)


def cook(pack_dir):
    source = (pack_dir / "DUELLARG.PVR").read_bytes()
    manifest = json.loads((pack_dir / "ranges.json").read_bytes())
    if (manifest["width"], manifest["height"], manifest["sha256"], manifest["bytes"]) != (
        WIDTH, HEIGHT, digest(source), len(source)
    ):
        raise ValueError("unexpected large-card identity")

    def read(index):
        extent = manifest["ranges"][index]
        start = extent["offset"]
        data = source[start:start + extent["logical_bytes"]]
        if digest(data) != extent["sha256"]:
            raise ValueError(f"large-card extent {index} changed")
        return data

    output = bytearray()
    ranges = []
    for image in manifest["images"]:
        palette = struct.unpack("<256H", read(manifest["sources"][image["source"]]["palette"]))
        rows = b"".join(read(chunk["range"]) for chunk in image["chunks"])
        if len(rows) != WIDTH * HEIGHT:
            raise ValueError("large-card base does not cover the full face")
        data = base_texture(rows, palette)
        ranges.append({"offset": len(output), "logical_bytes": len(data), "stored_bytes": len(data),
                       "sha256": digest(data)})
        output.extend(data)
    roles = manifest["roles"]
    if len(roles) != 12 or not all(0 <= i < len(ranges) for i in roles):
        raise ValueError("unexpected large-card roles")
    return output, {
        "path": PATH, "bytes": len(output), "sha256": digest(output),
        "source_sha256": manifest["sha256"], "source_elf": manifest["source_elf"],
        "width": OUT_W, "height": OUT_H, "content_rows": ROWS, "format": "ARGB1555_TWIDDLED",
        "sample_step": STEP, "sample_offset": STEP // 2,
        "roles": roles, "ranges": ranges,
    }


def emit_ranges(manifest):
    lines = [f'enum {{ DUEL_FIELD_FILE_BYTES = {manifest["bytes"]} }};',
             "static const dotr_model_extent_t duel_field_ranges[] = {"]
    for item in manifest["ranges"]:
        if item["stored_bytes"] % SECTOR:
            raise ValueError("field base is not sector aligned")
        sha = ", ".join(f"0x{byte:02x}" for byte in bytes.fromhex(item["sha256"]))
        lines.append(f'    {{{item["offset"]}, {item["logical_bytes"]}, {item["stored_bytes"]}, {{{sha}}}}},')
    lines += ["};", "static const uint8_t duel_field_roles[] = {" +
              ", ".join(map(str, manifest["roles"])) + "};", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("large_pack", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data, manifest = cook(args.large_pack)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "DUELFLD.PVR").write_bytes(data)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (args.output / "duel_field_card_ranges.inc").write_text(emit_ranges(manifest))


if __name__ == "__main__":
    main()
