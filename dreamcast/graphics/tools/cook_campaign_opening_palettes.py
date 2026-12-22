"""Pack the authenticated opening palettes into the available PVR CLUT ranges."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct

STONE = "8ce9ca4c5e6e2b1f468c308c61c17542573cd59b1bdd1703cc5b1394fa09bb0a"
SPARKS = "1f0bbeee02ea47727f88af07f5a35f0d43e367ebabc2dbd8474982156af8fd6b"
RIBBON = "1c9a8c4de6cbc48050dd78d2224617059fc55f21c35b4ea751946615e0a91f05"
NAME_TILES = "a647a8db3b18593403d2e78bbe77748a1df6ca677789a6ca51bb46ccf6fc779c"

def digest(data):
    return sha256(data).hexdigest()

def checked(path, expected):
    data = path.read_bytes()
    if digest(data) != expected:
        raise ValueError(f"unexpected campaign palette input {path.name}")
    return data

def repack(data, texels, first, limit):
    source = struct.unpack_from("<256I", data, texels)
    indices = data[:texels]
    colors = sorted({source[index] for index in indices})
    if first + len(colors) > limit:
        raise ValueError("the effect palette overlaps another opening layer")
    inverse = {rgba: first + i for i, rgba in enumerate(colors)}
    table = bytes(inverse.get(rgba, 0) for rgba in source)
    packed = [0] * 256
    packed[first:first + len(colors)] = colors
    mapped = indices.translate(table)
    if any(source[i] != packed[j] for i, j in zip(indices, mapped, strict=True)):
        raise ValueError("palette relocation changed a sampled texel")
    palette = struct.pack("<256I", *packed)
    return mapped + palette + data[texels + len(palette):], len(colors)

def cook(stone_path, sparks_path, ribbon_path, tiles_path, output):
    stone = checked(stone_path, STONE)
    tiles = checked(tiles_path, NAME_TILES)
    count = struct.unpack_from("<I", stone, 4)[0]
    members = [struct.unpack_from("<II", stone, 8 + i * 8) for i in range(count)]
    if members[0][1] != 1024:
        raise ValueError("opening stone palette is missing")
    stone_used = set()
    for offset, size in members[1:]:
        stone_used.update(stone[offset:offset + size])
    if stone_used != set(range(174)) or max(tiles[2048:]) >= 208:
        raise ValueError("opening stone or name samples the reserved CLUT tail")

    specs = (
        ("CAMSPK0.PVR", sparks_path, SPARKS, 8192, 174, 256),
        ("CAMRIB3.PVR", ribbon_path, RIBBON, 16384, 0, 240),
    )
    output.mkdir(parents=True, exist_ok=True)
    rows = []
    lines = ["/* Exact opening CLUT partitions generated from the cooked and verified assets. */"]
    for name, path, fingerprint, texels, first, limit in specs:
        data, colors = repack(checked(path, fingerprint), texels, first, limit)
        (output / name).write_bytes(data)
        rows.append(dict(path=f"UI/{name}", bytes=len(data), sha256=digest(data),
                         texels=texels, source_sha256=fingerprint,
                         first_palette_entry=first, palette_entries=colors))
        macro = "OPENING_SPARK" if first else "OPENING_RIBBON"
        palette = data[texels:texels + 1024]
        if len(data) != texels + 2048 or any(data[texels + 1024:]):
            raise ValueError("opening effect palette sector has inconsistent padding")
        checksum = ", ".join(f"0x{byte:02x}" for byte in sha256(data).digest())
        texture_sha = ", ".join(f"0x{byte:02x}" for byte in sha256(data[:texels]).digest())
        palette_sha = ", ".join(f"0x{byte:02x}" for byte in sha256(palette).digest())
        lines.extend((f"#define {macro}_FILE \"UI/{name}\"",
                      f"#define {macro}_SHA {{ {checksum} }}",
                      f"#define {macro}_TEX_SHA {{ {texture_sha} }}",
                      f"#define {macro}_PAL_SHA {{ {palette_sha} }}",
                      f"#define {macro}_FIRST {first}u",
                      f"#define {macro}_COUNT {colors}u"))
    (output / "campaign_opening_palettes.inc").write_text("\n".join(lines) + "\n")
    (output / "ranges.json").write_text(json.dumps(rows, indent=2) + "\n")
    return rows

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("stone", "sparks", "ribbon", "name_tiles", "output"):
        parser.add_argument(argument, type=Path)
    args = parser.parse_args()
    print(cook(args.stone, args.sparks, args.ribbon, args.name_tiles, args.output))
