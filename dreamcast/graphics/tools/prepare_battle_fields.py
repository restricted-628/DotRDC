"""Bind battle groups 1/2 and optionally campaign sets 3/0 and 3/2 to Compact MODEL.AFS."""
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


def arena_skin_runs(skin, skeleton, count):
    """Keep authored vertex order, including disjoint spans of a moving joint."""
    joints = {r[2] for r in struct.iter_unpack("<iHH3f3i3f", skeleton)}
    if not 0 < count <= 7860 or len(skin) != 20 * count:
        raise ValueError("unexpected arena skin extent")
    runs = []
    previous = None
    for i, (_, n, joint, weight) in enumerate(struct.iter_unpack("<4H12x", skin)):
        if n != 1 or weight != 4096 or not joint or joint not in joints:
            raise ValueError("invalid arena joint or weight")
        if joint != previous:
            # A Compact rigid row occupies five 32-bit words.
            runs.append([5 * i, i, 0])
            previous = joint
        runs[-1][2] += 1
    return runs


def arena_run_tables(schedules):
    rows, ranges = [], []
    for runs in schedules:
        ranges.append(array([len(rows), len(runs)]))
        rows.extend(map(array, runs))
    return ("static const retained_skin_run_t arena_runs[] = {\n    " +
            ",\n    ".join(rows) + "\n};\n" +
            "static const struct { uint16_t first, count; } arena_spans[] = {\n    " +
            ",\n    ".join(ranges) + "\n};\n")


def clusters(rows, faces):
    """Partition by the support of each vertex, retaining original strip order."""
    xyz = [row[-3:] for row in rows]
    near = [{i} for i in range(len(rows))]
    for face in faces:
        for v in face:
            near[v].update(face)

    def bounds(points):
        axes = list(zip(*points))
        return tuple(reduce(a) for reduce in (min, max) for a in axes)
    boxes = [bounds(xyz[j] for j in neighbors) for neighbors in near]
    groups, ids = [], [0] * len(rows)

    def visit(indices):
        box = bounds(corner for i in indices for corner in (boxes[i][:3], boxes[i][3:]))
        if len(indices) <= 64:
            for i in indices:
                ids[i] = len(groups)
            groups.append(box)
            return
        axis = max(range(3), key=lambda i: box[i+3] - box[i])
        indices.sort(key=lambda i: boxes[i][axis] + boxes[i][axis+3])
        mid = len(indices) // 2
        visit(indices[:mid])
        visit(indices[mid:])
    visit(list(range(len(rows))))
    return groups, ids


def arena_surface_tables(skins, supports):
    """Precompute independent position and lighting matches for rigid surfaces."""
    lines, entries = [], []
    for (stage, slot), skin in sorted(skins.items()):
        rows = list(struct.iter_unpack("<4H6h", skin))
        if not 0 < len(rows) <= 65535 or any(
                r[1] != 1 or r[2] != rows[0][2] or r[3] != 4096 for r in rows):
            raise ValueError(f"expected a single rigid joint for arena slot {slot}")
        axes = list(zip(*rows))[-3:]
        bounds = [fn(axis) for fn in (min, max) for axis in axes]

        def distances(name, bits, key):
            seen, offsets = {}, []
            for i, row in enumerate(rows):
                value = key(row)
                delta = i - seen.get(value, i)
                offsets.append(delta if delta < (1 << bits) else 0)
                seen[value] = i
            if sum(bool(v) for v in offsets) * 5 < len(rows):
                return "NULL"
            symbol = f"arena_{name}_{stage + 1}_{slot}"
            lines.append(f"static const uint{bits}_t {symbol}[] = {{")
            for i in range(0, len(rows), 32):
                lines.append("    " + ", ".join(map(str, offsets[i:i+32])) + ",")
            lines.append("};")
            return symbol

        shade = distances("shade", 8, lambda r: (r[0], *r[4:7]))
        # Row zero uses FIPR. Keep it separate from FTRV even at shared seams.
        position = distances("position", 16, lambda r: None if r is rows[0] else r[-3:])
        groups = "NULL"
        if (stage, slot) in supports:
            boxes, ids = supports[stage, slot]
            if len(boxes) > 128 or len(ids) != len(rows):
                raise ValueError("invalid arena cluster table")
            groups = f"arena_groups_{stage+1}_{slot}"
            lines.append(f"static const int16_t {groups}_boxes[][6] = {{")
            lines.extend(f"    {array(box)}," for box in boxes)
            lines.append("};")
            lines.append(f"static const uint8_t {groups}_ids[] = {{")
            for i in range(0, len(ids), 32):
                lines.append("    " + ", ".join(map(str, ids[i:i+32])) + ",")
            lines.append("};")
            lines.append(f"static const dotr_surface_groups_t {groups} = {{ "
                         f"{position}, {groups}_boxes, {groups}_ids, {len(boxes)} }};")
            groups = "&" + groups
        elif position != "NULL":
            name = f"arena_positions_{stage+1}_{slot}"
            lines.append(f"static const dotr_surface_groups_t {name} = {{ .position_back = {position} }};")
            groups = "&" + name
        # Only the ring is shared. The sea mask and moving waves have dedicated passes.
        for field in range(10) if stage == -1 else (stage,):
            entries.append(f"    [{field}][{slot}] = {{ {len(rows)}, {array(bounds)}, {shade}, {groups} }},")
    return "\n".join(lines + ["static const dotr_scene_surface_t arena_surfaces[10][20] = {",
                              *entries, "};", ""])


