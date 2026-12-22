"""Extend frozen Practice plans with starters and verified opposing leaders."""
import argparse
from hashlib import file_digest, sha256
from pathlib import Path
import struct

from cook_practice import ELF, MONSTER, convert
from cook_practice_actor_plan import BODY, animation_lines, animation_plan, extent_lines, plan_lines
from cook_practice_palette import cook
import cook_actor_atlas
from monster_inventory import Iso, digest, extent, image_reader
from prepare_field_bounds import node_spheres, sphere_initializer
from storage.tools.bind_afs_recipes import EXTENT

BASE = "ec7634beeb9ab85a25c1c3ae9e869a9d63d0e641595489e35126baad8a47d4bb"
ARCHIVE = "ef9f5bd6b840f8a633473e4b157d7217762b089e0e010d22162d80b96a28235c"
# Physical ordinals, NOT XAX card numbers.
STARTERS = (34, 86, 95, 132, 136, 152, 223, 266, 291, 365, 392, 458, 510, 539, 612, 622, 670)
# Keep these after the starters so no
# extent referenced by a previously cooked palette or atlas is renumbered.
OPPONENTS = (61, 75, 80, 190, 210, 300, 352, 382, 397, 434, 476, 505, 633, 647,
             108, 272, 394, 682)


class References:
    @staticmethod
    def put(data):
        return dict(sha256=digest(data), bytes=len(data), data=data)


def members(package):
    with package.open("rb") as stream:
        if file_digest(stream, "sha256").hexdigest() != ARCHIVE:
            raise ValueError("unexpected MONSTER.AFS")
        stream.seek(0)
        _, count = struct.unpack("<4sI", stream.read(8))
        directory = stream.read(8*count)
        for start, size in struct.iter_unpack("<II", directory):
            stream.seek(start)
            yield (digest(stream.read(size)), size), start


