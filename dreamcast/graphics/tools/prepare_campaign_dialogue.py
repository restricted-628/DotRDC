"""Emit the authenticated opening dialogue page and palette extents."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

RANGES = "781dfbe5772d91d48fe80e79fa72a7b5de639768a67d2637fc637fd8ae028966"


def extent(row):
    digest = ", ".join(f"0x{x:02x}" for x in bytes.fromhex(row["sha256"]))
    return f"{{ {row['offset']}, {row['bytes']}, {row['sector_bytes']}, {{ {digest} }} }}"


def emit(manifest, output):
    raw = manifest.read_bytes()
    if sha256(raw).hexdigest() != RANGES:
        raise ValueError("unexpected opening dialogue manifest")
    data = json.loads(raw)
    palette, *pages = data["members"]
    lines = [f"static const uint32_t package_bytes = {data['bytes']}u;",
             f"static const dotr_model_extent_t palette_range = {extent(palette)};",
             f"enum {{ FIRST_PAGE = {pages[0]['message']} }};",
             "static const dialogue_plan_t dialogue_plan[] = {"]
    for index, row in enumerate(pages):
        if row["message"] != pages[0]["message"] + index:
            raise ValueError("opening dialogue page identifiers are not contiguous")
        lines.append(f"    {{ {extent(row)}, {row['width']}, {row['height']}, "
                     f"{row['text_width']}, {row['text_height']} }},")
    output.write_text("\n".join(lines + ["};", ""]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    emit(args.manifest, args.output)
