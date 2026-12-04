"""Read authored opening model spheres in the selected cooked skeleton order."""
import argparse
import json
from pathlib import Path
import struct

from cook_practice import ELF, MODEL, Skeleton
from monster_inventory import digest, extent
from prepare_field_bounds import node_spheres, sphere_initializer


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for file in ("retail_elf", "retail_archive", "catalogue", "cooked_archive", "read_plan", "output"):
        parser.add_argument(file, type=Path)
    args = parser.parse_args()
    elf = args.retail_elf.read_bytes()
    retail = args.retail_archive.read_bytes()
    cooked = args.cooked_archive.read_bytes()
    plan_bytes = args.read_plan.read_bytes()
    plan = json.loads(plan_bytes)
    catalogue_bytes = args.catalogue.read_bytes()
    catalogue = json.loads(catalogue_bytes)
    if digest(elf) != ELF or digest(retail) != MODEL or digest(catalogue_bytes) != plan["catalogue_sha256"]:
        raise ValueError("opening source or catalogue changed")
    if digest(cooked) != plan["archive"]["sha256"] or len(cooked) != plan["archive"]["bytes"]:
        raise ValueError("opening AFS identity changed")
    route = plan["route"]
    if (route["mode"], route["tkcamp_mode"], route["group"], route["set"],
        route["source_ordinal"], route["empty_draw_slots"]) != (11, 0, 3, 4, 37, [42, 43]):
        raise ValueError("unexpected opening slot owner")
    models = plan["models"]
    if [(m["slot"], m["model"]) for m in models] != list(zip(range(34, 42), (400, 401, 402, 404, 405, 407, 408, 409))):
        raise ValueError("unexpected stone models")

    lines = [f"/* Generated from verified opening model plan {digest(plan_bytes)}. */", ""]
    result = []
    for member in models:
        row, = (r for r in catalogue["rows"] if r["ordinal"] == route["source_ordinal"]
                and r["subindex"] == member["source_subindex"])
        for key in ("slot", "model", "source_offset", "source_bytes", "source_sha256", "rh0_sha256", "translation_factor"):
            if row[key] != member[key]:
                raise ValueError(f"slot {member['slot']} disagrees with the model catalogue")
        source = extent(retail, member["source_offset"], member["source_bytes"])
        if digest(source) != member["source_sha256"]:
            raise ValueError(f"slot {member['slot']} original interval changed")
        body = extent(source, 0, row["rh0_bytes"])
        if digest(body) != member["rh0_sha256"]:
            raise ValueError(f"slot {member['slot']} original model changed")
        skeleton = Skeleton(body)
        if skeleton.factor != member["translation_factor"]:
            raise ValueError(f"slot {member['slot']} translation factor changed")
        node_block = extent(body, skeleton.header[4], skeleton.header[5])
        spheres = node_spheres(node_block)
        stream = member["streams"]["skeleton"]
        selected = extent(cooked, stream["offset"], stream["bytes"])
        ordered = b"".join(struct.pack("<iHH3f3i3f", parent, flags, joint, *scale, *rotation, *position)
                           for parent, scale, flags, joint, rotation, position in skeleton.nodes)
        if digest(selected) != stream["sha256"] or selected != ordered:
            raise ValueError(f"slot {member['slot']} original node ordering differs from the cooked skeleton")
        if len(spheres) != len(skeleton.nodes) or len(spheres) != member["node_count"] or spheres[0][3] <= 0:
            raise ValueError(f"slot {member['slot']} original sphere table mismatch")

        slot = member["slot"]
        lines.append(f"static const dotr_model_node_sphere_t dotr_opening_slot_{slot}_bounds[] = {{")
        lines.extend(f"    {sphere_initializer(sphere)}," for sphere in spheres)
        lines.extend(["};", ""])
        result.append({"slot": slot, "model": member["model"], "nodes": len(spheres),
                       "rh0_sha256": member["rh0_sha256"], "skeleton_sha256": stream["sha256"],
                       "translation_factor": skeleton.factor, "spheres": spheres})

    contents = ("\n".join(lines) + "\n").encode()
    args.output.write_bytes(contents)
    args.output.with_suffix(".json").write_text(json.dumps({
        "read_plan_sha256": digest(plan_bytes), "include_sha256": digest(contents), "models": result,
    }, indent=2) + "\n")
    print(f"{len(result)} slots, {sum(row['nodes'] for row in result)} original spheres in cooked skeleton order")
    print(f"{digest(contents)}  {args.output}")


if __name__ == "__main__":
    main()
