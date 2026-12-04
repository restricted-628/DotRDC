"""Run the gallery proof against the owner's original cooked NTSC-U image."""
import argparse
import hashlib
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys
import tempfile

DREAMCAST = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(DREAMCAST))
from disc_map import Iso


def checked_extent(extent, media_bytes):
    if not extent:
        raise ValueError("original PICTURE.MRG extent is missing")
    lba, size = extent
    if lba <= 0 or size != 16_054_272 or size % 2048:
        raise ValueError("unexpected PICTURE.MRG extent")
    offset = lba * 2048
    if offset > media_bytes or size > media_bytes - offset:
        raise ValueError("PICTURE.MRG extends past the source image")
    return lba, size


def check_iso_boundaries():
    # Exercise the same extent parser used for the original ISO. The VFS
    # adapter will own any target-specific file and sector-type validation.
    record = bytearray(34)
    struct.pack_into("<I", record, 2, 9377)
    struct.pack_into("<I", record, 10, 16_054_272)
    image_end = 9377 * 2048 + 16_054_272
    assert checked_extent(Iso.extent(record), image_end) == (9377, 16_054_272)
    for byte, value in ((1, 1), (25, 0x80), (26, 1), (27, 1)):
        malformed = bytearray(record)
        malformed[byte] = value
        try:
            Iso.extent(malformed)
        except ValueError:
            pass
        else:
            raise AssertionError(f"unsupported ISO extent field accepted at byte {byte}")
    for extent, limit in (
        ((9377, 16_054_272), image_end - 1),
        ((9377, 16_054_272 + 2048), image_end + 2048),
    ):
        try:
            checked_extent(extent, limit)
        except ValueError:
            pass
        else:
            raise AssertionError("unexpected ISO extent accepted")
    print("PASS ISO extent flags, exact media end, and extent bounds", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--cflags", default="-std=c11 -O2 -Wall -Wextra -Werror")
    args = parser.parse_args()
    check_iso_boundaries()
    with args.iso.open("rb") as file:
        iso = Iso(file)
        elf_extent = iso.find("SLUS_205.15")
        if not elf_extent or hashlib.sha1(iso.read(*elf_extent)).hexdigest() != "bee9fc13d12ab2818822d905d820320fc6427f23":
            raise SystemExit("expected the identified NTSC-U original")
        lba, size = checked_extent(iso.find("DATA/PICTURE.MRG"), os.fstat(file.fileno()).st_size)
        digest = hashlib.sha256(iso.read(lba, size)).hexdigest()
        print(f"PICTURE.MRG LBA={lba} bytes={size} sha256={digest}", flush=True)
    with tempfile.TemporaryDirectory(prefix="dotr-gallery-test-") as tmp:
        exe = Path(tmp) / "gallery-test"
        subprocess.run(shlex.split(args.cc) + shlex.split(args.cflags) + [
            DREAMCAST / "storage/gallery_window.c",
            DREAMCAST / "storage/tests/gallery_window_test.c",
            "-o", exe,
        ], check=True)
        subprocess.run([exe, args.iso, str(lba)], check=True)


if __name__ == "__main__":
    main()
