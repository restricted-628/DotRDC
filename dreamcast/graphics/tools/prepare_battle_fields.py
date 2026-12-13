"""Authenticate battle groups 1/2 and map them onto unchanged Compact MODEL.AFS."""
import argparse
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from complete_scene_models import original_members
from cook_practice import ELF, MODEL, Payloads, Skeleton, convert
from monster_inventory import Iso, digest, extent, image_reader
from prepare_field_bounds import node_spheres, sphere_initializer
from prepare_viewer_room import ARCHIVE


def array(values):
    return "{ " + ", ".join(map(str, values)) + " }"


def generate(disc, package, output):
    with disc.open("rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        source = iso.read(*iso.find("DATA/MODEL.MRG"))
    afs = package.read_bytes()
    if digest(elf) != ELF or digest(source) != MODEL or digest(afs) != ARCHIVE:
        raise ValueError("unexpected source or cooked battle catalogue")
    read = image_reader(elf)
    if [struct.unpack("<H", read(0x292ba4+8*i, 2))[0] for i in (1, 2)] != [22, 23]:
        raise ValueError("unexpected battle groups")
    # Apply SzModel_LoadMerge's preset numbers and LoadMergeCB's ignore test.
    numbers = [struct.unpack("<h", read(0x2cebc6, 2)),
               *struct.iter_unpack("<12h", read(0x2cebc8, 240))]
    limits = struct.unpack("<9H", read(0x2cf910, 18))
    if limits[2:4] != (99, 999):
        raise ValueError("unexpected battle ignore thresholds")
    count, = struct.unpack_from("<I", afs, 4)
    members = {}
    for start, size in struct.iter_unpack("<II", afs[8:8+8*count]):
        members.setdefault(digest(extent(afs, start, size)), (start, size))

    ranges, bodies, images, plans, spheres = [], {}, {}, [], []
    groups = [[] for _ in range(11)]

    def bind(desc, start=0, length=None):
        base, total = members[desc["sha256"]]
        size = total if length is None else length
        off = base + start
        stored = (size + 2047) & ~2047
        if (desc["bytes"] != total or off % 2048 or start+size > total or
                any(afs[off+size:off+stored])):
            raise ValueError("unaligned or nonzero-padded battle member")
        sha = bytes.fromhex(digest(extent(afs, off, size)))
        ranges.append(array([off, size, stored, array(f"0x{x:02x}" for x in sha)]))
        return len(ranges)-1

    def body_id(desc):
        key = desc["sha256"]
        if key not in bodies:
            bodies[key] = bind(desc)
        return bodies[key]

    def image_id(tex):
        layout, payload = tex["layout"], tex["payload"]
        w, h = layout["width"], layout["height"]
        fmt = layout["format"]
        key = payload["sha256"], w, h, fmt
        if key in images:
            return images[key][0]
        if tex["motion"] or fmt not in ("twiddled-argb1555", "vq-argb1555", "pal8-argb8888"):
            raise ValueError("unsupported battle texture")
        entries = layout.get("codebook_entries", 0)
        pal = fmt == "pal8-argb8888"
        n = w*h if pal else w*h//4+entries*8 if entries else w*h*2
        if n % 32 or n + 1024*pal != payload["bytes"] or (pal and n % 2048):
            raise ValueError("bad battle texture extent")
        first = len(ranges)
        for start in range(0, n, 32768):
            bind(payload, start, min(32768, n-start))
        bands = len(ranges)-first
        palette = bind(payload, n, 1024) if pal else 65535
        images[key] = len(images), [w, h, entries, first, bands, palette, (n+2047)&~2047]
        return images[key][0]

    with TemporaryDirectory() as tmp:
        pool = Payloads(Path(tmp))
        for ordinal, i, slot, _, data in original_members(read, source):
            if not 22 <= ordinal <= 32:
                continue
            group = groups[ordinal-22]
            number = numbers[ordinal-22][i]
            if number >= (limits[2] if ordinal == 22 else limits[3]):
                if (ordinal, slot) != (26, 19):
                    raise ValueError("unexpected ignored body")
                continue
            m = convert(data, pool)
            if (slot != (7 if ordinal == 22 else 8+i) or i != len(group) or slot >= 20 or
                    m["composition"] or m["inherited_blend"] or any(d["weighted"] for d in m["draws"])):
                raise ValueError("invalid stage topology")
            body = data[:m["rh0_bytes"]]
            skeleton = Skeleton(body)
            bounds = node_spheres(extent(body, *skeleton.header[4:6]))
            if len(bounds) != m["nodes"] or not bounds[0][3] > 0:
                raise ValueError("invalid battle bounds")
            ids = [body_id(m["streams"][k]) for k in ("vertex","polygon","skin","material","skeleton")]
            channels = frames = 0
            if m["motions"]:
                clip, = m["motions"]
                channels, frames = clip["channels"], clip["frames"]
                if clip["index"] or channels not in (2, 3) or not 0 < frames <= 65535:
                    raise ValueError("invalid battle clip")
                ids.append(body_id(clip["payload"]))
            else:
                ids.append(65535)
            textures = [image_id(t) for t in m["surfaces"]]
            if not 1 <= len(textures) <= 14 or any(t["texture"] != j for j,t in enumerate(m["surfaces"])):
                raise ValueError("unexpected sampler table")
            group.append(textures)
            plans.append(array([array(ids), array(textures), len(textures), len(spheres),
                                len(bounds), channels, frames, m["strips"], number, skeleton.factor.hex()+"f"]))
            spheres.extend(bounds)
    if len(groups[0]) != 1 or not all(groups) or len(plans) != 75 or len(images) > 255:
        raise ValueError("incomplete stage catalogue")
    tables = [("dotr_model_extent_t ranges", ranges),
              ("battle_image_t images", [array(row) for _,row in images.values()]),
              ("dotr_model_node_sphere_t spheres", [sphere_initializer(s) for s in spheres]),
              ("battle_plan_t plans", plans)]
    stages = []
    records = [row for _,row in images.values()]
    for stage, group in enumerate(groups[1:]):
        if any(n != 999 for n in numbers[stage+1][len(group):]):
            raise ValueError("missing battle model")
        used = {i for model in groups[0]+group for i in model}
        palettes = sum(records[i][5] != 65535 for i in used)
        if palettes > 3:
            raise ValueError("battle palette budget exceeded")
        stages.append(array([sum(map(len, groups[:stage+1])), len(group), palettes]))
        print(stage, len(group)+1, "models,", len(used), "images,", palettes, "PAL8,",
              sum(records[i][6] for i in used), "VRAM bytes including sector tails")
    tables.append(("battle_group_t stages", stages))
    lines = [f"enum {{ BATTLE_BYTES = {len(afs)} }};"]
    for declaration, rows in tables:
        lines += ["static const "+declaration+"[] = {", *("    "+r+"," for r in rows), "};"]
    output.write_text("\n".join(lines)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ("disc", "package", "output"):
        p.add_argument(arg, type=Path)
    a = p.parse_args()
    generate(a.disc, a.package, a.output)
