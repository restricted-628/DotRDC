"""Bind fresh SH-4 entry objects to a resident probe and package one P1 window."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys

from overlay_afs import INVENTORY, build, inventory
from shared_window_layout import WINDOW, check, validate

ROOT = Path(__file__).resolve().parents[2]
HEADER = struct.Struct("<16sHHIIIIIHHHHHH")
PHDR = struct.Struct("<8I")


def linker_script(base):
    return f"""OUTPUT_ARCH(sh)
PHDRS {{ code PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }}
SECTIONS {{
    . = {base:#x};
    .text : {{ *(.text .text.*) *(.rodata .rodata.* .srodata .srodata.*) }} :code
    . = ALIGN(4096);
    .data : {{ *(.data .data.* .sdata .sdata.*) }} :data
    .bss (NOLOAD) : {{ *(.bss .bss.* .sbss .sbss.*) *(COMMON) }} :data
    ASSERT(. <= {base + WINDOW:#x}, "overlay exceeds shared execution window")
    /DISCARD/ : {{ *(.comment .note.GNU-stack) }}
}}
"""


def loaded_image(path, normalize=False):
    """Compare mapped bytes, permissions, zero-fill and entry across objcopy."""
    image = bytearray(path.read_bytes())
    header = HEADER.unpack_from(image)
    if header[1:4] != (2, 42, 1) or header[9] != PHDR.size:
        raise ValueError(f"not a little-endian SH executable: {path}")
    segments = []
    changed = False
    for i in range(header[10]):
        at = header[5] + i * PHDR.size
        kind, off, addr, phys, size, mem, flags, _ = PHDR.unpack_from(image, at)
        if kind != 1:
            continue
        # GNU ld emits a dummy PT_LOAD for a member without any writable
        # data/BSS. Represent that unused PHDR as PT_NULL for the SDK.
        if (addr, phys, size, mem) == (0, 0, 0, 0):
            if normalize:
                image[at:at + PHDR.size] = bytes(PHDR.size)
                changed = True
            continue
        if off + size > len(image):
            raise ValueError(f"truncated load segment: {path}")
        segments.append((addr, mem, flags, image[off:off+size]))
    if changed:
        path.write_bytes(image)
    return header[4], segments


def link_one(row, addresses, fixed, objects, cross):
    name = row["member"]
    entry = "dotr_play_" + name
    source = ROOT / "src/mod" / (name + ".c")
    obj = objects / (name + ".o")
    if (row["entry"] != entry or
            sha256(source.read_bytes()).hexdigest() != row["source_sha256"] or
            sha256(obj.read_bytes()).hexdigest() != row["object_sha256"]):
        raise ValueError(f"stale member audit: {name}")
    imports = [item["name"] for item in row["imports"]]
    output = fixed / (name + ".elf")
    subprocess.run([cross+"ld", "-EL", "-T", fixed/"member.ld", "-e", "_"+entry,
                    "--no-undefined", *(f"--defsym={s}={addresses[s]:#x}" for s in imports),
                    obj, "-o", output], check=True)
    before = loaded_image(output)
    # Imports are already resolved to resident words. Remove their absolute
    # symbol records, not the addresses in the load image.
    subprocess.run([cross+"objcopy", "--redefine-sym", "_"+entry+"=_overlay_entry",
                    *("--strip-symbol="+s for s in imports), output], check=True)
    if loaded_image(output, normalize=True) != before:
        raise ValueError(f"post-link changes to loaded image: {name}")


def run(args):
    sys.path.insert(0, str(args.sdk.resolve() / "utils/kos-overlay"))
    from dco_pack import verify
    from project import json_bytes, packages, project, resident_check, write_new

    args.bindings = args.probe / "bindings.json"
    args.resident = args.probe / "overlay-link-probe.elf"
    args.nm = args.cross + "nm"
    args.stack_bytes = 0x20000
    bindings = json.loads(args.bindings.read_bytes())
    base = bindings["window"]
    audit = args.imports.read_bytes()
    rows = json.loads(audit)
    names = {row["member"] for row in rows}
    addresses = {s: v["address"] for s, v in bindings["symbol_bindings"].items()}
    if (bindings["window_bytes"] != WINDOW or len(rows) != len(names) or
            names != set(inventory(INVENTORY.read_bytes())) or
            sha256(audit).hexdigest() != bindings["import_audit_sha256"] or
            set(addresses) != {i["name"] for row in rows for i in row["imports"]}):
        raise ValueError("probe and member audit disagree")

    config = project(dict(
        slots=[dict(name="effect_exec", profile="p1", base=base, bytes=WINDOW)],
        members=[dict(name=m, slot="effect_exec", elf=f"fixed/{m}.elf") for m in sorted(names)]))
    resident = resident_check(config, args.resident.read_bytes(), 0x8d000000, args.stack_bytes, "_end")
    if resident["resident_sha256"] != bindings["resident_sha256"]:
        raise ValueError("probe ELF and bindings disagree")
    args.output.mkdir()
    # The budget preflight reloads the SDK *input* beside the fixed ELFs,
    # not package/project.json (which describes the packed output).
    (args.output / "overlays.json").write_bytes(json_bytes(config))
    fixed = args.output / "fixed"
    fixed.mkdir()
    (fixed / "member.ld").write_text(linker_script(base))
    with ThreadPoolExecutor(args.jobs) as pool:
        for _ in pool.map(lambda row: link_one(row, addresses, fixed, args.objects, args.cross), rows):
            pass
    result = packages(config, args.output, compact=True)
    receipt = json.loads(result["project.json"])
    receipt.update(resident_link=resident, resident_link_checked=True)
    check(receipt, validate(receipt), args)
    result["project.json"] = json_bytes(receipt)
    package = args.output / "package"
    write_new(package, result)
    build(package / "project.json", args.output / "afs", False, verify, fixed_elfs=fixed)
    print(f"Packed {len(rows)} fixed members. Final resident relink still required.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("imports", type=Path, help="same direct-import audit used for the probe")
    parser.add_argument("objects", type=Path, help="directory of audited rooted SH-4 .o files")
    parser.add_argument("output", type=Path, help="new package and AFS directory")
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--cross", default="sh-elf-")
    parser.add_argument("--jobs", type=int, default=4)
    run(parser.parse_args())