def source_slots(disc, starters=STARTERS):
    with disc.open("rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        lba, total = iso.find("DATA/MONSTER.MRG")
        if digest(elf) != ELF or total != 683 << 20:
            raise ValueError("unexpected original disc")
        cards = struct.unpack("<854H", image_reader(elf)(0x2cd8a0, 1708))
        checksum, slots = sha256(), {}
        for i in range(683):
            data = iso.read(lba + 512*i, 1 << 20)
            checksum.update(data)
            if i in starters:
                if cards.count(i) != 1:
                    raise ValueError(f"ambiguous actor {i}")
                slots[i] = cards.index(i), data
        if checksum.hexdigest() != MONSTER:
            raise ValueError("unexpected monster source")
        return slots


def generate(disc, package, base, output, hud):
    original = base.read_bytes()
    if digest(original) != BASE or output.resolve() == base.resolve():
        raise ValueError("expected separate output and unchanged Practice plan")
    text = original.decode()
    before, ranges = text.split("static const dotr_model_extent_t dotr_actor_extents[] = {")
    ranges, rest = ranges.split("\n};", 1)
    plans, end = rest.rsplit("\n};", 1)
    existing = list(EXTENT.finditer(ranges))
    indices = {(bytes(int(b, 16) for b in m[4].split(",")).hex(), int(m[2])): i
               for i, m in enumerate(existing)}
    catalog = dict(members(package))
    added, actors, bounds = [], [], []
    pairs = []
    atlases = {}

    def record(ref):
        key = ref["sha256"], ref["bytes"]
        if key not in indices:
            offset = catalog[key]
            indices[key] = len(existing) + len(added)
            added.append((offset, key[1], (key[1]+2047) & ~2047, key[0]))
        return indices[key]

    slots = source_slots(disc, STARTERS + OPPONENTS)
    for physical in STARTERS + OPPONENTS:
        card, data = slots.pop(physical)
        model = convert(data, References())
        h = struct.unpack_from("<28I", data)
        spheres = node_spheres(extent(data, h[4], h[5]))
        streams = model["streams"]
        blend = sum(d["corners"] for d in model["draws"] if d.get("blend_enabled", d["section"] == 4))
        joints = {r[2] for r in struct.iter_unpack("<iHH3f3i3f", streams["skeleton"]["data"])}
        if (not 2 <= len(spheres) == model["nodes"] <= 188 or spheres[0][3] <= 0
                or len(joints | {0}) > 162
                or model["vertices"] > 7040 or streams["material"]["bytes"] not in (48, 96, 144, 192, 336, 480)
                or model["inherited_blend"] or model["composition"]
                or blend != {95:80,152:37,539:382,612:318,670:1582,682:806}.get(physical,0)):
            raise ValueError(f"unsupported geometry: {physical}")
        body = [record(streams[k]) for k in BODY] + ["DOTR_ACTOR_NO_EXTENT"]
        clips = {c["index"]: (record(c["payload"]), c["frames"], c["channels"])
                 for c in model["motions"]}
        expected = set(range(7)) if physical == 397 else {0, 2, 4, 5, 6}
        if set(clips) != expected or len(clips) != len(model["motions"]):
            raise ValueError(f"unsupported motions: {physical}")
        row = dict(kind=4, xax=card, physical_id=physical, node_count=len(spheres), bounds={})
        surfaces, animation = [], None
        for i, surface in enumerate(model["surfaces"]):
            layout = surface["layout"]
            width, height = layout["width"], layout["height"]
            if (physical, i) == (670, 8):
                sheet = cook_actor_atlas.bake(physical, model, surface)
                atlases["670_sheet"] = (i, sheet)
                row["second_atlas"] = True
                surfaces.append((record(surface["payload"]), width, height))
                continue
            cutout = (physical,i) in ((365,3),(612,8))
            if physical == 365 and cutout and (card != 761 or (width, height) != (128, 64) or
                    surface["payload"]["sha256"] != "b6c6506b41b01f3f64dcdd668567229ea09ef14312760f091c89395dec0889a0" or
                    streams["polygon"]["sha256"] != "ad0893ca7cdb79b7cef5b8c64c11ffe51e06823eef54525cd991eba94fe0a117"):
                raise ValueError("unexpected cutout plan")
            if (i >= 11 or surface["texture"] != i or surface["opaque"] != (not cutout)
                    or layout["format"] != "twiddled-argb1555"
                    or width*height*2 != surface["payload"]["bytes"]):
                raise ValueError(f"unsupported surface: {physical}/{i}")
            ordinal = record(surface["payload"])
            surfaces.append((ordinal, width, height))
            if surface["motion"]:
                if physical == 682 and i in (1, 2):
                    tag = "682_sheet" if i == 1 else "682_other"
                    atlases[tag] = (i, cook_actor_atlas.bake(physical, model, surface))
                    row["second_atlas" if i == 1 else "third_atlas"] = True
                    continue
                if physical in (510, 622) and animation is None:
                    animation = cook_actor_atlas.bake(physical, model, surface)
                    atlases[physical] = (i, animation)
                    continue
                if animation or physical not in (95, 152, 272, 291, 392, 394, 539, 612, 670, 682):
                    raise ValueError(f"unsupported texture motion: {physical}/{i}")
                animation = animation_plan(lambda ref: ref["data"], row, surface, disc)
                primary = surface["payload"]["data"]
                alternate = bytearray(primary)
                for dst, src, size in animation[3]:
                    alternate[dst:dst+size] = primary[src:src+size]
                if alternate == primary:
                    raise ValueError(f"empty alternate: {physical}/{i}")
                pairs.append((ordinal, bytes(primary) + alternate))
        bounds.extend(["static const struct {", "    float translation_factor;",
                       f"    dotr_model_node_sphere_t spheres[{len(spheres)}];",
                       f"}} dotr_lesson1_bounds_{physical} = {{",
                       f"    .translation_factor = {model['translation_factor'].hex()}f,",
                       "    .spheres = {"])
        bounds.extend(f"        {sphere_initializer(s)}," for s in spheres)
        bounds.extend(["    },", "};"])
        actors.append((row, body, clips, surfaces, animation))
    if len(pairs) != 10 or len(atlases) != 5:
        raise ValueError("missing duel actor animation")
    cook(base, package, hud, output.parent, extra_pairs=pairs,
         atlases=[atlas for _, atlas in atlases.values()])
    for tag, (index, atlas) in atlases.items():
        bounds.extend(cook_actor_atlas.declarations(tag, index, atlas))
    simple = [a for a in actors if a[0]["physical_id"] not in atlases]
    output.write_text("\n".join([before.rstrip(), f"#define DOTR_STARTER_ACTORS {len(STARTERS)}",
                                 f"#define DOTR_OPPONENT_ACTORS {len(OPPONENTS)}",
                                 *bounds, *animation_lines(simple, include_runs=False),
                                 "static const dotr_model_extent_t dotr_actor_extents[] = {" + ranges,
                                 *extent_lines(added), "};" + plans, *plan_lines(actors), "};" + end]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("disc", "package", "base", "output"):
        parser.add_argument(key, type=Path)
    parser.add_argument("--hud", type=Path, required=True)
    generate(**vars(parser.parse_args()))
