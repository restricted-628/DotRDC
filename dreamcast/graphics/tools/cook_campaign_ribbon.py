"""Cook the sampled C401 RH2 ribbon as a bilinear PAL8 surface."""
import argparse
import json
from pathlib import Path
import struct

from monster_inventory import digest, extent, words
from rh2_surface import twiddled_indices

SOURCE_ARCHIVE = "dff07c9e66f0665e2b451c816a43bfab74d77f5427ce76af947e26c14825b20e"
SOURCE_RH2 = "dd50decea38a6ef53cc244166b38224dc66180cb8550b76c1d50d35ff416d49f"
OFFSET, LENGTH = 4697072, 17424
WIDTH = HEIGHT = 128
DISC_NAME = "UI/CAMRIBN.PVR"


def cook(source):
    if len(source) != 4714496 or digest(source) != SOURCE_ARCHIVE:
        raise ValueError("unexpected TEXEVE archive")
    record = extent(source, OFFSET, LENGTH)
    if digest(record) != SOURCE_RH2:
        raise ValueError("unexpected category-8/26 member")
    tex0, _, tex1 = struct.unpack_from("<3Q", record, 0x30)
    if (tex0, tex1) != (0x20100005dd308000, 0x60):
        raise ValueError("unexpected ribbon sampler")
    palette_at, packet_bytes = words(record, 0x18, 2)
    if packet_bytes != 608:
        raise ValueError("unexpected PSMCT16 palette packet")
    csm1 = struct.unpack("<256H", extent(record, palette_at + 96, 512))

    palette = bytearray()
    for index in range(256):
        slot = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
        source = csm1[slot]
        # GS PSMCT16 supplies the high five RGB bits. The startup TEXA
        # selects alpha 0/128 according to bit 15, with AEM clear.
        palette.extend(((source >> 7) & 248, (source >> 2) & 248,
                        (source << 3) & 248, 255 if source & 0x8000 else 0))
    indices = twiddled_indices(record, WIDTH, HEIGHT)
    payload = indices + palette
    payload += bytes(-len(payload) % 2048)
    return payload, {
        "path": "/cd/" + DISC_NAME, "reader_path": DISC_NAME,
        "file_bytes": len(payload), "texture_bytes": len(indices),
        "palette_offset": len(indices), "palette_bytes": len(palette),
        "width": WIDTH, "height": HEIGHT, "format": "pal8-argb8888",
        "filter": "bilinear", "clamp": "uv", "sha256": digest(payload),
        "index_sha256": digest(indices), "palette_sha256": digest(palette),
        "source_archive_sha256": SOURCE_ARCHIVE, "source_rh2_sha256": SOURCE_RH2,
        "source_offset": OFFSET, "source_bytes": LENGTH,
        "source_category": 8, "source_id": 26,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("texeve", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    payload, receipt = cook(args.texeve.read_bytes())
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / Path(DISC_NAME).name).write_bytes(payload)
    (args.output / "ranges.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(f"{receipt['sha256']}  {DISC_NAME} ({len(payload)} bytes)")


if __name__ == "__main__":
    main()
