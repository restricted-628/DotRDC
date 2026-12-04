"""Verify the cooked native gallery archive and emit private row CRCs."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zlib

ROWS = 871
ROW_BYTES = 18432


def verify(manifest, package):
    meta = json.loads(manifest.read_text())
    rows = meta["rows"]
    if (type(meta["version"]) is not int or meta["version"] != 1
            or meta["format"] != "ARGB1555_VQ_POINT_256"
            or meta["logical_width"] != 128 or meta["logical_height"] != 128
            or meta["row_bytes"] != ROW_BYTES or not isinstance(rows, list)
            or len(rows) != ROWS or package.stat().st_size != ROWS * ROW_BYTES):
        raise ValueError("unexpected gallery archive layout")
    sha = meta["sha256"]
    if not isinstance(sha, str) or re.fullmatch(r"[0-9a-f]{64}", sha) is None:
        raise ValueError("invalid archive SHA-256")
    crc = []
    complete = hashlib.sha256()
    with package.open("rb") as stream:
        for index, row in enumerate(rows):
            block = stream.read(ROW_BYTES)
            expected = row["crc32"]
            if (type(row["row"]) is not int or row["row"] != index
                    or type(row["offset"]) is not int or row["offset"] != index * ROW_BYTES
                    or len(block) != ROW_BYTES or type(expected) is not int
                    or zlib.crc32(block) != expected
                    or hashlib.sha256(block).hexdigest() != row["sha256"]):
                raise ValueError(f"unexpected row identity at row {index}")
            complete.update(block)
            crc.append(expected)
        if stream.read(1) or complete.hexdigest() != sha:
            raise ValueError("incorrect gallery archive SHA-256")
    return sha, crc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("package", type=Path)
    parser.add_argument("header", type=Path)
    args = parser.parse_args()
    try:
        sha, crc = verify(args.manifest, args.package)
        lines = [
            "/* Private generated descriptor for DATA/PICTURE.VQ. */",
            f"/* Archive SHA-256 {sha}. */",
            "static const uint32_t gallery_native_crc32[DOTR_GALLERY_ROWS] = {",
        ]
        for offset in range(0, ROWS, 8):
            lines.append("    " + "".join(f"0x{value:08x}u, " for value in crc[offset:offset + 8]).rstrip())
        args.header.write_text("\n".join([*lines, "};", ""]))
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"gallery archive rejected: {error}\n")
    print(f"PASS native gallery SHA-256 {sha}, {len(crc)} ranges")


if __name__ == "__main__":
    main()
