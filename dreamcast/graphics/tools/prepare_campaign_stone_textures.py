"""Emit the verified opening texture ranges and shared PAL8 bindings."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

RANGES_SHA = "26ada5ae3b1f30b8ea683985b820edc5cf05cd3140e1dac5745c3fb2dd6faf5c"


def emit(source, output):
    raw = source.read_bytes()
    if sha256(raw).hexdigest() != RANGES_SHA:
        raise ValueError("unexpected opening-stone texture manifest")
    desc = json.loads(raw)
    assert desc["reader_path"] == "DATA/CAMSTONE.AFS"
    lines = [
        f"static const uint32_t package_bytes = {desc['bytes']}u;",
        f"enum {{ SURFACE_COUNT = {len(desc['members']) - 1} }};",
        "static const stone_surface_plan_t surfaces[] = {",
    ]
    for row in desc["members"][1:]:
        lines.append(f"    {{ {row['width']}, {row['height']} }},")
    lines += ["};", "static const stone_read_plan_t reads[] = {"]
    for row in desc["members"]:
        surface = row["ordinal"] - 1 if row["ordinal"] else "UINT8_MAX"
        for chunk in row["reads"]:
            digest = ", ".join(f"0x{value:02x}" for value in bytes.fromhex(chunk["sha256"]))
            lines.append(f"    {{ {{ {chunk['offset']}, {chunk['logical_bytes']}, "
                         f"{chunk['stored_bytes']}, {{ {digest} }} }}, "
                         f"{chunk['destination_offset']}, {surface} }},")
    lines += ["};", "static const stone_binding_plan_t bindings[] = {"]
    for row in desc["members"][1:]:
        for use in row["uses"]:
            lines.append(f"    {{ {use['slot']}, {use['texture']}, {row['ordinal'] - 1} }},")
    lines += ["};", ""]
    output.write_text("\n".join(lines))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("manifest", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    emit(args.manifest, args.output)
