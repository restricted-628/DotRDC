#!/usr/bin/env python3
"""Check a linked DotRDC resident ELF against the stock Dreamcast RAM budget."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

RAM_BASE = 0x8C000000
LOAD_BASE = 0x8C010000
RAM_END = 0x8D000000
KOS_STACK_BYTES = 64 * 1024
ADDRESS_LIMIT = 1 << 32


def integer(value):
    return int(value, 0)


def load_extents(image, sdk):
    """Measure the nonempty PT_LOAD ranges using runtime virtual addresses."""
    header, phdr = sdk.ELF_HEADER, sdk.PROGRAM_HEADER
    sdk.require(len(image) >= header.size, "truncated ELF header")
    h = header.unpack_from(image)
    sdk.require(h[0][:7] == b"\x7fELF\x01\x01\x01" and h[1:4] == (2, 42, 1),
                "expected linked ELF32 little-endian SH")
    offset, count = h[5], h[10]
    sdk.require(h[8:10] == (header.size, phdr.size) and 0 < count < 0xFFFF
                and header.size <= offset <= len(image) - count * phdr.size,
                "invalid program-header table")

    loads = []
    for index in range(count):
        kind, file_offset, start, _, file_bytes, mem_bytes, flags, align = (
            phdr.unpack_from(image, offset + index * phdr.size)
        )
        if kind in (0, 4, 6, 7, 0x6474E551, 0x6474E552):  # TLS metadata included
            continue
        sdk.require(kind == 1, f"unsupported program header {kind}")
        sdk.require(file_bytes <= mem_bytes and file_offset <= len(image) - file_bytes
                    and start + mem_bytes <= ADDRESS_LIMIT,
                    f"invalid PT_LOAD extent at header {index}")
        sdk.require(align in (0, 1) or (
                    (align & (align - 1)) == 0 and start % align == file_offset % align),
                    f"invalid PT_LOAD alignment at header {index}")
        if mem_bytes:
            loads.append(dict(start=start, end=start + mem_bytes,
                              file_offset=file_offset, file_bytes=file_bytes,
                              executable=bool(flags & 1)))

    sdk.require(loads, "no nonempty PT_LOAD ranges")
    loads.sort(key=lambda item: item["start"])
    sdk.require(all(a["end"] <= b["start"] for a, b in zip(loads, loads[1:])),
                "overlapping PT_LOAD ranges")
    entry = h[4]
    sdk.require(entry % 2 == 0 and any(
        row["executable"] and row["start"] <= entry <= row["start"] + row["file_bytes"] - 2
        for row in loads), "entry must be a file-backed SH instruction")
    return loads


def allocated_sections(image, project):
    """Called after the SDK has verified the resident section table."""
    h = project.ELF_HEADER.unpack_from(image)
    sections = list(project.SECTION.iter_unpack(
        image[h[6]:h[6] + h[12] * project.SECTION.size]))
    names_header = sections[h[13]]
    names = image[names_header[4]:names_header[4] + names_header[5]]
    return [
        (names[section[0]:names.index(0, section[0])].decode("ascii"), section[3])
        for section in sections
        if section[2] & 2 and section[5]
    ]


def budget(image, config, stack_bytes, heap_bytes, reserve_bytes, project, sdk):
    project.require(KOS_STACK_BYTES <= stack_bytes < RAM_END - LOAD_BASE,
                    "stack budget is smaller than KOS's 64 KiB or outside stock RAM")
    project.require(heap_bytes >= 0 and reserve_bytes >= 0,
                    "heap and operating reserve must be nonnegative")
    project.require(all(row["profile"] == "p1" for row in config["slots"]),
                    "stock resident admission requires fixed P1 slots")
    loads = load_extents(image, sdk)
    start, end = loads[0]["start"], loads[-1]["end"]
    loaded = sum(row["end"] - row["start"] for row in loads)
    initialized = sum(row["file_bytes"] for row in loads)
    report = dict(
        schema="dotrdc-stock-budget-v1", accepted=False, errors=[],
        elf_sha256=hashlib.sha256(image).hexdigest(),
        stock_ram_bytes=RAM_END - RAM_BASE, stock_load_capacity_bytes=RAM_END - LOAD_BASE,
        load_start=start, load_end_exclusive=end, load_span_bytes=end - start,
        loaded_bytes=loaded, initialized_bytes=initialized,
        zero_fill_bytes=loaded - initialized, load_gap_bytes=end - start - loaded,
        stock_overage_bytes=max(0, end - RAM_END),
        stack_start=RAM_END - stack_bytes, stack_bytes=stack_bytes,
        requested_heap_bytes=heap_bytes, operating_reserve_bytes=reserve_bytes,
        slots=config["slots"], loads=loads,
    )
    if start != LOAD_BASE:
        report["errors"].append("resident PT_LOAD must start at 0x8c010000")
    if end > RAM_END:
        report["errors"].append(f"resident PT_LOAD exceeds stock RAM by {end - RAM_END} bytes")
    if report["errors"]:
        return report

    try:
        link = project.resident_check(config, image, RAM_END, stack_bytes, "_end")
        sections = allocated_sections(image, project)
        project.require(all(address >= LOAD_BASE for _, address in sections),
                        "allocated section overlaps the 64 KiB below the stock load address")
        declared = sorted(".dco_" + row["name"] for row in config["slots"])
        actual = sorted(name for name, _ in sections if name.startswith(".dco_"))
        project.require(actual == declared,
                        "allocated .dco_ sections must match the declared P1 slots")
        for slot in config["slots"]:
            project.require(not any(
                row["file_bytes"] and row["start"] < slot["base"] + slot["bytes"]
                and slot["base"] < row["start"] + row["file_bytes"]
                for row in loads
            ), f"slot {slot['name']} overlaps initialized PT_LOAD bytes")
        link_end = link["heap_start"]
        project.require(link_end >= end, "_end precedes the end of PT_LOAD")
    except ValueError as error:
        report["errors"].append(str(error))
        return report

    heap_start = (link_end + 3) & ~3       # mm_init aligns the C end symbol
    heap_charge = (heap_bytes + 3) & ~3    # mm_sbrk uses four-byte increments
    heap_capacity = report["stack_start"] - heap_start
    residual = heap_capacity - heap_charge - reserve_bytes
    report.update(
        linker_end=link_end, heap_start=heap_start, heap_capacity_bytes=heap_capacity,
        committed_preheap_bytes=heap_start - RAM_BASE,
        after_load_before_heap_bytes=heap_start - end,
        slot_reservation_bytes=sum(row["bytes"] for row in config["slots"]),
        aligned_heap_budget_bytes=heap_charge, residual_bytes=residual,
    )
    if residual <= 0:
        report["errors"].append("heap budget and operating reserve leave no positive stack margin")
    report["accepted"] = not report["errors"]
    return report


def check_members(config, root, sdk):
    slots = {slot["name"]: slot for slot in config["slots"]}
    results = []
    for member in config["members"]:
        slot = slots[member["slot"]]
        image = (root / member["elf"]).read_bytes()
        try:
            plan = sdk.load_plan(image, slot["base"], slot["bytes"], 32)
        except ValueError as error:
            raise ValueError(f"member {member['name']}: {error}") from error
        extent = max(row["memory_offset"] + row["memory_size"] for row in plan["segments"])
        results.append(dict(name=member["name"], slot=slot["name"],
                            elf_sha256=plan["image_sha256"], extent_bytes=extent,
                            slot_headroom_bytes=slot["bytes"] - extent))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("--sdk", type=Path, required=True, help="accepted KOS source root")
    parser.add_argument("--overlay-project", type=Path, help="SDK layout input (overlays.json)")
    parser.add_argument("--check-members", action="store_true",
                        help="also check fixed-linked ELF footprints of the declared members")
    parser.add_argument("--stack-bytes", type=integer, default=KOS_STACK_BYTES)
    parser.add_argument("--heap-bytes", type=integer, required=True)
    parser.add_argument("--reserve-bytes", type=integer, required=True)
    args = parser.parse_args()
    if args.check_members and not args.overlay_project:
        parser.error("--check-members requires --overlay-project")

    overlays = args.sdk.resolve() / "utils" / "kos-overlay"
    if not (overlays / "project.py").is_file():
        parser.error("--sdk must contain utils/kos-overlay/project.py")
    sys.path.insert(0, str(overlays))
    sys.dont_write_bytecode = True  # accepted SDK is read-only
    import elf_plan
    import project

    try:
        config = {"slots": [], "imports": {}}
        project_bytes = None
        if args.overlay_project:
            project_bytes = args.overlay_project.read_bytes()
            config = project.project(json.loads(project_bytes,
                                                object_pairs_hook=project.unique_pairs))
        report = budget(args.elf.read_bytes(), config, args.stack_bytes,
                        args.heap_bytes, args.reserve_bytes, project, elf_plan)
        if project_bytes is not None:
            report["overlay_project_sha256"] = hashlib.sha256(project_bytes).hexdigest()
        if report["accepted"] and args.check_members:
            report["members"] = check_members(config, args.overlay_project.parent, elf_plan)
    except (OSError, ValueError, TypeError) as error:
        parser.exit(1, f"stock budget: {error}\n")
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0 if report["accepted"] else 1


if __name__ == "__main__":
    sys.exit(main())
