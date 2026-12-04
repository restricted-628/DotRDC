"""Generate authored joint spheres for practice terrain and stage models."""
import argparse
from hashlib import sha256
import json
from math import isfinite
from pathlib import Path
import struct

from cook_practice import ELF, MODEL
from monster_inventory import Iso, digest, extent, image_reader, words


PRACTICE_GROUPS = ((0, 0, 5, "stage"), (6, 74, 10, "terrain"))


def node_spheres(nodes):
    spheres = []
    pending = [0]
    visited = set()
    while pending:
        offset = pending.pop()
        if offset in visited or offset % 16:
            raise ValueError("invalid RH0 bounds traversal")
        visited.add(offset)
        node = extent(nodes, offset, 64)
        sphere = struct.unpack_from("<4f", node, 0x30)
        if not all(map(isfinite, sphere)) or sphere[3] < 0:
            raise ValueError("invalid RH0 node sphere")
        spheres.append(sphere)
        for link in (0x2C, 0x1C):
            child, = struct.unpack_from("<I", node, link)
            if child:
                pending.append(child & 0x0FFFFFFF)
    return spheres


def sphere_initializer(sphere):
    center = ", ".join(value.hex() + "f" for value in sphere[:3])
    return f"{{{{{center}}}, {sphere[3].hex()}f}}"


def generate(iso_path, manifest, leader_plan=None):
    manifest_raw = manifest.read_bytes()
    book = json.loads(manifest_raw)
    if (book["source_elf_sha256"], book["source_model_archive_sha256"]) != (ELF, MODEL):
        raise ValueError("unexpected model provenance")
    with iso_path.open("rb") as file:
        iso = Iso(file)
        elf = iso.read(*iso.find("SLUS_205.15"))
        archive = iso.read(*iso.find("DATA/MODEL.MRG"))
    if digest(elf) != ELF or digest(archive) != MODEL:
        raise ValueError("unexpected practice source")
    read = image_reader(elf)

    def u32(address):
        return struct.unpack("<I", read(address, 4))[0]

    tables = []
    for group, first_slot, count, role in PRACTICE_GROUPS:
        ordinal, = struct.unpack("<H", read(0x292BA4 + group * 8, 2))
        start = u32(0x292A50 + 4 * ordinal)
        end = u32(0x292A54 + 4 * ordinal)
        source_first = u32(0x292CA0 + 4 * ordinal)
        source_count = u32(0x292DE0 + 4 * ordinal)
        if (source_first, source_count) != (first_slot, count):
            raise ValueError(f"group {group} slot range changed")
        offsets_address = u32(0x292E80 + 4 * ordinal)
        offsets = (*struct.unpack(f"<{count}I", read(offsets_address, count * 4)), end - start)
        rows = [f"static const dotr_model_node_sphere_t dotr_practice_{role}_sphere[{count}] = {{"]
        extra_nodes = []
        ranges = []
        for part in range(count):
            model, = [row for row in book["rows"] if row["archive"] == "MODEL"
                      and (row["ordinal"], row["subindex"]) == (ordinal, part)]
            slot = first_slot + part
            offset = start + offsets[part]
            size = offsets[part + 1] - offsets[part]
            member = extent(archive, offset, size)
            if (model["slot"], model["role"], model["source_offset"], model["source_bytes"],
                model["source_sha256"]) != (slot, role, offset, size, digest(member)):
                raise ValueError(f"slot {slot} model receipt disagrees with original group")
            header = words(member, 0, 28)
            if header[0] != 0x304852 or header[5] < 64:
                raise ValueError(f"slot {slot} has no bounded RH0 root node")
            nodes = extent(extent(member, 0, header[3]), header[4], header[5])
            spheres = node_spheres(nodes)
            if len(spheres) != model["nodes"] or spheres[0][3] <= 0:
                raise ValueError(f"slot {slot} has an invalid sphere table")
            rows.append(f"    {sphere_initializer(spheres[0])}, /* slot {slot} */")
            name = f"dotr_practice_{role}_sphere[{part}]"
            if len(spheres) > 1:
                name = f"dotr_practice_slot_{slot}_spheres"
                extra_nodes.append(f"static const dotr_model_node_sphere_t {name}[] = {{")
                extra_nodes.extend(f"    {sphere_initializer(sphere)}," for sphere in spheres)
                extra_nodes.extend(["};", ""])
                pointer = name
            else:
                pointer = "&" + name
            ranges.append(f"    {{{pointer}, {len(spheres)}}},")
        tables.extend([*rows, "};", "", *extra_nodes,
                       f"static const practice_sphere_range_t dotr_practice_{role}_ranges[] = {{",
                       *ranges, "};", ""])
    leader_ranges = ["    {NULL, 0},", "    {NULL, 0},"]
    if leader_plan:
        plan = json.loads(leader_plan.read_bytes())
        if (plan["schema"] != "dotrdc-practice-leader-ranges-v1"
                or sha256(manifest_raw).hexdigest() != plan["catalogue_sha256"]
                or len(plan["leaders"]) != 2):
            raise ValueError("unexpected practice leader bounds plan")
        for i, model in enumerate(plan["leaders"]):
            slot = 5 + i
            ordinal = model["source_ordinal"]
            row, = (row for row in book["rows"] if row["archive"] == "MODEL"
                    and (row["ordinal"], row["subindex"]) == (ordinal, 0))
            start = u32(0x292A50 + 4 * ordinal)
            size = u32(0x292A54 + 4 * ordinal) - start
            original = extent(archive, start, size)
            identity = (slot, ordinal, start, size, digest(original))
            if (row["slot"], row["ordinal"], row["source_offset"], row["source_bytes"],
                row["source_sha256"]) != identity or (
                model["slot"], model["source_ordinal"], model["source_offset"],
                model["source_bytes"], model["source_sha256"]) != identity:
                raise ValueError(f"unexpected leader source at slot {slot}")
            header = words(original, 0, 28)
            if header[0] != 0x304852 or digest(extent(original, 0, header[3])) != model["rh0_sha256"]:
                raise ValueError(f"unexpected leader RH0 at slot {slot}")
            nodes = extent(extent(original, 0, header[3]), header[4], header[5])
            spheres = node_spheres(nodes)
            if len(spheres) != 1 or spheres[0][3] <= 0:
                raise ValueError(f"unexpected leader root at slot {slot}")
            name = f"dotr_practice_leader_sphere_{slot}"
            tables.extend([f"static const dotr_model_node_sphere_t {name} = {sphere_initializer(spheres[0])};", ""])
            leader_ranges[i] = f"    {{&{name}, 1}},"
    tables.extend(["static const practice_sphere_range_t dotr_practice_leader_ranges[2] = {",
                   *leader_ranges, "};", ""])
    return "\n".join(tables)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("iso", "manifest", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--leaders", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(args.iso, args.manifest, args.leaders))
