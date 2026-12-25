#!/usr/bin/env python3
"""Pack the verified DCo@ project into AFS archives with the original stems."""
import argparse
import csv
import hashlib
import importlib
import json
import re
import struct
import sys
from pathlib import Path

INVENTORY = Path(__file__).resolve().parents[2] / "config/modules.tsv"
SECTOR = 2048
OLD_BLOCK = 0x8000
MAX_SOURCE = (1 << 31) - 1
# Physical capacities from the original NTSC-U ISO; group IDs are the game's.
GROUPS = {
    "c": ("CMODULE", 0, 1000, 78),
    "b": ("BMODULE", 1, 683, 683),
    "m": ("MMODULE", 2, 683, 1),
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def aligned(size):
    return (size + SECTOR - 1) & -SECTOR


def inventory(raw):
    members, occupied = {}, set()
    for row in csv.DictReader(raw.decode("ascii").splitlines(), delimiter="\t"):
        name = row["name"]
        if not re.fullmatch("[cbm][0-9]{3}", name) or name in members:
            raise ValueError(f"invalid or duplicate original member: {name}")
        archive, group, capacity, _ = GROUPS[name[0]]
        offset = int(row["offset"], 0)
        if (row["mrg"] != archive + ".MRG" or not 0 <= offset < capacity * OLD_BLOCK
                or offset % OLD_BLOCK or (group, offset) in occupied):
            raise ValueError(f"invalid or reused original archive ordinal: {name}")
        occupied.add((group, offset))
        members[name] = (group, offset // OLD_BLOCK)
    for archive, group, _, count in GROUPS.values():
        if sum(g == group for g, _ in members.values()) != count:
            raise ValueError(f"incomplete original member inventory: {archive}")
    return members


def unique(rows):
    index = {row["name"]: row for row in rows}
    if not index or len(index) != len(rows):
        raise ValueError("empty or duplicate SDK project records")
    return index


def collect(project_file, members, allow_partial, verify, *, fixed_elfs=None):
    project_bytes = project_file.read_bytes()
    project = json.loads(project_bytes)
    if "version" in project:
        raise ValueError("rebuild numbered overlay packages with the current SDK")
    slots, rows = unique(project["slots"]), unique(project["members"])
    if rows.keys() - members.keys():
        raise ValueError("SDK project contains a member not in the original inventory")
    if not allow_partial and members.keys() != rows.keys():
        raise ValueError(f"full archive build requires all 762 members; got {len(rows)}")
    checked = []
    catalog_ids = {row["name"]: i for i, row in enumerate(project["members"])}
    for name, row in sorted(rows.items()):
        leaf = f"member_{name}.dco"
        slot, identity = slots[row["slot"]], row["identity"]
        if (row["package"] != leaf or slot["profile"] != "p1"
                or identity.get("member_id") != catalog_ids[name]
                or identity["abi_profile"] != 1
                or identity["execution_base"] != slot["base"]
                or identity["slot_bytes"] != slot["bytes"]):
            raise ValueError(f"bad canonical package name or P1 placement: {name}")
        package = project_file.with_name(leaf).read_bytes()
        if identity.get("layout") == "PK":
            # Compact DCo keeps only loadable bytes. Rebuild from the linked
            # ELF named by the game inventory, never a path from the manifest.
            if fixed_elfs is None:
                raise ValueError(f"compact member {name} requires --fixed-elfs")
            verify(package, identity, (fixed_elfs / f"{name}.elf").read_bytes())
        else:
            verify(package, identity)
        group, ordinal = members[name]
        checked.append((group, ordinal, dict(name=name, package=leaf, slot=row["slot"],
                                            elf_sha256=identity["elf_sha256"],
                                            sha256=identity["package_sha256"]), package))
    return digest(project_bytes), checked


def pack_group(capacity, entries):
    table = bytearray(aligned(16 + 8 * capacity))
    struct.pack_into("<4sI", table, 0, b"AFS\0", capacity)
    payload, names, receipt = bytearray(), bytearray(), []
    previous = -1
    for ordinal, row, package in entries:
        if not previous < ordinal < capacity or not package:
            raise ValueError("invalid or unordered AFS member")
        previous = ordinal
        offset = len(table) + len(payload)
        end = offset + aligned(len(package))
        if end > MAX_SOURCE:
            raise ValueError("archive exceeds KOS source limit")
        struct.pack_into("<II", table, 8 + 8 * ordinal, offset, len(package))
        payload.extend(package)
        payload.extend(bytes(end - offset - len(package)))
        names.extend(struct.pack("<32s12xI", row["package"].encode("ascii"), len(package)))
        receipt.append(dict(row, ordinal=ordinal, offset=offset, bytes=len(package)))
    if names:
        struct.pack_into("<II", table, 8 + 8 * capacity, len(table) + len(payload), len(names))
        payload.extend(names)
        payload.extend(bytes(aligned(len(names)) - len(names)))
    if len(table) + len(payload) > MAX_SOURCE:
        raise ValueError("archive exceeds KOS source limit")
    return bytes(table + payload), receipt


def c_catalog(archives):
    header = """/* Generated from the verified AFS build. Do not edit. */
#ifndef DOTR_OVERLAY_AFS_GENERATED_H
#define DOTR_OVERLAY_AFS_GENERATED_H
#include <stdint.h>
#include "dco_project.h"

typedef struct {
    uint32_t selector; /* high 16: group, low 16: card */
    uint32_t ordinal;
    uint32_t offset;
    enum dco_member_id member; /* P1 slot, length and project ID from SDK catalogue */
} dotr_overlay_afs_member_t;

typedef struct {
    const char *path;
    uint32_t bytes;
} dotr_overlay_afs_archive_t;

extern const dotr_overlay_afs_archive_t dotr_overlay_afs_archives[3];
const dotr_overlay_afs_member_t *dotr_overlay_afs_find(unsigned group, unsigned card);
#endif
"""
    paths = sorted((a["group"], a["path"], a["bytes"]) for a in archives)
    rows = sorted(((a["group"] << 16) | int(m["name"][1:]), m)
                  for a in archives for m in a["members"])
    lines = ['#include "dotr_overlay_afs.generated.h"', '#include <stddef.h>',
             'const dotr_overlay_afs_archive_t dotr_overlay_afs_archives[3] = {']
    lines.extend(f'    [{group}] = {{"{path}", {size}}},' for group, path, size in paths)
    lines.extend(['};', 'static const dotr_overlay_afs_member_t members[] = {'])
    lines.extend(f'    {{0x{key:08x}, {m["ordinal"]}, {m["offset"]}, '
                 f'DCO_MEMBER_{m["name"].upper()}}},' for key, m in rows)
    lines.extend("""};
const dotr_overlay_afs_member_t *dotr_overlay_afs_find(unsigned group, unsigned card) {
    if (group >= 3 || card > UINT16_MAX) return NULL;
    uint32_t selector = (group << 16) | card;
    size_t lo = 0, hi = sizeof members / sizeof members[0];
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (members[mid].selector < selector) lo = mid + 1;
        else if (members[mid].selector > selector) hi = mid;
        else return &members[mid];
    }
    return NULL;
}""".splitlines())
    return header, "\n".join(lines) + "\n"


def build(project, output, allow_partial, verify, original=INVENTORY, *, fixed_elfs=None):
    raw = original.read_bytes()
    members = inventory(raw)
    project_sha, packages = collect(project, members, allow_partial, verify,
                                    fixed_elfs=fixed_elfs)
    output.mkdir(exist_ok=False)
    data = output / "DATA"
    data.mkdir()
    archives = []
    for stem, group, capacity, _ in GROUPS.values():
        filename = stem + ".AFS"
        entries = sorted((ordinal, row, package) for g, ordinal, row, package in packages if g == group)
        packed, ranges = pack_group(capacity, entries)
        (data / filename).write_bytes(packed)
        archives.append(dict(path="/cd/DATA/" + filename, group=group, ordinals=capacity,
                             bytes=len(packed), sha256=digest(packed), members=ranges))
    header, source = c_catalog(archives)
    (output / "dotr_overlay_afs.generated.h").write_text(header)
    (output / "dotr_overlay_afs.generated.c").write_text(source)
    receipt = dict(schema="dotrdc-overlay-afs-v1", version=1, sector_bytes=SECTOR,
                   project_sha256=project_sha, module_inventory_sha256=digest(raw),
                   complete=len(packages) == len(members),
                   missing_members=sorted(members.keys() - {r["name"] for _, _, r, _ in packages}),
                   archives=archives)
    (output / "overlays-afs.json").write_text(json.dumps(receipt, indent=2) + "\n")
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="canonical SDK package output project.json")
    parser.add_argument("output", type=Path, help="fresh directory for archives and receipt")
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--fixed-elfs", type=Path,
                        help="directory of original <member>.elf files for compact packages")
    parser.add_argument("--allow-partial", action="store_true",
                        help="private bounded prototype only; unlinked original members stay holes")
    args = parser.parse_args()
    try:
        sys.path.insert(0, str(args.sdk.resolve(strict=True) / "utils/kos-overlay"))
        verify = importlib.import_module("dco_pack").verify
        receipt = build(args.project, args.output, args.allow_partial, verify,
                        fixed_elfs=args.fixed_elfs)
    except (ImportError, OSError, ValueError, KeyError, TypeError, struct.error) as error:
        parser.exit(1, f"overlay-afs: {error}\n")
    print(f"{sum(len(a['members']) for a in receipt['archives'])}/762 members; "
          f"complete={receipt['complete']}; {args.output / 'overlays-afs.json'}")


if __name__ == "__main__":
    main()
