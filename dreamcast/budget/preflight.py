#!/usr/bin/env python3
"""Gate a DotRDC split link before private disc staging."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

CHECKER = Path(__file__).with_name("check.py")
KOS_WORKER_ALIGNMENT = 8
KOS_INIT_MMU = 0x08000000


def worker_charge(value):
    name, separator, size = value.rpartition(":")
    if not separator or not name:
        raise argparse.ArgumentTypeError("expected NAME:BYTES for a heap-backed worker")
    try:
        size = int(size, 0)
    except ValueError as error:
        raise argparse.ArgumentTypeError("worker bytes must be an integer") from error
    if size <= 0 or size % KOS_WORKER_ALIGNMENT:
        raise argparse.ArgumentTypeError("worker stack bytes must be a positive multiple of eight")
    return name, size


def one_match(pattern, text, what):
    matches = re.findall(pattern, text, flags=re.MULTILINE)
    if len(matches) != 1:
        raise ValueError(f"expected one {what}")
    return matches[0]


def startup_layout(report, link_map, symbols):
    """Cross-check the GNU map against link symbols and the admitted load extents."""
    boundaries = {}
    for name in ("__bss_start", "_end"):
        address = int(one_match(r"^[ \t]*([0-9a-fA-F]+)[ \t]+[A-Za-z][ \t]+"
                                + name + r"[ \t]*$", symbols, f"ELF symbol {name}"), 16)
        mapped = int(one_match(r"^[ \t]*(0x[0-9a-fA-F]+)[ \t]+" + name
                               + r"[ \t]*=[ \t]*\.[ \t]*$", link_map,
                               f"map assignment for {name}"), 16)
        if address != mapped:
            raise ValueError(f"ELF and map disagree on {name}")
        boundaries[name] = address

    bss, end = boundaries["__bss_start"], boundaries["_end"]
    if not report["load_start"] <= bss <= end == report["linker_end"]:
        raise ValueError("startup zeroing bounds disagree with the resident layout")
    if bss < end and any(
        item["file_bytes"] and item["start"] < end
        and bss < item["start"] + item["file_bytes"]
        for item in report["loads"]
    ):
        raise ValueError("KOS startup zeroing overlaps initialized PT_LOAD bytes")

    for slot in report["slots"]:
        label = ".dco_" + slot["name"]
        base, size = one_match(
            r"^" + re.escape(label) + r"\s+(0x[0-9a-fA-F]+)[ \t]+(0x[0-9a-fA-F]+)\b",
            link_map, f"map reservation {label}")
        if (int(base, 16), int(size, 16)) != (slot["base"], slot["bytes"]):
            raise ValueError(f"ELF and map disagree on {label}")
        if not bss <= slot["base"] <= end - slot["bytes"]:
            raise ValueError(f"{label} lies outside the startup zeroing range")

    return dict(bss_start=bss, linker_end=end, startup_zero_bytes=end - bss)


def mmu_off_startup(image, loads, startup, symbols):
    """Verify the linked game flags and the KOS hooks that dispatch MMU init."""
    def symbol(name, kind):
        value = one_match(r"^[ \t]*([0-9a-fA-F]+)[ \t]+" + kind + "[ \t]+"
                          + name + r"[ \t]*$", symbols, "strong " + name)
        return int(value, 16)

    address = symbol("___kos_init_flags", "[RD]")
    for load in loads:
        if load["start"] <= address <= load["start"] + load["file_bytes"] - 4:
            start = load["file_offset"] + address - load["start"]
            flags = int.from_bytes(image[start:start + 4], "little")
            break
    else:
        raise ValueError("KOS init flags are outside initialized PT_LOAD data")
    if flags & KOS_INIT_MMU:
        raise ValueError("KOS init flags enable the MMU")

    for name in ("_arch_init_mmu_weak", "_arch_shutdown_mmu_weak"):
        address = symbol(name, "B")
        if not startup["bss_start"] <= address <= startup["linker_end"] - 4:
            raise ValueError(f"{name} is outside the KOS startup clear")
    return dict(kos_init_flags=flags, mmu_off_at_startup=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("--map", type=Path, required=True, help="GNU map from this exact link")
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--nm", default="sh-elf-nm", help="target GNU nm executable")
    parser.add_argument("--overlay-project", type=Path, required=True)
    parser.add_argument("--heap-other-bytes", type=lambda s: int(s, 0), required=True,
                        help="planned main heap charge excluding listed stack payloads")
    parser.add_argument("--heap-worker-stack", type=worker_charge, action="append", default=[],
                        metavar="NAME:BYTES", help="concurrently admitted heap-backed stack")
    parser.add_argument("--reserve-bytes", type=lambda s: int(s, 0), required=True)
    parser.add_argument("--require-mmu-off", action="store_true",
                        help="require explicit MMU-off flags and cleared KOS MMU hooks")
    args = parser.parse_args()
    workers = dict(args.heap_worker_stack)
    if len(workers) != len(args.heap_worker_stack):
        parser.error("heap worker labels must be unique")
    if args.heap_other_bytes < 0 or args.reserve_bytes <= 0:
        parser.error("heap-other must be nonnegative and operating reserve must be positive")

    try:
        result = subprocess.run(
            [sys.executable, "-B", str(CHECKER), str(args.elf), "--sdk", str(args.sdk),
             "--overlay-project", str(args.overlay_project), "--check-members",
             "--heap-bytes", str(args.heap_other_bytes + sum(workers.values())),
             "--reserve-bytes", str(args.reserve_bytes)],
            capture_output=True, text=True)
        if result.returncode:
            sys.stdout.write(result.stdout)
            sys.stderr.write(result.stderr)
            return result.returncode
        report = json.loads(result.stdout)
        map_bytes = args.map.read_bytes()
        symbols = subprocess.check_output([args.nm, "-n", "--defined-only", str(args.elf)],
                                          text=True)
        project_sha = report.pop("overlay_project_sha256")
        if hashlib.sha256(args.overlay_project.read_bytes()).hexdigest() != project_sha:
            raise ValueError("overlay project changed during preflight")
        image = args.elf.read_bytes()
        if hashlib.sha256(image).hexdigest() != report["elf_sha256"]:
            raise ValueError("resident ELF changed during preflight")
        report["stock_preflight"] = startup_layout(report, map_bytes.decode(), symbols)
        if args.require_mmu_off:
            report["stock_preflight"].update(
                mmu_off_startup(image, report["loads"], report["stock_preflight"], symbols))
        report["stock_preflight"].update(
            map_sha256=hashlib.sha256(map_bytes).hexdigest(),
            overlay_project_sha256=project_sha,
            heap_other_bytes=args.heap_other_bytes,
            heap_worker_stack_payload_bytes=sum(workers.values()),
            heap_worker_stacks=workers,
            worker_high_water_verified=False,
            vblank_maple_verified=False,
        )
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"split-link preflight: {error}\n")
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
