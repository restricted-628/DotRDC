"""Generate the selected practice board's private, seekable MONSTER.AFS read plan."""

import argparse
from hashlib import file_digest, sha256
import json
from pathlib import Path
import struct

from cook_duel_panels import twiddled
from monster_inventory import Iso

RECEIPT = "e959f831ef6f974a1ca15f8089bb61cb46833cc9a25922f57a63efd1c74095f2"
LESSON_RECEIPT = "62647f4d203b5defefa46b84026a37b1336b1024ef71e4185e4b58c00c071ca6"
REPLACEMENT_RECEIPT = "50f0a79315c0adeb1f0895b54232fc6e0c1561731a6b470bb4b06ac6be08288c"
LATER_ACTOR_RECEIPT = "4c447a6803904293eb6616d61ce1447f019822978495dc6f0c8cbeed74b64c00"
LATER_ACTOR_SELECTION = [(346, 489), (285, 521), (522, 556), (57, 19), (56, 18), (55, 17),
                         (54, 16), (321, 203), (368, 89), (151, 14), (29, 382), (144, 368)]
LEADER_RECEIPT = "553eed1562f59c5720f5175564418d8b6c548278fd009bdb1f0111cb8d8b47e6"
REMAINING_RECEIPT = "9db55a1db7824915e0b6dee0ca1e82f37878b4fe4344c557d3f74f50d83a799b"
REMAINING_SELECTION = [(22, 6), (169, 155), (100, 212), (631, 262), (626, 73),
                       (3, 426), (0, 0), (160, 92), (130, 563), (157, 42)]
LESSON_SELECTION = [(20, 4, 40, 156), (25, 4, 3, 21)]
ARCHIVE = "/cd/DATA/MONSTER.AFS"
SECTOR = 2048
BODY = ("vertex", "polygon", "skeleton", "skin", "material")
MOTION_COUNT = 8
SURFACE_COUNT = 9
SELECTION = [(30, 5, 34, 60), (31, 5, 0, 0)]


def require(value, detail):
    if not value:
        raise ValueError(detail)


