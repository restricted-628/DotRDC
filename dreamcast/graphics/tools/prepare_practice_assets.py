"""Emit the private C binding plan for the verified practice MODEL.AFS."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct


GROUPS = ((0, 0, 0, 5), (6, 38, 74, 10))
KINDS = {"field-cache": "PRACTICE_CACHE", "surface": "PRACTICE_SURFACE"}


def fail_if(condition, message):
    if condition:
        raise ValueError(message)


def generate(plan_path, catalogue_path, archive_path):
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
    for group, (kind, ordinal, first, capacity) in zip(plan["groups"], GROUPS, strict=True):
        fail_if((group["group"], group["set"], group["source_ordinal"], len(group["models"])) !=
                (kind, 0, ordinal, capacity), "unexpected practice group")
        for part, model in enumerate(group["models"]):
            slot = first + part
            row = catalogue[ordinal, part]
            fail_if(model["slot"] != slot or model["source_subindex"] != part or row["slot"] != slot
                    or any(model[k] != row[k] for k in ("source_sha256", "rh0_sha256", "nodes")),
                    f"invalid practice slot {slot}")
            motions = {m["index"]: m for m in row["motions"]}
            expected = [("field-cache", row["pcc1"], {})]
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
                data = (KINDS.get(kind, "PRACTICE_CPU"), offset, logical, stored,
                        ref["sha256"], width, height, entries)
                fail_if(index in resources and resources[index] != data, f"incompatible alias {index}")
                resources[index] = data
            fail_if(len(row["surfaces"]) > 6 or not 0 < row["nodes"] <= 255
                    or refs[3]["logical"] != row["nodes"] * 44,
                    f"unsupported prepared model shape {slot}")
            models.append((row, refs, motions))

    # The largest cache is opened first so its disk/decode overlap happens
    # before the smaller resident sets are allocated.
    order = sorted(resources, key=lambda index: (resources[index][0] != "PRACTICE_CACHE",
                                                  -resources[index][2], index))
    index_of = {index: i for i, index in enumerate(order)}
    fail_if(len(order) >= 255, "practice resource index overflow")
    lines = [f"static const uint32_t practice_package_bytes = {len(archive)}u;",
             "static const practice_member_plan_t practice_members[] = {"]
    for index in order:
        kind, offset, logical, stored, hash_hex, width, height, entries = resources[index]
        digest = ", ".join(f"0x{b:02x}" for b in bytes.fromhex(hash_hex))
        lines.append(f"    {{{{{offset}, {logical}, {stored}, {{{digest}}}}}, "
                     f"{width}, {height}, {entries}, {kind}}},")
    lines.extend(["};", "static const practice_model_plan_t practice_models[] = {"])
    for row, refs, motion in models:
        cache, skin, material, skeleton = (index_of[r["ordinal"]] for r in refs[:4])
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
    args = parser.parse_args()
    args.output.write_text(generate(args.plan, args.catalogue, args.archive))
