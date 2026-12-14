"""Build the private campaign portrait sheet set and its direct-read ranges."""
import argparse
from pathlib import Path
from struct import unpack_from

from cook_campaign_faces import ARCHIVE_SHA256, FACE_RECORD_BYTES, READ_BYTES, SOURCE_COUNT, raster
from cook_duel_panels import Iso, digest


def cook(path, dest):
    with path.open("rb") as stream:
        disc = Iso(stream)
        data = disc.read(*disc.find("DATA/TEXANM.MRG"))
    if len(data) != SOURCE_COUNT or digest(data) != ARCHIVE_SHA256:
        raise ValueError("unexpected campaign portrait archive")
    output = bytearray()
    lines = ["static const dotr_model_extent_t map_faces[] = {"]
    for index in range(22):
        offset = index * FACE_RECORD_BYTES
        row = data[offset:offset+FACE_RECORD_BYTES]
        if unpack_from("<4H", row, 80) != (19, 2, 256, 256):
            raise ValueError(f"unexpected face layout {index}")
        surface = raster(row, 256, 256)
        if len(surface) != READ_BYTES * 4:
            raise ValueError(f"unexpected face size {index}")
        for at in range(0, len(surface), READ_BYTES):
            band = surface[at:at+READ_BYTES]
            sha = ",".join(map(str, bytes.fromhex(digest(band))))
            lines.append(f"    {{.offset={len(output)},.logical_bytes={READ_BYTES},"
                         f".stored_bytes={READ_BYTES},.sha256={{{sha}}}}},")
            output.extend(band)
    (dest / "UI").mkdir(exist_ok=True, parents=True)
    (dest / "UI/MAPFACE.PVR").write_bytes(output)
    (dest / "campaign_map_faces.inc").write_text("\n".join(lines) + "\n};\n")
    return digest(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    print(cook(args.iso, args.out))
