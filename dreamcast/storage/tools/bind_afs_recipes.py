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


def generate(root, dest, files, *, actor_plan=None, field_actors=None, compact_sdk=None):
    """files: selected relative path -> authenticated archive. dest contains sealed headers."""
    output = dest / "afs-recipes"
    output.mkdir()
    generated, lines, descriptors, stats = [], [], [], {}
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
            if name == "DATA/MONSTER.AFS" and field_actors is not None:
                pages, members = field_actor_pages.collect(field_actors, catalog, stream)
                if compact_sdk:
                    from storage.tools import compact_monsters
                    pinned, inline = actor_cpu_members(plans, catalog)
                    packed, receipt, directory, changed = compact_monsters.compact(
                        compact_sdk, dest, stream, catalog, pages, pinned, inline)
                    file_bytes = packed.stat().st_size
                    generated.extend((packed, receipt))
                used.update(members)
            ordinals = sorted(used)
            index = {ordinal: i for i, ordinal in enumerate(ordinals)}
            if len(index) > 32768:
                raise ValueError("too many retained rows")
            for header, source, rows in plans:
                for match, ordinal, sector in reversed(rows):
                    key = 0x80000000 | index[ordinal] << 16 | sector
                    begin, end = match.span(1)
                    replacement = f"0x{key:08x}u"
                    if item := changed.get(ordinal):
                        if header != "practice_actor_plan.inc" or sector or item["role"] == "texture":
                            raise ValueError("compressed non-CPU reference")
                        digest_bytes = ", ".join(f"0x{v:02x}" for v in bytes.fromhex(item["sha256"]))
                        replacement += f', {item["original"]}, 0x{compact_monsters.packed_length(item):08x}u, {{' + digest_bytes
                        end = match.end(4)
                    source = source[:begin] + replacement + source[end:]
                if header == "practice_actor_plan.inc" and pages:
                    if compact_sdk:
                        source, n = re.subn(r"dotr_actor_asset_bytes = \d+u", f"dotr_actor_asset_bytes = {file_bytes}u", source)
                        if n != 1:
                            raise ValueError("missing actor file-size binding")
                        source = "#define DOTR_FIELD_LZ4 1\n" + source
                    pack, directory_text = field_actor_pages.write(dest, pages, index)
                    generated.append(pack)
                    source += "\n" + directory_text
                if header == "monster_viewer_ranges.inc":
                    source, n = re.subn(r"viewer_package_bytes = \d+", f"viewer_package_bytes = {file_bytes}", source)
                    if n != 1: raise ValueError("missing viewer file-size binding")
                target = output / header
                target.write_text(source)
                generated.append(target)
            i = len(descriptors)
            lines += [f"static const uint16_t ids{i}[] = {{" + ",".join(map(str, ordinals)) + "};",
                      f"static struct kosdec_afs_range ranges{i}[{len(ordinals)}];"]
            digest = ",".join(map(str, sha256(directory).digest()))
            descriptors.append(f'    {{"{name}", {file_bytes}, {count}, {len(ordinals)}, '
                               f'{{{digest}}}, ids{i}, ranges{i}}},')
            stats[name] = dict(members=count, retained=len(used), slices=sum(len(p[2]) for p in plans))
    target = output / "data_afs.generated.h"
    target.write_text("\n".join(lines + ["static const struct data_archive archives[] = {",
                                        *descriptors, "};", ""]))
    return generated + [target], stats
