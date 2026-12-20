#!/usr/bin/env python3
"""Inspect Duelists of the Roses PS2 resource archives without modifying them."""

from __future__ import annotations

import argparse
import json
import mmap
import struct
from pathlib import Path
from typing import Iterator


MODULE_MAGIC = b"MWo3"
RESOURCE_MAGICS = (b"RH0\0", b"RH2\0")
CAMERA_MAGIC = b"CMOT"


def u32(data: mmap.mmap, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def align_up(value: int, alignment: int) -> int:
    return (value + alignment - 1) & ~(alignment - 1)


def find_all(data: mmap.mmap, signature: bytes) -> Iterator[int]:
    offset = 0
    while True:
        offset = data.find(signature, offset)
        if offset < 0:
            return
        yield offset
        offset += 1


def c_string(data: mmap.mmap, offset: int, maximum: int) -> str:
    raw = data[offset : offset + maximum].split(b"\0", 1)[0]
    return raw.decode("ascii", errors="replace")


def inspect_modules(data: mmap.mmap) -> dict:
    modules = []
    for offset in find_all(data, MODULE_MAGIC):
        if offset + 0x40 > len(data):
            continue
        section_index = u32(data, offset + 0x04)
        load_address = u32(data, offset + 0x08)
        payload_size = u32(data, offset + 0x0C)
        relocation_a = u32(data, offset + 0x10)
        relocation_b = u32(data, offset + 0x14)
        bss_start = u32(data, offset + 0x18)
        bss_end = u32(data, offset + 0x1C)
        modules.append(
            {
                "offset": offset,
                "slot_32k": offset // 0x8000,
                "name": c_string(data, offset + 0x20, 0x20),
                "section_index": section_index,
                "load_address": load_address,
                "payload_size": payload_size,
                "logical_file_size": align_up(0x80 + payload_size, 0x80),
                "relocation_a": relocation_a,
                "relocation_b": relocation_b,
                "bss_start": bss_start,
                "bss_end": bss_end,
            }
        )
    return {"kind": "MWo3 modules", "count": len(modules), "records": modules}


def inspect_resources(data: mmap.mmap) -> dict:
    headers = []
    for magic in RESOURCE_MAGICS:
        for offset in find_all(data, magic):
            if offset + 0x0C <= len(data):
                headers.append((offset, magic[:3].decode("ascii"), u32(data, offset + 8)))
    headers.sort()

    records = []
    for index, (offset, kind, declared_size) in enumerate(headers):
        next_offset = headers[index + 1][0] if index + 1 < len(headers) else len(data)
        records.append(
            {
                "offset": offset,
                "type": kind,
                "declared_size": declared_size,
                "next_header": next_offset,
                "span_to_next_header": next_offset - offset,
            }
        )

    rh0_offsets = [offset for offset, kind, _ in headers if kind == "RH0"]
    groups = []
    for index, start in enumerate(rh0_offsets):
        end = rh0_offsets[index + 1] if index + 1 < len(rh0_offsets) else len(data)
        texture_count = sum(1 for offset, kind, _ in headers if start < offset < end and kind == "RH2")
        groups.append(
            {
                "index": index,
                "offset": start,
                "span_to_next_rh0": end - start,
                "embedded_rh2_count": texture_count,
            }
        )

    return {
        "kind": "RH resources",
        "count": len(records),
        "rh0_groups": groups,
        "records": records,
    }


def inspect_camera(data: mmap.mmap) -> dict:
    offsets = list(find_all(data, CAMERA_MAGIC))
    records = []
    for index, offset in enumerate(offsets):
        next_offset = offsets[index + 1] if index + 1 < len(offsets) else len(data)
        records.append(
            {
                "offset": offset,
                "span_to_next_header": next_offset - offset,
            }
        )
    return {"kind": "CMOT camera data", "count": len(records), "records": records}


def inspect(path: Path) -> dict:
    with path.open("rb") as stream:
        with mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
            if data[:4] == MODULE_MAGIC:
                result = inspect_modules(data)
            elif data[:4] in RESOURCE_MAGICS:
                result = inspect_resources(data)
            elif data[:4] == CAMERA_MAGIC:
                result = inspect_camera(data)
            else:
                result = {"kind": "unknown", "count": 0, "records": []}
            result["path"] = str(path)
            result["size"] = len(data)
            return result


def print_text(result: dict, limit: int) -> None:
    print(f"{result['path']}")
    print(f"kind: {result['kind']}")
    print(f"size: {result['size']:,} bytes")
    print(f"records: {result['count']}")

    groups = result.get("rh0_groups", [])
    if groups:
        print(f"RH0 groups: {len(groups)}")
        for group in groups[:limit]:
            print(
                f"  group {group['index']:03}: offset=0x{group['offset']:X} "
                f"span=0x{group['span_to_next_rh0']:X} "
                f"textures={group['embedded_rh2_count']}"
            )

    for index, record in enumerate(result["records"][:limit]):
        fields = []
        for key in ("name", "type", "slot_32k", "section_index", "payload_size", "declared_size", "span_to_next_header"):
            if key in record:
                value = record[key]
                if key in ("payload_size", "declared_size", "span_to_next_header"):
                    value = f"0x{value:X}"
                fields.append(f"{key}={value}")
        print(f"  {index:03}: offset=0x{record['offset']:X} " + " ".join(fields))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archives", nargs="+", type=Path)
    parser.add_argument("--json", action="store_true", help="emit complete JSON")
    parser.add_argument("--limit", type=int, default=12, help="records shown in text mode")
    args = parser.parse_args()

    results = [inspect(path) for path in args.archives]
    if args.json:
        print(json.dumps(results, indent=2))
    else:
        for index, result in enumerate(results):
            if index:
                print()
            print_text(result, args.limit)


if __name__ == "__main__":
    main()
