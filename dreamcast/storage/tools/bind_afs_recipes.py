"""Translate verified legacy cooker outputs into ordinal/slice recipes.

Never edit the frozen input headers. Match the complete extent initializer
(including its SHA) and verify the actual bytes before changing its address.
"""
from bisect import bisect_right
from hashlib import sha256
from pathlib import Path
import re
import struct
from storage.tools import cook_stage_camera, field_actor_pages

PLANS = {
    "DATA/MONSTER.AFS": ("practice_actor_plan.inc", "monster_viewer_ranges.inc"),
    "DATA/MODEL.AFS": ("practice_assets_ranges.inc", "campaign_stone_scene.inc"),
    "DATA/CAMSTONE.AFS": ("campaign_stone_textures.inc",),
    "UI/CAMDIAL.AFS": ("campaign_dialogue.inc",),
    "UI/POSTDIAL.AFS": ("campaign_postname.inc",),
    "UI/CAMSTAT.AFS": ("campaign_starter_stats.generated.h",),
}
EXTENT = re.compile(r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*\{\s*"
                    r"((?:0x[0-9a-fA-F]{2}\s*,\s*){31}0x[0-9a-fA-F]{2})\s*,?\s*\}\s*\}")


def stone_shades(stream, source, rows):
    """Cook exact same-joint, same-material normal matches, never colors."""
    bodies = re.findall(r"\{\s*\{\s*\d+,\s*\d+,\s*(\d+),", source.split("body_plans[] = {")[-1])
    if len(bodies) != 8:
        raise ValueError("expected opening slots 34..41")
    lines = ["/* Back-distance to a matching earlier vertex in this draw; zero shades normally. */"]
    tables, boxes = [], []
    for slot, skin in enumerate(bodies, 34):
        # Use original, authenticated offsets before AFS token replacement.
        match = rows[int(skin)][0]
        stream.seek(int(match[1]))
        data = stream.read(int(match[2]))
        xyz = list(struct.iter_unpack('<14x3h', data))
        boxes.append([op(axis) for op in (min, max) for axis in zip(*xyz)])
        last, back = {}, []
        for i, row in enumerate(struct.iter_unpack("<4H6h", data)):
            material, count, joint, weight, nx, ny, nz, *_ = row
            if count != 1 or weight != 4096:
                raise ValueError(f"slot {slot}: expected rigid Compact skin")
            key = (material, joint, nx, ny, nz)
            distance = i - last.get(key, i)
            back.append(distance if distance <= 255 else 0)
            last[key] = i
        # Don't add a lookup to mostly-unique meshes.
        if 3 * (len(back) - back.count(0)) < len(back):
            tables.append("NULL")
            continue
        name = f"stone_shade_{slot}"
        tables.append(name)
        lines.append(f"static const uint8_t {name}[] = {{")
        for i in range(0, len(back), 32):
            lines.append("    " + ",".join(map(str, back[i:i+32])) + ",")
        lines.append("};")
    lines.append("static const int16_t stone_box[][6] = {")
    for box in boxes:
        lines.append("    {" + ",".join(map(str, box)) + "},")
    lines.append("};")
    lines.append("static const uint8_t *const stone_shade_back[] = {" + ", ".join(tables) + "};")
    return "\n".join(lines) + "\n"


def practice_read_order(source, rows):
    """Schedule stage I/O without changing any member or leader references."""
    count = int(re.search(r"PRACTICE_STAGE_MEMBER_COUNT = (\d+)", source)[1])
    # MODEL.AFS is strictly ordered, including after arena repacking. Use the
    # verified ordinal and sector, not the original archive's byte distances.
    def location(i):
        return rows[i][1:]

    kind = re.compile(r"(?:\s*,\s*\d+){3}\s*,\s*PRACTICE_(CACHE|CPU|SURFACE)\s*\}")
    caches, assets = [], []
    for i in range(count):
        member = kind.match(source, rows[i][0].end())
        if not member:
            raise ValueError(f"unknown practice stage member {i}")
        if member[1] == "CACHE":
            caches.append(i)
        else:
            assets.append(i)
    # Decode the two largest wire caches before the other allocations overlap.
    caches.sort(key=lambda i: -int(rows[i][0][2]))
    order = caches[:2] + sorted(caches[2:], key=location) + sorted(assets, key=location)
    return "static const uint8_t practice_stage_order[] = {" + ",".join(map(str, order)) + "};\n"


def actor_cpu_members(plans, catalog):
    """Only whole CPU members are eligible. Pin every other use, including aliases."""
    pinned, roles = set(), {}
    for header, source, rows in plans:
        if header != "practice_actor_plan.inc":
            pinned.update(key for _, key, _ in rows)
            continue
        start = source.index("dotr_actor_extents[] = {")
        end = source.index("};", start)
        actors = source.split("dotr_actor_plans[] = {", 1)[1].split("};", 1)[0]
        body = {int(i) for group in re.findall(r"\.body = \{([^}]*)\}", actors)
                for i in group.split(",") if i.strip().isdigit()}
        motion = {int(i) for i in re.findall(r"\[\d+\] = \{(\d+),", actors)}
        textures = {int(i) for group in re.findall(r"\.surface = \{(.*?)\n        \},", actors, re.S)
                    for i in re.findall(r"\{(\d+),", group)}
        if not body or not motion or not textures or body & motion or (body | motion) & textures:
            raise ValueError("invalid inline actor references")
        index = 0
        for match, key, sector in rows:
            if not start < match.start() < end:
                pinned.add(key)
                continue
            role = "body" if index in body else "motion" if index in motion else None
            index += 1
            if (not role or sector or int(match[2]) != catalog[key][1] or
                    roles.setdefault(key, role) != role):
                pinned.add(key)
        if max(body | motion) >= index:
            raise ValueError("missing inline actor extent")
    return pinned, roles


def index_header(archives):
    """Keep the full ordinal view for host cookers only."""
    lines = []
    for compact in (True, False):
        lines.append("#ifdef DOTR_AFS_PACKED_INDEX" if compact else "#else")
        descriptors = []
        for i, (name, size, count, ordinals, directory) in enumerate(archives):
            digest = ",".join(map(str, sha256(directory).digest()))
            prefix = f'    {{"{name}", {size}, {count}, {len(ordinals)}, {{{digest}}}, '
            if compact:
                runs = []
                for key in ordinals:
                    if runs and key == runs[-1][1] + 1:
                        runs[-1][1] = key
                    else:
                        runs.append([key, key])
                wide = any(struct.unpack_from("<I", directory, 12+8*k)[0] > 1 << 20
                           for k in ordinals)
                stride = "sizeof(struct kosdec_afs_range)" if wide else "5"
                lines += [f"static const struct dotr_afs_run runs{i}[] = {{" +
                          ",".join(f"{{{a},{b}}}" for a,b in runs) + "};",
                          "#ifdef DOTR_TEST_ASSET_HASHES",
                          f"static uint8_t ranges{i}[{len(ordinals)} * {stride}];",
                          "#else", f"static uint8_t ranges{i}[] = {{"]
                # Reuse the target's compact row ABI directly. No ordinal
                # widening or separate table is needed in the fixed image.
                packed = bytearray()
                end = (8 + count * 8 + 2047) & ~2047
                for k in ordinals:
                    offset, length = struct.unpack_from("<II", directory, 8+8*k)
                    if not length or offset % 2048 or offset < end or offset+length > size:
                        raise ValueError(f"{name}: invalid AFS member {k}")
                    end = offset + ((length+2047) & ~2047)
                    if wide:
                        packed.extend(struct.pack("<II", offset, length))
                    else:
                        if offset >> 11 >= 1 << 20:
                            raise ValueError(f"{name}: sector outside compact layout")
                        packed.extend(((offset >> 11) | ((length-1) << 20)).to_bytes(5, "little"))
                for j in range(0, len(packed), 40):
                    lines.append("    " + ",".join(map(str, packed[j:j+40])) + ",")
                lines += ["};", "#endif"]
                descriptors.append(prefix + f'{{runs{i}, {len(runs)}, {stride}, ranges{i}}}}},')
            else:
                lines += [f"static const uint16_t ids{i}[] = {{" + ",".join(map(str, ordinals)) + "};",
                          f"static struct kosdec_afs_range ranges{i}[{len(ordinals)}];"]
                descriptors.append(prefix + f'ids{i}, ranges{i}}},')
        lines += ["static const struct data_archive archives[] = {", *descriptors, "};"]
    return "\n".join([*lines, "#endif", ""])


def pack_arena_models(dest, stream, directory, catalog, plans, arena_strips, field_sdk):
    """Rebuild field caches and optionally replace arena strips, preserving physical IDs."""
    replacements = ({p.name:p.read_bytes() for p in (dest/"arena-strips").iterdir()}
                    if arena_strips else {})
    from graphics.tools.prepare_field_caches import recook
    field = recook(field_sdk, stream, catalog) if field_sdk else {}
    allowed, pinned = set(), set()
    for header, _, rows in plans:
        for match, ordinal, sector in rows:
            if (header == "battle_fields.inc" and sector == 0 and
                    int(match[2]) == catalog[ordinal][1]):
                allowed.add(ordinal)
            else:
                pinned.add(ordinal)
    output = dest/"files/DATA/MODEL.AFS"
    output.parent.mkdir(parents=True, exist_ok=True)
    prefix = bytearray(directory)
    changed = {}
    with output.open("xb") as out:
        out.write(prefix)
        for ordinal, (start, size) in enumerate(catalog):
            stream.seek(start)
            data = stream.read(size)
            if len(data) != size:
                raise ValueError("short MODEL member")
            if ordinal in field:
                data = changed[ordinal] = field[ordinal]
            elif ordinal in allowed:
                packed = replacements.pop(sha256(data).hexdigest(), None)
                if packed is not None:
                    if ordinal in pinned or not 0 < len(packed) < size:
                        raise ValueError("shared or invalid arena strip replacement")
                    data = packed
                    changed[ordinal] = data
            struct.pack_into("<II", prefix, 8+8*ordinal, out.tell(), len(data))
            out.write(data)
            out.write(bytes(-len(data) % 2048))
        if replacements:
            raise ValueError("unbound arena polygon")
        out.seek(0)
        out.write(prefix)
    return output, bytes(prefix), changed


def generate(root, dest, files, *, actor_plan=None, field_actors=None, compact_sdk=None,
             arena_strips=False, field_sdk=None):
    """files: selected relative path -> authenticated archive. dest contains sealed headers."""
    output = dest / "afs-recipes"
    output.mkdir()
    generated, archives, stats = [], [], {}
    for name, file in sorted(files.items()):
        if name not in PLANS and name != cook_stage_camera.PATH:
            raise ValueError(f"no member binding for {name}")
        file_bytes = file.stat().st_size
        with file.open("rb") as stream:
            magic, count = struct.unpack("<4sI", stream.read(8))
            if magic != b"AFS\0" or not 0 < count <= 65536:
                raise ValueError(f"invalid archive: {name}")
            prefix = (16 + 8*count + 2047) & ~2047
            stream.seek(0)
            directory = stream.read(prefix)
            catalog = list(struct.iter_unpack("<II", directory[8:8+8*count]))
            starts = [row[0] for row in catalog]
            if len(directory) != prefix or starts != sorted(set(starts)):
                raise ValueError(f"unordered data directory: {name}")
            next_byte = prefix
            for start, size in catalog:
                if not size or start < next_byte or start % 2048 or start + size > file_bytes:
                    raise ValueError(f"invalid data range: {name}")
                next_byte = start + ((size+2047) & ~2047)
            plans, used = [], set()
            headers = PLANS.get(name, ())
            if name == cook_stage_camera.PATH:
                # A stage selects a complete CMOT by ordinal, never a slice.
                if (count != 10 or file_bytes != 26624 or
                        sha256(file.read_bytes()).hexdigest() != cook_stage_camera.ARCHIVE):
                    raise ValueError("wrong stage camera archive")
                used.update(range(count))
            if name == "DATA/MODEL.AFS":
                headers += tuple(h for h in ("viewer_room.inc", "duel_leaders.inc", "battle_fields.inc")
                                 if (dest / h).is_file())
            for header in headers:
                src = dest / header
                if header == "practice_actor_plan.inc" and actor_plan is not None:
                    src = actor_plan
                if header == "monster_viewer_ranges.inc":
                    src = root / "dreamcast/storage" / header
                source = src.read_text()
                rows = []
                for m in EXTENT.finditer(source):
                    start, size, stored = map(int, m.groups()[:3])
                    ordinal = bisect_right(starts, start)-1
                    delta = start-starts[ordinal] if ordinal >= 0 else -1
                    if (delta < 0 or delta % 2048 or size == 0 or
                            delta+size > catalog[ordinal][1] or
                            stored != (size+2047) & ~2047 or delta//2048 >= 65536):
                        raise ValueError(f"{header}: invalid member slice at {start}")
                    stream.seek(start)
                    data = stream.read(stored)
                    expected = bytes.fromhex("".join(re.findall(r"0x([0-9a-fA-F]{2})", m[4])))
                    if len(data) != stored or sha256(data[:size]).digest() != expected or any(data[size:]):
                        raise ValueError(f"{header}: wrong payload or padding at {start}")
                    rows.append((m, ordinal, delta//2048))
                    used.add(ordinal)
                if not rows:
                    raise ValueError(f"no authenticated extent records in {header}")
                plans.append((header, source, rows))
            pages, changed = None, {}
            arena = {}
            repack_model = name == "DATA/MODEL.AFS" and (arena_strips or field_sdk is not None)
            if repack_model:
                packed, directory, arena = pack_arena_models(
                    dest, stream, directory, catalog, plans, arena_strips, field_sdk)
                generated.append(packed)
                file_bytes = packed.stat().st_size
            if name == "DATA/MONSTER.AFS" and field_actors is not None:
                pages, members = field_actor_pages.collect(field_actors, catalog, stream)
                from storage.tools import board_bounds
                actor_source, actor_rows = next((s, r) for h, s, r in plans if h == "practice_actor_plan.inc")
                idle_bounds = board_bounds.table(stream, catalog, actor_source, actor_rows, pages)
                generated.append(root / "dreamcast/storage/tools/board_bounds.py")
                if compact_sdk:
                    from storage.tools import compact_monsters, actor_strips
                    pinned, inline = actor_cpu_members(plans, catalog)
                    actors, cuts = actor_strips.bindings(plans, pages)
                    packed, receipt, directory, changed, viewer_lod = compact_monsters.compact(
                        compact_sdk, dest, stream, catalog, pages, pinned, inline, actors, cuts)
                    file_bytes = packed.stat().st_size
                    generated.extend((packed, receipt))
                used.update(members)
            ordinals = sorted(used)
            index = {ordinal: i for i, ordinal in enumerate(ordinals)}
            if len(index) > 32768:
                raise ValueError("too many retained rows")
            for header, source, rows in plans:
                if header == "campaign_stone_scene.inc":
                    shade = output / "campaign_stone_shades.inc"
                    shade.write_text(stone_shades(stream, source, rows))
                    generated.append(shade)
                if header == "practice_assets_ranges.inc":
                    source += "\n" + practice_read_order(source, rows)
                for match, ordinal, sector in reversed(rows):
                    key = 0x80000000 | index[ordinal] << 16 | sector
                    begin, end = match.span(1)
                    replacement = f"0x{key:08x}u"
                    if data := arena.get(ordinal):
                        digest_bytes = ", ".join(f"0x{v:02x}" for v in sha256(data).digest())
                        replacement += f', {len(data)}, {(len(data)+2047)&~2047}, {{' + digest_bytes
                        end = match.end(4)
                    elif item := changed.get(ordinal):
                        if header != "practice_actor_plan.inc" or sector or item["role"] == "texture":
                            raise ValueError("compressed non-CPU reference")
                        digest_bytes = ", ".join(f"0x{v:02x}" for v in bytes.fromhex(item["sha256"]))
                        logical = item.get("decoded", item["original"])
                        replacement += f', {logical}, 0x{compact_monsters.packed_length(item):08x}u, {{' + digest_bytes
                        end = match.end(4)
                    source = source[:begin] + replacement + source[end:]
                if repack_model and header != "duel_leaders.inc":
                    source, n = re.subn(
                        rf"(\b(?:practice_package_bytes|package_bytes|ROOM_BYTES|BATTLE_BYTES) = ){file.stat().st_size}(?=u?\b)",
                        rf"\g<1>{file_bytes}", source)
                    if n != 1:
                        raise ValueError(f"{header}: missing MODEL file-size binding")
                if header == "practice_actor_plan.inc" and pages:
                    if compact_sdk:
                        source = actor_strips.remap_atlases(source, actors, changed)
                        if viewer_lod:
                            table = "static const dotr_practice_actor_plan_t dotr_actor_plans[] = {"
                            source = source.replace(table, viewer_lod + table, 1)
                            source = source.replace(".physical_id = 0,",
                                ".physical_id = 0,\n        .inline_lod = {dotr_viewer_board_map, sizeof(dotr_viewer_board_map)},")
                        source, n = re.subn(r"dotr_actor_asset_bytes = \d+u", f"dotr_actor_asset_bytes = {file_bytes}u", source)
                        if n != 1:
                            raise ValueError("missing actor file-size binding")
                        source = "#define DOTR_FIELD_LZ4 1\n" + source
                    pack, directory_text = field_actor_pages.write(dest, pages, index)
                    generated.append(pack)
                    source += "\n" + directory_text + board_bounds.declaration(idle_bounds)
                if header == "monster_viewer_ranges.inc":
                    source, n = re.subn(r"viewer_package_bytes = \d+", f"viewer_package_bytes = {file_bytes}", source)
                    if n != 1: raise ValueError("missing viewer file-size binding")
                target = output / header
                target.write_text(source)
                generated.append(target)
            archives.append((name, file_bytes, count, ordinals, directory))
            stats[name] = dict(members=count, retained=len(used), slices=sum(len(p[2]) for p in plans))
    target = output / "data_afs.generated.h"
    target.write_text(index_header(archives))
    return generated + [target], stats
