"""Bind original card IDs to verified, one-sector SECTL.AFS members."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess

NAME = "SOUND/CARD/SECTL.AFS"
SHA256 = "b9eff50c61f75faa6f701c0d5a012fe5801798bb0665d87805ee7af94cc7de60"
FILE_BYTES = 2056192
CARDS = 1000
SECTOR = 2048


def build_reader(root, sdk, cc, dest):
    """Build the SDK add-on privately, never from a host or ambient SDK archive."""
    from .overlay_sdk import addon
    afs = sdk.resolve() / "addons/libkosdec/libAFS"
    flags = ["-ml", "-m4-single", "-Os", "-ffunction-sections", "-fdata-sections"]
    obj = dest / "sectl_archive.o"
    build = dest / "kosdec-afs"
    ar = subprocess.check_output([cc, "-print-prog-name=ar"], text=True).strip()
    subprocess.run(["make", "-C", afs, "sh4", f"BUILD={build}", f"SH_CC={cc}",
                    f"SH_AR={ar}", "SH_CFLAGS=" + " ".join(flags)], check=True)
    for source, target in (("sectl_archive", obj), ("archive_directory", dest / "archive_directory.o")):
        subprocess.run([cc, *flags, "-std=gnu17", "-I" + str(afs / "include"),
                    "-I" + str(addon(sdk.resolve())),
                    "-I" + str(root / "include"), "-I" + str(dest), "-c",
                    root / f"dreamcast/storage/{source}.c", "-o", target], check=True)
    return obj, build / "sh4/libAFS.a"


def emit(archive, output):
    data = archive.read_bytes()
    if len(data) != FILE_BYTES or hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("SECTL.AFS does not match the accepted authored archive")
    if struct.unpack_from("<4sI", data) != (b"AFS\0", CARDS):
        raise ValueError("expected all 1000 original card ordinals")
    rows, occupied, hashes = [], set(), {}
    directory_end = 8 + 8 * CARDS
    for card in range(CARDS):
        offset, size = struct.unpack_from("<II", data, 8 + 8 * card)
        if (size != SECTOR or offset != 8192 + card * SECTOR or offset < directory_end or offset % SECTOR
                or offset > len(data) - size or offset in occupied):
            raise ValueError(f"card {card}: invalid or aliased cue range")
        occupied.add(offset)
        digest = hashlib.sha256(data[offset:offset + size]).digest()
        idx = hashes.setdefault(digest, len(hashes))
        if idx > 255:
            raise ValueError("SECTL digest index exceeds its packed representation")
        rows.append(idx)
    prefix = min(occupied)
    if prefix != 8192:
        raise ValueError("unexpected SECTL directory footprint")
    lines = [
        "/* Generated from the verified SECTL.AFS directory. Do not edit. */",
        f"enum {{ SECTL_FILE_BYTES = {FILE_BYTES}, SECTL_CARDS = {CARDS}, SECTL_RECORD_BYTES = {SECTOR} }};",
        f'const char dotr_sectl_path[] = "{NAME}";',
        f"enum {{ SECTL_DIRECTORY_BYTES = {prefix} }};",
        "static const unsigned char sectl_directory_digest[32] = {"
        + ", ".join(f"0x{b:02x}" for b in hashlib.sha256(data[:prefix]).digest()) + "};",
        "static const unsigned char sectl_digest_id[SECTL_CARDS] = {",
    ]
    lines.extend("    " + ", ".join(str(k) for k in rows[i:i + 24]) + ","
                 for i in range(0, CARDS, 24))
    lines += ["};", "static const unsigned char sectl_digest[][32] = {"]
    lines.extend("    {" + ", ".join(f"0x{b:02x}" for b in digest) + "}," for digest in hashes)
    lines += ["};", ""]
    with output.open("x") as f:
        f.write("\n".join(lines))
    return dict(path=NAME, sha256=SHA256, bytes=FILE_BYTES, members=CARDS, digests=len(hashes))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        print(emit(args.archive, args.output))
    except (OSError, ValueError) as error:
        parser.exit(1, f"SECTL: {error}\n")
