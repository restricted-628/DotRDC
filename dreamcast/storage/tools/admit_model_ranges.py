"""Verify a cooked model package and emit a private typed range table."""
import argparse
import hashlib
import json
from pathlib import Path
import re

SECTOR = 2048
MAX_PACKAGE = 0x3FFFFFF0


def unsigned(value, what, limit=MAX_PACKAGE):
    if type(value) is not int or not 0 <= value <= limit:
        raise ValueError(f"invalid {what}")
    return value


def digest(value, what):
    if not isinstance(value, str) or re.fullmatch("[0-9a-f]{64}", value) is None:
        raise ValueError(f"invalid {what}")
    return value


def load_manifest(manifest, package):
    meta = json.loads(manifest.read_text())
    if type(meta.get("version")) is not int or meta["version"] != 1:
        raise ValueError("unsupported range manifest version")
    count = unsigned(meta["package_bytes"], "package length")
    package_sha = digest(meta["package_sha256"], "package SHA-256")
    if not count or count % SECTOR or package.stat().st_size != count:
        raise ValueError("mismatched or unaligned package length")
    members = meta["members"]
    if not isinstance(members, list) or not members or len(members) > count // SECTOR:
        raise ValueError("invalid member count")

    seen = set()
    cursor = 0
    package_hash = hashlib.sha256()
    with package.open("rb") as stream:
        for row in members:
            name = row["member"]
            if not isinstance(name, str) or re.fullmatch(r"[a-z][a-z0-9-]{0,31}", name) is None:
                raise ValueError("invalid member ID")
            if name in seen:
                raise ValueError(f"duplicate member {name}")
            seen.add(name)
            offset = unsigned(row["offset"], f"{name} offset")
            stored = unsigned(row["stored_bytes"], f"{name} stored length")
            logical = unsigned(row["logical_bytes"], f"{name} logical length")
            member_sha = digest(row["sha256"], f"{name} SHA-256")
            rounded = (logical + SECTOR - 1) // SECTOR * SECTOR
            if offset != cursor or not logical or stored != rounded or stored > count - offset:
                raise ValueError(f"invalid or non-contiguous extent for {name}")
            part = hashlib.sha256()
            remaining = logical
            while remaining:
                width = min(remaining, 16 * SECTOR)
                chunk = stream.read(width)
                if len(chunk) != width:
                    raise ValueError(f"short data for {name}")
                part.update(chunk)
                package_hash.update(chunk)
                remaining -= width
            padding = stream.read(stored - logical)
            if padding != bytes(stored - logical):
                raise ValueError(f"short or nonzero sector tail for {name}")
            package_hash.update(padding)
            if part.hexdigest() != member_sha:
                raise ValueError(f"mismatched bytes for {name}")
            cursor += stored
        if cursor != count or stream.read(1) or package_hash.hexdigest() != package_sha:
            raise ValueError("mismatched package coverage or SHA-256")
    return count, package_sha, members


def header(count, package_sha, members):
    lines = [
        "/* Private generated descriptor from a verified cooked model. */",
        f"/* Package SHA-256 {package_sha}. */",
        f"enum {{ model_package_bytes = {count} }};",
        "static const struct model_test_member {",
        "    const char *name;",
        "    dotr_model_extent_t extent;",
        "} model_members[] = {",
    ]
    for row in members:
        sha = bytes.fromhex(row["sha256"])
        values = ", ".join(f"0x{value:02x}" for value in sha)
        lines.extend([
            f'    {{ "{row["member"]}", {{ {row["offset"]}, {row["logical_bytes"]}, {row["stored_bytes"]},',
            f"        {{ {values} }} }} }},",
        ])
    return "\n".join([*lines, "};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("package", type=Path)
    parser.add_argument("descriptor", type=Path)
    args = parser.parse_args()
    try:
        count, package_sha, members = load_manifest(args.manifest, args.package)
        args.descriptor.write_text(header(count, package_sha, members))
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        parser.exit(1, f"model package rejected: {error}\n")
    print(f"PASS model package {count} bytes, {len(members)} verified ranges, SHA-256 {package_sha}")


if __name__ == "__main__":
    main()