def generate(disc, package, output, campaign_map=False, strip_converter=None):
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
    map_models, stones = [], []
    if campaign_map:
        base, = struct.unpack("<H", read(0x292ba4+8*3, 2))
        stone_numbers = struct.unpack("<40h", read(0x2cebbc+0xfc, 80))
        map_numbers = struct.unpack("<40h", read(0x2cebbc+0xfc+80*2, 80))
        if (base+2 != 35 or limits[7] != 999 or
                stone_numbers != (*range(10), *((999,)*30)) or
                map_numbers != (*range(200, 232), *((999,)*8))):
            raise ValueError("unexpected campaign map bookings")
    indexed = {}
    if strip_converter:
        from arena_strips import optimize
        strips = output.parent / "arena-strips"
        strips.mkdir()
        joined = 0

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
        if pal:
            offset, _ = members[payload["sha256"]]
            indexed[len(images)] = (extent(afs, offset, n), struct.unpack_from("<256I", afs, offset+n))
        images[key] = len(images), [w, h, entries, first, bands, palette, (n+2047)&~2047]
        return images[key][0]

    skins, schedules, supports = {}, [], {}
    with TemporaryDirectory() as tmp:
        pool = Payloads(Path(tmp))
        for ordinal, i, slot, _, data in original_members(read, source):
            is_map = campaign_map and ordinal in (33, 35)
            stone = ordinal == 33
            if not is_map and not 22 <= ordinal <= 32:
                continue
            group = stones if stone else map_models if is_map else groups[ordinal-22]
            number = stone_numbers[i] if stone else map_numbers[i] if is_map else numbers[ordinal-22][i]
            if number >= (limits[7] if is_map else limits[2] if ordinal == 22 else limits[3]):
                if (ordinal, slot) != (26, 19):
                    raise ValueError("unexpected ignored body")
                continue
            m = convert(data, pool)
            if m["vertices"] > 7860:
                raise ValueError(f"battle projection workspace exceeded at slot {slot}")
            expected = 34+i if is_map else 7 if ordinal == 22 else 8+i
            if (slot != expected or i != len(group) or slot >= (66 if is_map else 20) or
                    m["composition"] or m["inherited_blend"] or any(d["weighted"] for d in m["draws"])):
                raise ValueError("invalid stage topology")
            body = data[:m["rh0_bytes"]]
            skeleton = Skeleton(body)
            bounds = node_spheres(extent(body, *skeleton.header[4:6]))
            if len(bounds) != m["nodes"] or not bounds[0][3] > 0:
                raise ValueError("invalid battle bounds")
            ids = [body_id(m["streams"][k]) for k in ("vertex","polygon","skin","material","skeleton")]
            if not is_map:
                skin, nodes = [(pool.path / m["streams"][k]["sha256"]).read_bytes()
                               for k in ("skin", "skeleton")]
                schedules.append(arena_skin_runs(skin, nodes, m["vertices"]))
                # Keep triangles crossing the camera in homogeneous space until
                # clipping. Animated multi-joint pieces use the span schedule.
                stage = ordinal - 23
                if len(schedules[-1]) == 1 and (stage != 4 or slot in (8, 9, 10, 15, 16)):
                    skins[stage, slot] = skin
                    if m["vertices"] >= 512:
                        from arena_strips import records, triangles
                        # Re-stripification preserves the oriented triangles. Include
                        # every incident face, even across draw and material seams.
                        poly = (pool.path / m["streams"]["polygon"]["sha256"]).read_bytes()
                        faces = triangles(strip for _, strip, _ in records(m, poly))
                        indices = ([struct.unpack_from("<H", v)[0] for v in face] for face in faces)
                        supports[stage, slot] = clusters(list(struct.iter_unpack("<4H6h", skin)), indices)
            if strip_converter and not is_map:
                # Keep the original extent as the key until the AFS binder
                # has checked every consumer for aliases.
                vertex, polygon = [(pool.path / m["streams"][k]["sha256"]).read_bytes()
                                   for k in ("vertex", "polygon")]
                packed, saved = optimize(strip_converter, m, vertex, polygon)
                if packed != polygon:
                    target = strips / digest(polygon)
                    if target.exists() and target.read_bytes() != packed:
                        raise ValueError("shared arena polygon has conflicting layouts")
                    target.write_bytes(packed)
                    m["strips"] -= saved
                    joined += saved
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
            if stone and (len(bounds), frames) != {37:(2,501), 38:(1,100)}.get(slot, (1,0)):
                raise ValueError("unexpected late stone motion")
            if ordinal == 35 and frames != {40:301, 41:601}.get(slot, 0):
                raise ValueError("unexpected campaign map motion")
            if (not textures and not (is_map and slot == 65)) or len(textures) > 14 or any(
                    t["texture"] != j for j,t in enumerate(m["surfaces"])):
                raise ValueError("unexpected sampler table")
            group.append(textures)
            plans.append(array([array(ids), array(textures or [0]), len(textures), len(spheres),
                                len(bounds), channels, frames, m["strips"], number, skeleton.factor.hex()+"f"]))
            spheres.extend(bounds)
    if (len(groups[0]) != 1 or not all(groups) or len(plans)-len(map_models)-len(stones) != 75 or
            len(stones) != (10 if campaign_map else 0) or
            len(map_models) != (32 if campaign_map else 0) or len(images) > 255):
        raise ValueError("incomplete stage catalogue")
    # Leave banks 0/1 with the board actors. Re-index the two smallest
    # images of each three-bank stage without changing any ARGB words.
    pack, extra, replaced = bytearray(), [], set()

    def append(data):
        offset = len(pack)
        stored = (len(data)+2047) & ~2047
        if not 0 < stored <= 32768:
            raise ValueError("invalid arena texture band")
        pack.extend(data)
        pack.extend(bytes(stored-len(data)))
        sha = array(f"0x{x:02x}" for x in bytes.fromhex(digest(data)))
        extra.append(array([offset, len(data), stored, sha]))
        return len(ranges)+len(extra)-1

    stages = []
    records = [row for _,row in images.values()]
    for stage, group in enumerate(groups[1:]):
        if any(n != 999 for n in numbers[stage+1][len(group):]):
            raise ValueError("missing battle model")
        used = {i for model in groups[0]+group for i in model}
        if replaced & used:
            raise ValueError("unexpected sharing across battle groups")
        ids = sorted(used & indexed.keys(), key=lambda i: (len(indexed[i][0]), i))
        if len(ids) == 3:
            pair = ids[:2]
            colors = {}
            for i in pair:
                pixels, palette = indexed[i]
                for p in pixels:
                    colors.setdefault(palette[p], len(colors))
            if len(colors) > 256:
                raise ValueError("lossless battle bank merge overflow")
            words = list(colors) + [0]*(256-len(colors))
            shared = append(struct.pack("<256I", *words))
            for i in pair:
                pixels, palette = indexed[i]
                data = bytes(colors[palette[p]] for p in pixels)
                if any(words[b] != palette[a] for a, b in zip(pixels, data)):
                    raise ValueError("battle texture remap changed a sample")
                if records[i][4] != 1 or records[i][6] != len(data):
                    raise ValueError("unexpected battle remap size")
                records[i][3], records[i][5] = append(data), shared
            replaced.update(pair)
        palettes = len({records[i][5] for i in ids})
        if palettes > 2:
            raise ValueError("battle palette budget exceeded")
        stages.append(array([sum(map(len, groups[:stage+1])), len(group), palettes]))
        print(stage, len(group)+1, "models,", len(used), "images,", palettes, "PAL8,",
              sum(records[i][6] for i in used), "VRAM bytes including sector tails")
    if len(pack) != 45056 or len(replaced) != 4:
        raise ValueError("unexpected battle palette pack")
    if campaign_map:
        # Slot 40's two alpha masks have the same 16 colors at different
        # indices. Keep the first in MODEL.AFS and re-index only the second
        # so both fit bank 3 alongside the map HUD. No run-time conversion.
        stone_ids = {i for model in stones for i in model}
        masks = stone_ids & indexed.keys()
        if (len(masks) != 2 or masks != set(stones[6]) or stone_ids & replaced or
                any(masks.intersection(m) for m in map_models + sum(groups, []))):
            raise ValueError("unexpected late stone palette ownership")
        first, second = stones[6]
        colors = {word:i for i,word in enumerate(indexed[first][1])}
        pixels, palette = indexed[second]
        remapped = bytes(colors[palette[p]] for p in pixels)
        if len(remapped) != 65536 or any(indexed[first][1][q] != palette[p]
                                         for p,q in zip(pixels, remapped)):
            raise ValueError("late shadow remap changed a sample")
        records[second][3] = append(remapped[:32768])
        append(remapped[32768:])
        records[second][5] = records[first][5]
    if strip_converter:
        print("Arena strips removed:", joined, "packed members:", len(list(strips.iterdir())))
    target = output.parent / "files/UI/BATPAL.PVR"
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(pack)
    # Loose PVR offsets do not go through the MODEL.AFS ordinal translator.
    (output.parent/"battle_palette.inc").write_text("".join("    "+r+",\n" for r in extra))
    tables = [("battle_image_t images", [array(row) for row in records]),
              ("dotr_model_node_sphere_t spheres", [sphere_initializer(s) for s in spheres]),
              ("battle_plan_t plans", plans), ("battle_group_t stages", stages)]
    lines = [f"enum {{ BATTLE_BYTES = {len(afs)}, BATTLE_PACK_BYTES = {len(pack)},",
             f"       BATTLE_PACK_FIRST = {len(ranges)} }};",
             "static const dotr_model_extent_t ranges[] = {", *("    "+r+"," for r in ranges),
             "#include <battle_palette.inc>", "};"]
    for declaration, rows in tables:
        lines += ["static const "+declaration+"[] = {", *("    "+r+"," for r in rows), "};"]
    if campaign_map:
        used = {i for model in map_models for i in model}
        if used & replaced or len(used & indexed.keys()) != 1:
            raise ValueError("unexpected campaign palette ownership")
        print("map:", len(map_models), "models,", len(used), "images, 1 PAL8,",
              sum(records[i][6] for i in used), "VRAM bytes including sector tails")
        print("late stones:", len(stones), "models,", len(stone_ids), "images, 1 PAL8,",
              sum(records[i][6] for i in stone_ids), "VRAM bytes including sector tails")
        lines.extend(["#define DOTR_STONE_PLAN_FIRST 75", "#define DOTR_MAP_PLAN_FIRST 85"])
    (output.parent / "battle_surfaces.inc").write_text(
        arena_surface_tables(skins, supports) + arena_run_tables(schedules))
    output.write_text("\n".join(lines)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ("disc", "package", "output"):
        p.add_argument(arg, type=Path)
    p.add_argument("--campaign-map", action="store_true")
    p.add_argument("--strip-converter", type=Path, help="SDK pvr-model-convert; bind with arena_strips enabled")
    a = p.parse_args()
    generate(a.disc, a.package, a.output, a.campaign_map, a.strip_converter)
