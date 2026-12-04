#!/usr/bin/env python3
"""Measure private SFB bank sizes without importing audio assets."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def measure(path, expected):
    with path.open("rb") as stream:
        magic, total, cues, samples = struct.unpack("<4sIII", stream.read(16))
        stream.seek(0)
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if (expected["bytes"], expected["sha256"]) != (total, digest):
        raise ValueError(f"SFB does not match the authoring manifest: {path.name}")
    start = (32 + 8 * cues + 16 * samples + 31) & ~31
    if magic != b"SFB1" or total != path.stat().st_size or total % 32 or start >= total:
        raise ValueError(f"invalid SFB size or header: {path.name}")
    return {
        "file": path.name,
        "staging": total,
        "aram": total - start,
        # 3 uint32_t values, uint8_t[6], and two trailing pad bytes on SH-4.
        "main_metadata": 20 * cues,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="existing private full SFB output")
    args = parser.parse_args()
    manifest_path = args.directory / "manifest.json"
    manifest = {entry["bank"]: entry for entry in json.loads(manifest_path.read_bytes())}
    names = ["SYSTEM0", "CARD00"] + [f"M{i:03}" for i in range(683)]
    stems = {path.stem for path in args.directory.glob("*.SFB")}
    if stems != set(names) or set(manifest) != stems:
        parser.error("expected SYSTEM0, CARD00 and M000 through M682")
    banks = [measure(args.directory / f"{name}.SFB", manifest[name]) for name in names]
    fixed, monster = banks[:2], banks[2:]
    largest = {key: max(monster, key=lambda bank: bank[key])
               for key in ("staging", "aram", "main_metadata")}
    print(json.dumps({
        "images": len(banks),
        "manifest_sha256": hashlib.sha256(manifest_path.read_bytes()).hexdigest(),
        "resident_fixed_banks": fixed,
        "monster_maxima": largest,
        "aram_four_bank_upper_bound": sum(bank["aram"] for bank in fixed) + 2 * largest["aram"]["aram"],
        "aram_monster_replacement_upper_bound": sum(bank["aram"] for bank in fixed) + 3 * largest["aram"]["aram"],
        "main_metadata_monster_replacement_upper_bound": sum(bank["main_metadata"] for bank in fixed)
        + 3 * largest["main_metadata"]["main_metadata"],
        "largest_incoming_staging": max(bank["staging"] for bank in fixed + monster),
        "aram_fixed_replacement_upper_bounds": [
            sum(bank["aram"] for bank in fixed) + bank["aram"] + 2 * largest["aram"]["aram"]
            for bank in fixed
        ],
        "main_metadata_fixed_replacement_upper_bounds": [
            sum(bank["main_metadata"] for bank in fixed) + bank["main_metadata"]
            + 2 * largest["main_metadata"]["main_metadata"] for bank in fixed
        ],
    }, indent=2))


if __name__ == "__main__":
    main()
