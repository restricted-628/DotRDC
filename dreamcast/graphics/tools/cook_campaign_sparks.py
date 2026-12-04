"""Cook the exact sampled C400 RH2 image as a bilinear PAL8 atlas."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from rh2_surface import cook_surface

SOURCE_ARCHIVE = "dff07c9e66f0665e2b451c816a43bfab74d77f5427ce76af947e26c14825b20e"
SOURCE_RH2 = "9d13973c7259f4044702f4eb64c25d0f5820bdea75d9f531589ed7758d1e4ba2"
OFFSET, LENGTH = 4687472, 9600


def digest(data):
    return sha256(data).hexdigest()


def cook(source):
    if len(source) != 4714496 or digest(source) != SOURCE_ARCHIVE:
        raise ValueError("unexpected TEXEVE archive")
    rh2 = source[OFFSET:OFFSET+LENGTH]
    if digest(rh2) != SOURCE_RH2:
        raise ValueError("unexpected category-8/25 source member")
    tex0 = struct.unpack_from("<Q", rh2, 0x30)[0]
    tex1 = struct.unpack_from("<Q", rh2, 0x40)[0]
    if (tex0,tex1) != (0x200000059d308000,0x60):
        raise ValueError("unexpected C400 texture registers")
    cooked, layout, _ = cook_surface(rh2, 128, 64, False)
    texture_bytes = layout["upload_bytes"]
    if texture_bytes != 8192 or layout["palette_bytes"] != 1024:
        raise ValueError("unexpected native atlas extent")
    indices, raw_palette = cooked[:texture_bytes], cooked[texture_bytes:]
    # GS RGB modulation is texel * vertex / 128. Each sampled source
    # texel is neutral 128 so PVR's normalized vertex color can modulate white.
    for index in set(indices):
        if raw_palette[4*index:4*index+3] != bytes((128,128,128)):
            raise ValueError("C400 no longer uses a neutral texture")
    palette = bytes(x if i % 4 == 3 else 255 for i,x in enumerate(raw_palette))
    payload = (indices + palette).ljust(10240, b"\0")
    receipt = {
        "path": "/cd/UI/CAMSPRK.PVR", "reader_path": "UI/CAMSPRK.PVR",
        "file_bytes": len(payload), "texture_bytes": texture_bytes, "palette_offset": texture_bytes,
        "palette_bytes": len(palette), "format": "pal8-argb8888", "filter": "bilinear", "clamp": "repeat",
        "sha256": digest(payload), "source_archive_sha256": SOURCE_ARCHIVE,
        "source_rh2_sha256": SOURCE_RH2, "used_indices": len(set(indices)),
        "index_sha256": digest(indices), "palette_sha256": digest(palette),
        "source_offset": OFFSET, "source_bytes": LENGTH, "source_category": 8, "source_id": 25,
    }
    return payload, receipt


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("texeve", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    payload, receipt = cook(args.texeve.read_bytes())
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "CAMSPRK.PVR").write_bytes(payload)
    (args.output / "ranges.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(f"{receipt['sha256']}  CAMSPRK.PVR ({len(payload)} bytes, {receipt['used_indices']} used palette indices)")


if __name__ == "__main__":
    main()
