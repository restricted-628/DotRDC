"""Emit the private C binding plan for the verified practice MODEL.AFS."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct


GROUPS = ((0, 0, 0, 5), (6, 38, 74, 10))
KINDS = {"field-cache": "PRACTICE_CACHE", "surface": "PRACTICE_SURFACE"}


def check_terrain_tint_coverage(archive, member, offset, logical, slot, width, height, entries):
    """The native selected-tile composite masks with the opaque silhouette."""
    if member == "surface":
        data = archive[offset:offset + logical]
        if entries:
            book = data[:entries * 8]
            indices = set(data[entries * 8:entries * 8 + width * height // 4])
            bank = 256 - entries
            fail_if(any(index < bank or any(channel < 128 for channel in
                        book[(index-bank)*8+1:(index-bank+1)*8:2]) for index in indices),
                    f"selected-terrain coverage requires opaque VQ texels at slot {slot}")
        else:
            fail_if(any(channel < 128 for channel in data[1:width*height*2:2]),
                    f"selected-terrain coverage requires opaque texels at slot {slot}")
    elif member == "field-cache":
        section = archive[offset:offset + logical]
        fail_if(len(section) < 128 or struct.unpack_from("<4sHHIH", section) !=
                (b"CACH", 0, 128, logical, 1),
                f"invalid ordinary Chunk cache at slot {slot}")
        strips, = struct.unpack_from("<I", section, 16)
        first, = struct.unpack_from("<I", section, 32)
        stride, = struct.unpack_from("<H", section, 72)
        fail_if(first < 128 or stride != 160 or first + strips * stride > logical,
                f"invalid selected-terrain cache descriptor at slot {slot}")
        for at in range(first, first + strips * stride, stride):
            present, source, destination = struct.unpack_from("<III", section, at)
            fail_if((present & 1 and (source, destination) != (1, 0)) or section[at + 14] & 8,
                    f"selected-terrain coverage requires opaque strips at slot {slot}")


def fail_if(condition, message):
    if condition:
        raise ValueError(message)


def generate(plan_path, catalogue_path, archive_path, leader_plan=None):
    plan = json.loads(plan_path.read_bytes())
    catalogue_raw = catalogue_path.read_bytes()
    archive = archive_path.read_bytes()
    fail_if(plan["schema"] != "dotrdc-practice-model-ranges-v1"
            or plan["path"] != "/cd/DATA/MODEL.AFS"
            or plan["package_bytes"] != len(archive)
            or sha256(archive).hexdigest() != plan["package_sha256"]
            or sha256(catalogue_raw).hexdigest() != plan["catalogue_sha256"],
            "practice plan, archive or catalogue mismatch")
    tag, count = struct.unpack_from("<4sI", archive)
    fail_if(tag != b"AFS\0" or 8 + count * 8 > len(archive), "invalid AFS directory")
    catalogue = {(r["ordinal"], r["subindex"]): r
                 for r in json.loads(catalogue_raw)["rows"] if r["archive"] == "MODEL"}

    resources = {}
    models = []
    selected = []
    for group, (kind, ordinal, first, capacity) in zip(plan["groups"], GROUPS, strict=True):
        fail_if((group["group"], group["set"], group["source_ordinal"], len(group["models"])) !=
                (kind, 0, ordinal, capacity), "unexpected practice group")
        selected.extend((ordinal, part, first + part, model, False)
                        for part, model in enumerate(group["models"]))

    leader_numbers = []
    if leader_plan:
        leaders = json.loads(leader_plan.read_bytes())
        identity = ("path", "package_bytes", "package_sha256", "receipt_sha256", "catalogue_sha256")
        fail_if(leaders["schema"] != "dotrdc-practice-leader-ranges-v1"
                or any(leaders[key] != plan[key] for key in identity)
                or len(leaders["leaders"]) != 2, "leader plan refers to another archive")
        for offset, model in enumerate(leaders["leaders"]):
            slot = 5 + offset
            ordinal = model["source_ordinal"]
            row = catalogue[ordinal, 0]
            number = model["model_number"]
            fail_if(row["role"] != "leader" or not 0 <= number < 200
                    or row["slot"] != slot
                    or (row["deck"], row["card"]) != (model["deck"], model["card"]),
                    f"invalid first-practice leader identity at slot {slot}")
            leader_numbers.append(number)
            selected.append((ordinal, 0, slot, model, True))

    group_resources = set()
    shared_leader_geometry = None
    for ordinal, part, slot, model, leader in selected:
        row = catalogue[ordinal, part]
        fail_if(model["slot"] != slot or model["source_subindex"] != part or row["slot"] != slot
                or any(model[k] != row[k] for k in ("source_offset", "source_bytes", "source_sha256",
                                                    "rh0_sha256", "nodes")),
                f"invalid practice slot {slot}")
        motions = {m["index"]: m for m in row["motions"]}
        geometry_kinds = ("vertex", "polygon") if leader else ("field-cache",)
        geometry = [(kind, row["streams"][kind] if leader else row["field_cache"], {}) for kind in geometry_kinds]
        expected = list(geometry)
        if leader:
            geometry_ordinals = tuple(payload["afs_ordinal"] for _, payload, _ in geometry)
            if shared_leader_geometry is None:
                shared_leader_geometry = geometry_ordinals
            fail_if(shared_leader_geometry != geometry_ordinals or motions or row["nodes"] != 1
                    or any(draw["section"] != 2 or draw.get("blend_enabled") for draw in row["draws"]),
                    f"unsupported paired leader shape at slot {slot}")
        expected.extend((kind, row["streams"][kind], {}) for kind in ("skin", "material", "skeleton"))
        expected.extend(("motion", m["payload"], {"motion": i, "frames": m["frames"]})
                        for i, m in motions.items())
        expected.extend(("surface", s["payload"], {"source_texture": s["texture"], "texture": i})
                        for i, s in enumerate(row["surfaces"]))
        refs = model["members"]
        fail_if(len(refs) != len(expected), f"member count differs at slot {slot}")
        for ref, (kind, payload, extra) in zip(refs, expected, strict=True):
            index = ref["ordinal"]
            fail_if((ref["kind"], index, ref["logical"], ref["sha256"]) !=
                    (kind, payload["afs_ordinal"], payload["bytes"], payload["sha256"])
                    or any(ref[k] != v for k, v in extra.items()) or not 0 <= index < count,
                    f"wrong extent identity at slot {slot}")
            offset, logical = struct.unpack_from("<II", archive, 8 + index * 8)
            stored = (logical + 2047) & -2048
            fail_if((offset, logical, stored) != (ref["offset"], ref["logical"], ref["sector_bytes"])
                    or offset % 2048 or offset + stored > len(archive)
                    or any(archive[offset + logical:offset + stored])
                    or sha256(archive[offset:offset + logical]).hexdigest() != ref["sha256"],
                    f"invalid archived bytes at member {index}")
            width = height = entries = 0
            if kind == "surface":
                surface = row["surfaces"][ref["texture"]]
                layout = surface["layout"]
                keys = ("format", "width", "height", "codebook_entries", "sample_address_bias", "upload_bytes")
                fail_if(any(ref[k] != layout[k] for k in keys)
                        or ref["vq_index_base"] != layout["index_base"]
                        or ref["vram_payload_bytes"] != logical or ref["upload_bytes"] != logical
                        or logical % 32, f"unqualified texture upload {index}")
                width, height, entries = (ref[k] for k in ("width", "height", "codebook_entries"))
                expected_format = "vq-argb1555" if entries else "twiddled-argb1555"
                fail_if(ref["format"] != expected_format or not 0 <= entries <= 256,
                        f"unsupported texture format {index}")
                fail_if(ref["source_sampler"] != [{k: b[k] for k in ("address", "tex1", "clamp")}
                                                   for b in surface["bindings"]],
                        f"sampler receipt differs at member {index}")
            if 74 <= slot < 84 and kind in ("surface", "field-cache"):
                check_terrain_tint_coverage(archive, kind, offset, logical, slot,
                                            width, height, entries)
            data = (KINDS.get(kind, "PRACTICE_CPU"), offset, logical, stored,
                    ref["sha256"], width, height, entries)
            fail_if(index in resources and resources[index] != data, f"incompatible alias {index}")
            resources[index] = data
            if not leader:
                group_resources.add(index)
        roles = {r["kind"]: r for r in refs if r["kind"] not in ("surface", "motion")}
        fail_if(len(row["surfaces"]) > 6 or not 0 < row["nodes"] <= 4
                or roles["skeleton"]["logical"] != row["nodes"] * 44
                or roles["material"]["logical"] % 48 or roles["skin"]["logical"] != row["vertices"] * 20
                or any(draw["weighted"] for draw in row["draws"]),
                f"unsupported prepared model shape {slot}")
        skin = roles["skin"]
        skeleton = roles["skeleton"]
        node_bytes = archive[skeleton["offset"]:skeleton["offset"] + skeleton["logical"]]
        joints = {joint for _, _, joint, *_ in struct.iter_unpack("<iHH3f3i3f", node_bytes) if joint}
        material_count = roles["material"]["logical"] // 48
        # The board's expanded sample table also serves its leader pair.
        # Map Edit binds only the non-leader prefix.
        fail_if(row["vertices"] > 2048, f"board sample workspace exceeded at slot {slot}")
        fail_if(not leader and (material_count > 8 or max(joints, default=0) >= 16),
                f"editor workspace exceeded at slot {slot}")
        for material, influence_count, joint, weight, *_ in struct.iter_unpack(
                "<4H6h", archive[skin["offset"]:skin["offset"] + skin["logical"]]):
            fail_if(material >= material_count or influence_count != 1 or joint not in joints or weight != 4096,
                    f"invalid rigid skin binding at slot {slot}")
        for motion in motions.values():
            fail_if(motion["nodes"] != row["nodes"] or not 0 < motion["frames"] <= 65535
                    or motion["channels"] not in (2, 3) or not 0 <= motion["index"] < 8,
                    f"unsupported prepared motion at slot {slot}")
        models.append((row, refs, motions, roles))

    # The largest cache is opened first so its disk/decode overlap happens
    # before the smaller resident sets are allocated.
    order = sorted(resources, key=lambda index: (index not in group_resources,
                                                  resources[index][0] != "PRACTICE_CACHE",
                                                  -resources[index][2], index))
    index_of = {index: i for i, index in enumerate(order)}
    fail_if(len(order) >= 255, "practice resource index overflow")
    pair = ", ".join(map(str, leader_numbers or (65535, 65535)))
    vertex, polygon = (index_of[index] for index in shared_leader_geometry) if shared_leader_geometry else (0, 0)
    lines = [f"static const uint32_t practice_package_bytes = {len(archive)}u;",
             f"enum {{ PRACTICE_STAGE_MEMBER_COUNT = {len(group_resources)}, PRACTICE_STAGE_MODEL_COUNT = {len(models) - len(leader_numbers)} }};",
             f"static const uint16_t practice_leader_numbers[2] = {{{pair}}};",
             f"enum {{ PRACTICE_LEADER_VERTEX = {vertex}, PRACTICE_LEADER_POLYGON = {polygon} }};",
             "static const practice_member_plan_t practice_members[] = {"]
    for index in order:
        kind, offset, logical, stored, hash_hex, width, height, entries = resources[index]
        digest = ", ".join(f"0x{b:02x}" for b in bytes.fromhex(hash_hex))
        lines.append(f"    {{{{{offset}, {logical}, {stored}, {{{digest}}}}}, "
                     f"{width}, {height}, {entries}, {kind}}},")
    lines.extend(["};", "static const practice_model_plan_t practice_models[] = {"])
    for row, refs, motion, roles in models:
        cache = index_of[roles["field-cache"]["ordinal"]] if "field-cache" in roles else 0
        skin, material, skeleton = (index_of[roles[key]["ordinal"]] for key in ("skin", "material", "skeleton"))
        surface = sorted((r["source_texture"], index_of[r["ordinal"]])
                         for r in refs if r["kind"] == "surface")
        fail_if(len({x for x, _ in surface}) != len(surface), "duplicate texture identifier")
        clips = [f"[{r['motion']}] = {{{index_of[r['ordinal']]}, {motion[r['motion']]['channels']}, {r['frames']}}}"
                 for r in refs if r["kind"] == "motion"]
        lines.extend(["    {", f"        .slot = {row['slot']}, .nodes = {row['nodes']},",
                      f"        .cache = {cache}, .skin = {skin}, .material = {material}, .skeleton = {skeleton},",
                      f"        .translation_factor = {float(row['translation_factor']).hex()}f,",
                      f"        .surface_count = {len(surface)},",
                      "        .surfaces = {" + ", ".join(f"{{{i}, {a}}}" for i, a in surface) + "},"])
        if clips:
            lines.append("        .motion = {" + ", ".join(clips) + "},")
        lines.append("    },")
    return "\n".join(lines + ["};", ""])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("plan", "catalogue", "archive", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--leaders", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(args.plan, args.catalogue, args.archive, args.leaders))
