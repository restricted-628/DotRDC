"""Generate slot-indexed root spheres for the selected practice stage owner."""
import argparse
import json
from math import isfinite
from pathlib import Path
import struct

from cook_practice import ELF, MODEL
from monster_inventory import Iso, digest, extent, image_reader, words


PRACTICE_GROUPS = ((0, 0, 5, "stage"), (6, 74, 10, "terrain"))


def generate(iso_path, manifest):
    book = json.loads(manifest.read_bytes())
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
            sphere = struct.unpack("<4f", extent(nodes, 0x30, 16))
            if not all(map(isfinite, sphere)) or sphere[3] <= 0:
                raise ValueError(f"slot {slot} has an invalid root sphere")
            center = ", ".join(value.hex() + "f" for value in sphere[:3])
            radius = sphere[3].hex() + "f"
            rows.append(f"    {{{{{center}}}, {radius}}}, /* slot {slot} */")
        tables.extend([*rows, "};", ""])
    return "\n".join(tables)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("iso", "manifest", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(args.iso, args.manifest))
