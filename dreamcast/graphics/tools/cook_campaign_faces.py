"""Cook the two source face atlases reached in the New Game dialogue."""
import argparse
import json
from pathlib import Path
from struct import unpack_from

from monster_inventory import digest, extent
from rh2_surface import raster

ARCHIVE_SHA256 = "26e9d5d5131620f0ff4dbcb4eb6aed313eac26204cf30b4151daf17b79e938c5"
SOURCE_COUNT = 1484800
FACE_RECORD_BYTES = 67440
READ_BYTES = 32768
FACES = (
    (1, "UI/CAMSELIM.PVR", "9b94953161dc269f0b8a55b7d85a4f2af8cf21250995bc87c67fb787af871a38"),
    (2, "UI/CAMKAIBA.PVR", "0b68f11ca16911717e8995dea5b1b93b157c03ce8cb99e9836268a239d420fe7"),
)


def cook(source, output):
    if len(source) != SOURCE_COUNT or digest(source) != ARCHIVE_SHA256:
        raise ValueError("unexpected retail TEXANM archive")
    rows = []
    for resource, path, member_sha in FACES:
        offset = resource * FACE_RECORD_BYTES
        record = extent(source, offset, FACE_RECORD_BYTES)
        if digest(record) != member_sha:
            raise ValueError(f"unexpected category-7/{resource} RH2 member")
        tex0, tex1 = unpack_from("<Q8xQ", record, 0x30)
        if (tex0, tex1) != (0x2010000621310000, 0x60):
            raise ValueError(f"unexpected category-7/{resource} sampler")
        payload = raster(record, 256, 256)
        if len(payload) != 131072:
            raise ValueError(f"unexpected category-7/{resource} byte count")
        destination = output / path
        destination.parent.mkdir(exist_ok=True, parents=True)
        destination.write_bytes(payload)
        ranges = [
            dict(offset=off, bytes=READ_BYTES, sector_bytes=READ_BYTES,
                 sha256=digest(payload[off:off+READ_BYTES]))
            for off in range(0, len(payload), READ_BYTES)
        ]
        rows.append(dict(resource=resource, path="/cd/" + path, reader_path=path,
                         source_offset=offset, source_bytes=len(record), source_sha256=member_sha,
                         width=256, height=256, format="twiddled-argb1555", filter="bilinear",
                         bytes=len(payload), sha256=digest(payload), ranges=ranges))
    receipt = dict(schema="dotrdc-campaign-faces-v1", source_path="/cd/DATA/TEXANM.MRG",
                   source_bytes=SOURCE_COUNT, source_sha256=ARCHIVE_SHA256, faces=rows)
    (output / "ranges.json").write_text(json.dumps(receipt, indent=2) + "\n")
    return receipt


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("texanm", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    for face in cook(args.texanm.read_bytes(), args.output)["faces"]:
        print(f"{face['sha256']}  {face['path']} ({face['bytes']} bytes)")
