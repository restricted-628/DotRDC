"""Emit private native metadata for the Dreamcast card dialog surfaces."""
import argparse
import hashlib
import json
from pathlib import Path


def checked(path, digest):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"unexpected card-text input {path.name}")
    return data


def header(directory, frame_atlas=None, *, vmu_text=False):
    ranges_sha, package_sha = (
        ("1a6bf141cf60a25fa178aec1f157de09979f4127221294064a1bdb570b79f016",
         "b5731314a051806931a4a155c5476aaf9029786bc4b9ff525d549d64b22ab4d8")
        if vmu_text else
        ("f4b86806e9128332a762ac1d1b775eb44284914390cf1f123a20ae44af608917",
         "9511c06a8ef6ad99bc21fc9e06520f123dec975624c412e95de20463f338d611"))
    rows = json.loads(checked(directory / "ranges.json", ranges_sha))
    package = checked(directory / "CARDTEXT.PVR", package_sha)
    palettes = checked(directory / "palettes.bin",
        "83a63edd370580327412234ebf17e9772b5601257431bb0e2978e3929d8cdfcf")
    words = []
    for index in range(16):
        # SzMsg_DrawRect_Pipe uses RGBA (255,255,255,128). Bake its
        # fixed-point modulation into palette 0. Alpha 128 is full coverage.
        channel = min(255, (palettes[48 + index] * 255) >> 7)
        alpha = (palettes[index] * 255 + 64) // 128
        words.append(f"0x{alpha << 24 | channel * 0x010101:08x}u")
    lines = ['#include "card_text.h"', "",
             "static const uint32_t card_text_palette[16] = {",
             "    " + ", ".join(words[:8]) + ",",
             "    " + ", ".join(words[8:]) + ",", "};",
             f"enum {{ card_text_package_bytes = {len(package)} }};",
             "static const dotr_card_text_asset_t card_text_assets[] = {"]
    for row in rows:
        offset, size = row["offset"], row["bytes"]
        digest = hashlib.sha256(package[offset:offset + size]).digest()
        if digest.hex() != row["sha256"]:
            raise ValueError(f"surface mismatch for message {row['id']}")
        digest_words = ", ".join(f"0x{x:02x}" for x in digest)
        lines.append("    { %d, %d, %d, %d, %d, 0x1p-%df, 0x1p-%df, { %d, %d, %d, { %s } } }," %
            (row["id"], row["w"], row["h"], row["texture_width"], row["texture_height"],
             row["texture_width"].bit_length()-1, row["texture_height"].bit_length()-1,
             offset, size, size, digest_words))
    lines.append("};")
    if frame_atlas:
        digest = "c427bf8bfc068385d5a402f16559165a4eb7f6ea27ff035879a48eb09444993f"
        checked(frame_atlas, digest)
    return "\n".join(lines + [""])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--frame-atlas", type=Path)
    parser.add_argument("--vmu-text", action="store_true",
                        help="require the verified ordinary Save/Load text pack")
    args = parser.parse_args()
    args.output.write_text(header(args.directory, args.frame_atlas, vmu_text=args.vmu_text))
