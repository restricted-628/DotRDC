"""Bind original card IDs to verified, one-sector SECTL.AFS members."""
import argparse
import hashlib
from pathlib import Path
import struct

NAME = "SOUND/CARD/SECTL.AFS"
SHA256 = "b9eff50c61f75faa6f701c0d5a012fe5801798bb0665d87805ee7af94cc7de60"
FILE_BYTES = 2056192
CARDS = 1000
SECTOR = 2048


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
        if (size != SECTOR or offset < directory_end or offset % SECTOR
                or offset > len(data) - size or offset in occupied):
            raise ValueError(f"card {card}: invalid or aliased cue range")
        occupied.add(offset)
        digest = hashlib.sha256(data[offset:offset + size]).digest()
        idx = hashes.setdefault(digest, len(hashes))
        if idx > 255:
            raise ValueError("SECTL digest index exceeds its packed representation")
        rows.append((offset // SECTOR, idx))
    lines = [
        "/* Generated from the verified SECTL.AFS directory. Do not edit. */",
        f"enum {{ SECTL_FILE_BYTES = {FILE_BYTES}, SECTL_CARDS = {CARDS}, SECTL_RECORD_BYTES = {SECTOR} }};",
        f'static const char sectl_name[] = "{NAME}";',
        "static const unsigned short sectl_sector[SECTL_CARDS] = {",
    ]
    lines.extend("    " + ", ".join(str(s) for s, _ in rows[i:i + 16]) + ","
                 for i in range(0, CARDS, 16))
    lines += ["};", "static const unsigned char sectl_digest_id[SECTL_CARDS] = {"]
    lines.extend("    " + ", ".join(str(k) for _, k in rows[i:i + 24]) + ","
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