def verify_lesson_last_page(iso_path, row):
    with iso_path.open("rb") as stream:
        disc = Iso(stream)
        base, size = disc.find("DATA/MONSTER.MRG")
        require(size == 683 * 1048576, "unexpected source MONSTER size")
        raw = disc.read(base + row["source_offset"] // SECTOR, 1048576)
    require(sha256(raw).hexdigest() == row["source_sha256"], "unexpected physical-156 source")
    table, = struct.unpack_from("<I", raw, 14 * 4)
    clut_used = 0
    for index in range(6):
        start, = struct.unpack_from("<I", raw, table + 16 * (index + 1))
        psm, cpsm, width, height = struct.unpack_from("<4H", raw, start + 0x50)
        require((psm, cpsm, height) == (19, 2, 128), "unexpected packed TEX0 allocator route")
        clut_used += 2  # 256 16-bit entries, with 256-byte GS base units
        if index < 4:
            continue
        require(width == 128, "unexpected adjacent PSMT8 width")
        data, = struct.unpack_from("<I", raw, start + 0x10)
        count, = struct.unpack_from("<I", raw, start + 0x58)
        require(count == 3, "expected one palette and two contiguous texture pages")
        for page in (1, 2):
            command = start + data + 48 * page
            low, _, _, _, blit, register = struct.unpack_from("<6Q", raw, command)
            require(blit >> 48 == 1 and register == 0x50, "expected CT32 page upload")
            packet = start + (low >> 32)
            xy, trxpos, size, trxreg, direction, trxdir, tag, _ = struct.unpack_from("<8Q", raw, packet + 32)
            require((xy, trxpos, size, trxreg, direction, trxdir, tag) ==
                    (0, 0x51, (32 << 32) | 64, 0x52, 0, 0x53, 0x800000000008200),
                    "adjacent GS page was not fully overwritten")
    require(clut_used <= 64, "unexpected palette reset between neighboring texture pages")


def animation_plan(read, row, surface, iso_path):
    motion = surface["motion"]
    index = surface["texture"]
    width, height = surface["layout"]["width"], surface["layout"]["height"]
    records = list(struct.iter_unpack("<BBBB7H", read(motion["tracks"])))
    cells = list(struct.iter_unpack("<2H", read(motion["cells"])))
    cursors = read(motion["cursors"])
    require(0 < len(records) <= 4 and len(cells) == len(records) and
            cursors == bytes(8 * len(records)), "unsupported moving practice cursor")
    first = records[0]
    kind, counted, mask, count, period, second, cell, w, h, dx, dy = first
    sx, sy = cells[0]
    require((kind, counted, count, cell) == (6, 1, 1, 0) and period, "unsupported moving practice track")
    whole_upload = (row["physical_id"], index) in ((368, 0), (291, 2), (152, 0))
    if (row["physical_id"], index) == (156, 4):
        require((width, height) == (128, 128) and
                records == [(6, 1, 255, 1, 80, 4, 0, 28, 29, 0, 100),
                            (4, 0, 4, 1, 1, 30, 1, 28, 29, 0, 100)] and
                cells == [(28, 100)] * 2 and all(binding["clamp"] == 5 for binding in surface["bindings"]),
                "physical-156 authored GS transfer or sampling changed")
        verify_lesson_last_page(iso_path, row)
        # Both GS row-128 endpoints are in the first page of texture 5.
        # The subsequent host upload overwrites that whole page before the
        # model can sample either texture. Retain both complete track records.
        h = 28
    elif (row["physical_id"], index) == (157, 2):
        require((width, height) == (128, 64) and
                records == [(6, 1, 255, 1, 80, 4, 0, 32, 64, 64, 0)] and cells == [(96, 0)],
                "physical-157 authored transfer changed")
    elif row["physical_id"] in (95, 152, 291, 392, 539, 612, 670):
        # A counted blink and every hold use the same cell. Keep all
        # clocks, but resolve a single immutable alternate.
        ident = row["physical_id"]
        slot = {95:1, 152:0, 291:2, 392:3, 539:1, 612:2, 670:1}[ident]
        holds = {291:[(16,60,85)], 392:[(16,8,60)], 539:[(16,8,45),(4,20,90)],
                 612:[(16,10,300),(32,15,135),(4,135,245)]}.get(ident, [])
        source = (0,96) if ident in (152,291) else (64,0)
        rect = {152:(128,32,0,4), 291:(37,32,37,12)}.get(ident, (64,128,0,0))
        expected = [(6,1,255,1,80,4,0,*rect)]
        expected.extend((4,0,mask,1,a,b,i,*rect) for i,(mask,a,b) in enumerate(holds,1))
        require((index, width, height) == (slot, 128, 128) and cells == [source]*len(expected) and
                records == expected,
                "unexpected starter animation")
    elif row["physical_id"] == 682:
        expected = [(6,1,255,1,80,4,i,13,13,x,34) for i,x in enumerate((74,96))]
        expected += [(4,0,16,1,75,120,i+2,13,13,x,34) for i,x in enumerate((74,96))]
        require((index,width,height) == (5,128,128) and records == expected and
                cells == [(84,47)]*4, "unexpected twin blink")
        whole_upload = True
    elif row["physical_id"] in (272, 394):
        side, rect, source = {
            272: (256, (40, 40, 104, 0), (168, 0)),
            394: (128, (41, 30, 9, 28), (87, 98)),
        }[row["physical_id"]]
        require((index, width, height) == (0, side, side) and cells == [source] and
                records == [(6, 1, 255, 1, 80, 4, 0, *rect)], "unexpected opponent blink")
        whole_upload = True
    elif whole_upload:
        require((width, height) == (128, 128) and
                records == [(6, 1, 255, 1, 80, 4, 0, 29, 14, 8, 40)] and cells == [(40, 0)],
                "physical-368 authored transfer changed")
    else:
        require((row["physical_id"], index, width, height) == (60, 0, 128, 128) and len(records) == 1,
                "unsupported moving practice surface")
    require(w > 0 and h > 0 and max(sx, dx) + w <= width and max(sy, dy) + h <= height,
            "actor animation rectangle leaves the visible texture")
    if whole_upload:
        require(sx + w <= dx or dx + w <= sx or sy + h <= dy or dy + h <= sy,
                "in-place alternate needs disjoint source and destination")
    side = min(width, height)
    # Every hold repeats a blink destination; cook each distinct rectangle once.
    destinations = sorted({r[-2:] for r in records})
    coordinates = sorted((2 * twiddled(tx + x, ty + y, side),
                          2 * twiddled(sx + x, sy + y, side))
                         for tx, ty in destinations for y in range(h) for x in range(w))
    runs = []
    for dest, source in coordinates:
        if runs:
            old_dest, old_source, size = runs[-1]
            if old_dest + size == dest and old_source + size == source:
                runs[-1] = (old_dest, old_source, size + 2)
                continue
        runs.append((dest, source, 2))
    if not whole_upload:
        require(all(not ((dst | src | size) & 31) for dst, src, size in runs),
                "animated copy runs must cover complete twiddled cells")
    # All verified records share this source cell and the same visible result.
    return index, [(*track[:6], 0, *track[7:]) for track in records], (sx, sy), runs, whole_upload


def generate(receipt_path, archive_path, lesson_path=None, bounds_path=None, iso_path=None,
             replacement_path=None, remaining_path=None, leader_path=None, later_actor_path=None):
    raw = receipt_path.read_bytes()
    require(sha256(raw).hexdigest() == RECEIPT, "unexpected board actor manifest")
    manifest = json.loads(raw)
    rows = manifest["actors"]
    require(manifest["schema"] == "dotrdc-practice-board-leaders-v1" and
            manifest["archive"]["path"] == ARCHIVE, "unexpected board actor schema or archive path")
    require([tuple(row[k] for k in ("slot", "kind", "xax", "physical_id")) for row in rows]
            == SELECTION, "unexpected board leader selection")
    bounds_source = None
    if lesson_path is not None:
        lesson_raw = lesson_path.read_bytes()
        require(sha256(lesson_raw).hexdigest() == LESSON_RECEIPT, "unexpected lesson actor receipt")
        lesson = json.loads(lesson_raw)
        require(lesson["archive"] == manifest["archive"] and
                [tuple(row[k] for k in ("slot", "kind", "xax", "physical_id")) for row in lesson["actors"]]
                == LESSON_SELECTION, "unexpected lesson actor selection")
        bounds_source = bounds_path.read_bytes()
        require(sha256(bounds_source).hexdigest() == lesson["bounds_include_sha256"],
                "unexpected compiled lesson bounds")
        rows = rows + lesson["actors"]
    if replacement_path is not None:
        replacement_raw = replacement_path.read_bytes()
        require(sha256(replacement_raw).hexdigest() == REPLACEMENT_RECEIPT,
                "unexpected replacement actor receipt")
        replacement = json.loads(replacement_raw)
        require(replacement["archive"] == manifest["archive"] and
                [tuple(row[k] for k in ("slot", "kind", "xax", "physical_id")) for row in replacement["actors"]]
                == [(25, 4, 30, 5)], "unexpected replacement actor selection")
        bounds = replacement_path.with_name("lesson1_bounds.inc").read_bytes()
        require(sha256(bounds).hexdigest() == replacement["bounds_include_sha256"],
                "unexpected compiled replacement bounds")
        bounds_source += b"\n" + bounds
        rows += replacement["actors"]
    if remaining_path is not None:
        remaining_raw = remaining_path.read_bytes()
        require(sha256(remaining_raw).hexdigest() == REMAINING_RECEIPT,
                "unexpected remaining Lesson 1 receipt")
        remaining = json.loads(remaining_raw)
        require(remaining["archive"] == manifest["archive"] and
                [(row["physical_id"], row["xax"]) for row in remaining["actors"]] == REMAINING_SELECTION and
                all(row["kind"] == 4 and "slot" not in row for row in remaining["actors"]),
                "unexpected remaining actor selection")
        bounds = remaining_path.with_name("lesson1_bounds.inc").read_bytes()
        require(sha256(bounds).hexdigest() == remaining["bounds_include_sha256"],
                "unexpected compiled bounds for the remaining actors")
        bounds_source += b"\n" + bounds
        rows += remaining["actors"]
    if leader_path is not None:
        leader_raw = leader_path.read_bytes()
        require(sha256(leader_raw).hexdigest() == LEADER_RECEIPT, "unexpected later leader receipt")
        later = json.loads(leader_raw)
        require(later["archive"] == manifest["archive"] and
                [tuple(row[k] for k in ("slot", "kind", "xax", "physical_id")) for row in later["actors"]]
                == [(30, 5, 20, 58)], "unexpected later leader selection")
        bounds = leader_path.with_name("lesson1_bounds.inc").read_bytes()
        require(sha256(bounds).hexdigest() == later["bounds_include_sha256"],
                "unexpected compiled later leader bounds")
        bounds_source += b"\n" + bounds
        opponent, = (row for row in rows if row["physical_id"] == 21 and row["kind"] == 4)
        rows += later["actors"] + [{**opponent, "slot": 31, "kind": 5}]
    if later_actor_path is not None:
        later_raw = later_actor_path.read_bytes()
        require(sha256(later_raw).hexdigest() == LATER_ACTOR_RECEIPT, "unexpected Lesson 2/3 actor input")
        later_actors = json.loads(later_raw)
        require(later_actors["archive"] == manifest["archive"] and
                [(row["physical_id"], row["xax"]) for row in later_actors["actors"]] == LATER_ACTOR_SELECTION and
                all(row["kind"] == 4 and "slot" not in row for row in later_actors["actors"]),
                "unexpected Lesson 2/3 selection")
        bounds = later_actor_path.with_name("lesson1_bounds.inc").read_bytes()
        require(sha256(bounds).hexdigest() == later_actors["bounds_include_sha256"],
                "unexpected compiled bounds for Lesson 2/3")
        bounds_source += b"\n" + bounds
        rows += later_actors["actors"]
    with archive_path.open("rb") as archive:
        byte_count = archive.seek(0, 2)
        archive.seek(0)
        require(byte_count == manifest["archive"]["bytes"] and
                file_digest(archive, "sha256").hexdigest() == manifest["archive"]["sha256"],
                "archive differs from sealed board actor manifest")
        archive.seek(0)
        magic, count = struct.unpack("<4sI", archive.read(8))
        require(magic == b"AFS\0", "invalid AFS directory")
        directory = list(struct.iter_unpack("<II", archive.read(count * 8)))

        extents = []
        by_ordinal = {}

        def verified(ref):
            ordinal, offset, logical, stored, digest = (
                ref[k] for k in ("ordinal", "offset", "bytes", "sector_bytes", "sha256"))
            require(0 <= ordinal < len(directory) and directory[ordinal] == (offset, logical),
                    f"unmatched AFS directory row {ordinal}")
            require(offset % SECTOR == 0 and logical > 0 and
                    stored == ((logical + SECTOR - 1) // SECTOR) * SECTOR and
                    offset + stored <= byte_count, f"invalid AFS extent {ordinal}")
            archive.seek(offset)
            payload = archive.read(stored)
            require(len(payload) == stored and sha256(payload[:logical]).hexdigest() == digest and
                    not any(payload[logical:]), f"wrong payload or sector padding for AFS row {ordinal}")
            return payload[:logical]

        def record(ref, opaque=False):
            ordinal = ref["ordinal"]
            entry = tuple(ref[key] for key in ("offset", "bytes", "sector_bytes", "sha256"))
            index = by_ordinal.get(ordinal)
            if index is not None:
                require(extents[index] == entry, f"contradictory duplicate AFS extent {ordinal}")
                if not opaque:
                    return index
            payload = verified(ref)
            if opaque:
                require(all(pixel & 0x8000 for pixel, in struct.iter_unpack("<H", payload)),
                        f"nonopaque actor surface at AFS row {ordinal}")
            if index is not None:
                return index
            index = len(extents)
            require(index < 0xffff, "too many extents for the runtime index")
            by_ordinal[ordinal] = index
            extents.append(entry)
            return index

        plans = []
        for row in rows:
            body = [record(row["streams"][name]) for name in BODY]
            require(row["streams"]["skeleton"]["bytes"] == row["node_count"] * 44 and
                    row["bounds"]["bytes"] == 4 + row["node_count"] * 16, "wrong skeleton/bounds layout")
            body.append(record(row["bounds"]) if "ordinal" in row["bounds"] else "DOTR_ACTOR_NO_EXTENT")
            motion = {}
            for clip in row["motions"]:
                index, frames, channels = (clip[k] for k in ("index", "frames", "channels"))
                require(0 <= index < MOTION_COUNT and index not in motion and 0 < frames <= 0xffff and
                        channels in (2, 3), "unexpected actor motion layout")
                motion[index] = (record(clip["payload"]), frames, channels)

            surfaces = []
            animation = None
            for surface in row["surfaces"]:
                require(surface["texture"] == len(surfaces) < SURFACE_COUNT, "unexpected actor texture index")
                layout = surface["layout"]
                width, height = layout["width"], layout["height"]
                require(layout["format"] == "twiddled-argb1555" and
                        width in (8,16,32,64,128,256,512,1024) and
                        height in (8,16,32,64,128,256,512,1024) and
                        layout["sample_address_bias"] == layout["codebook_entries"] == layout["index_base"] == 0 and
                        layout["payload_bytes"] == layout["upload_bytes"] ==
                        surface["payload"]["bytes"] == width * height * 2, "unsupported actor surface layout")
                if surface["motion"]:
                    require(animation is None, "unexpected second animated surface")
                    animation = animation_plan(verified, row, surface, iso_path)
                surfaces.append((record(surface["payload"], opaque=True), width, height))
            plans.append((row, body, motion, surfaces, animation))
    return byte_count, extents, plans, bounds_source


def extent_lines(extents):
    for offset, logical, stored, digest in extents:
        sha = ", ".join(f"0x{byte:02x}" for byte in bytes.fromhex(digest))
        yield f"    {{{offset}, {logical}, {stored}, {{{sha}}}}},"


def csv(items):
    return ", ".join(map(str, items))


def emit(byte_count, extents, plans, bounds_source):
    yield "/* Generated from the verified selected practice board manifest. */"
    yield '#include "practice_actor_assets.h"'
    if bounds_source is not None:
        yield bounds_source.decode().rstrip()
    yield f"static const char dotr_actor_asset_path[] = {json.dumps(ARCHIVE.removeprefix('/cd/'))};"
    yield f"static const uint32_t dotr_actor_asset_bytes = {byte_count}u;"
    yield "static const dotr_model_extent_t dotr_actor_extents[] = {"
    yield from extent_lines(extents)
    yield "};"
    yield from animation_lines(plans)
    yield "static const dotr_practice_actor_plan_t dotr_actor_plans[] = {"
    yield from plan_lines(plans)
    yield "};"


def animation_lines(plans, *, include_runs=True):
    for row, _, _, _, animation in plans:
        if animation is None:
            continue
        tag = row["physical_id"]
        surface, tracks, cell, runs, whole_upload = animation
        yield f"static const dotr_texture_track_t dotr_actor_tracks_{tag}[] = {{"
        for track in tracks:
            yield f"    {{{csv(track)}}},"
        yield "};"
        if include_runs:
            yield f"static const dotr_actor_texture_run_t dotr_actor_runs_{tag}[] = {{"
            for run in runs:
                yield f"    {{{csv(run)}}},"
            yield "};"
        yield f"static const dotr_actor_texture_plan_t dotr_actor_animation_{tag} = {{"
        yield f"    .surface = {surface}, .track_count = {len(tracks)}, .tracks = dotr_actor_tracks_{tag},"
        if include_runs and whole_upload:
            yield "    .whole_upload = true,"
        yield f"    .cell = {{{csv(cell)}}},"
        if include_runs:
            yield f"    .runs = dotr_actor_runs_{tag}, .count = {len(runs)},"
        yield "};"


def plan_lines(plans):
    for row, body, motion, surfaces, animation in plans:
        yield "    {"
        for key in ("slot", "kind", "xax", "physical_id", "node_count"):
            if key in row:
                yield f"        .{key} = {row[key]},"
        yield f"        .body = {{{csv(body)}}},"
        yield "        .motion = {"
        for index in range(MOTION_COUNT):
            clip = motion.get(index, ("DOTR_ACTOR_NO_EXTENT", 0, 0))
            yield f"            [{index}] = {{{csv(clip)}}},"
        yield "        },"
        if "ordinal" not in row["bounds"]:
            yield f"        .inline_bounds = &dotr_lesson1_bounds_{row['physical_id']},"
        yield f"        .surface_count = {len(surfaces)},"
        yield "        .surface = {"
        for surface in surfaces:
            yield f"            {{{csv(surface)}}},"
        yield "        },"
        if animation is not None:
            yield f"        .animation = &dotr_actor_animation_{row['physical_id']},"
        if row.get("second_atlas"):
            yield f"        .secondary = &dotr_actor_animation_{row['physical_id']}_sheet,"
        if row.get("third_atlas"):
            yield f"        .tertiary = &dotr_actor_animation_{row['physical_id']}_other,"
        yield "    },"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--lesson-actors", type=Path)
    parser.add_argument("--lesson-bounds", type=Path)
    parser.add_argument("--retail-iso", type=Path)
    parser.add_argument("--lesson-replacement", type=Path)
    parser.add_argument("--lesson-remaining", type=Path)
    parser.add_argument("--lesson-leaders", type=Path)
    parser.add_argument("--lesson-later-actors", type=Path)
    args = parser.parse_args()
    optional = (args.lesson_actors, args.lesson_bounds, args.retail_iso)
    if any(optional) and not all(optional):
        parser.error("lesson actors, lesson bounds and retail ISO are required together")
    if args.lesson_replacement and not args.lesson_actors:
        parser.error("the replacement extends the verified first pair")
    if args.lesson_remaining and not args.lesson_replacement:
        parser.error("the remaining actors extend the replacement input")
    if args.lesson_leaders and not args.lesson_remaining:
        parser.error("later board leaders extend the Lesson 1 catalogue")
    if args.lesson_later_actors and not args.lesson_leaders:
        parser.error("later ordinary models extend the later leader selection")
    try:
        plan = generate(args.receipt, args.archive, *optional, args.lesson_replacement,
                        args.lesson_remaining, args.lesson_leaders, args.lesson_later_actors)
    except (OSError, ValueError, struct.error) as exc:
        parser.exit(1, f"{exc}\n")
    args.output.write_text("\n".join(emit(*plan)) + "\n")


if __name__ == "__main__":
    main()
