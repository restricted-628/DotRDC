"""Generate the selected practice board's private, seekable MONSTER.AFS read plan."""

import argparse
from hashlib import file_digest, sha256
import json
from pathlib import Path
import struct

from cook_duel_panels import twiddled

RECEIPT = "e959f831ef6f974a1ca15f8089bb61cb46833cc9a25922f57a63efd1c74095f2"
ARCHIVE = "/cd/DATA/MONSTER.AFS"
SECTOR = 2048
BODY = ("vertex", "polygon", "skeleton", "skin", "material")
MOTION_COUNT = 8
SURFACE_COUNT = 8
SELECTION = [(30, 5, 34, 60), (31, 5, 0, 0)]


def require(value, detail):
    if not value:
        raise ValueError(detail)


def animation_plan(read, row, surface):
    """Validate the one fixed animation cell and plan its VRAM byte copies."""
    motion = surface["motion"]
    require(row["physical_id"] == 60 and surface["texture"] == 0 and
            surface["layout"]["width"] == surface["layout"]["height"] == 128,
            "unsupported moving practice surface")
    tracks = read(motion["tracks"])
    cells = read(motion["cells"])
    cursor = read(motion["cursors"])
    kind, counted, mask, count, period, second, cell, w, h, dx, dy = struct.unpack("<BBBB7H", tracks)
    sx, sy = struct.unpack("<2H", cells)
    require((kind, counted, count, cell) == (6, 1, 1, 0) and period and cursor == bytes(8),
            "unsupported moving practice track")
    require(w > 0 and h > 0 and max(sx, dx) + w <= 128 and max(sy, dy) + h <= 128 and
            all(value % 4 == 0 for value in (sx, sy, dx, dy, w, h)),
            "actor animation rectangle leaves the supported aligned texture")
    coordinates = sorted((2 * twiddled(dx + x, dy + y, 128),
                          2 * twiddled(sx + x, sy + y, 128))
                         for y in range(h) for x in range(w))
    runs = []
    for dest, source in coordinates:
        if runs:
            old_dest, old_source, size = runs[-1]
            if old_dest + size == dest and old_source + size == source:
                runs[-1] = (old_dest, old_source, size + 2)
                continue
        runs.append((dest, source, 2))
    require(all(not ((dst | src | size) & 31) for dst, src, size in runs),
            "animated copy runs must cover complete twiddled cells")
    return (kind, counted, mask, count, period, second, cell, w, h, dx, dy), (sx, sy), runs


def generate(receipt_path, archive_path):
    raw = receipt_path.read_bytes()
    require(sha256(raw).hexdigest() == RECEIPT, "unexpected board actor manifest")
    manifest = json.loads(raw)
    rows = manifest["actors"]
    require(manifest["schema"] == "dotrdc-practice-board-leaders-v1" and
            manifest["archive"]["path"] == ARCHIVE, "unexpected board actor schema or archive path")
    require([tuple(row[k] for k in ("slot", "kind", "xax", "physical_id")) for row in rows]
            == SELECTION, "unexpected board leader selection")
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
            body.append(record(row["bounds"]))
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
                    animation = animation_plan(verified, row, surface)
                surfaces.append((record(surface["payload"], opaque=True), width, height))
            plans.append((row, body, motion, surfaces, animation))
    return byte_count, extents, plans


def emit(byte_count, extents, plans):
    def csv(items):
        return ", ".join(map(str, items))

    yield "/* Generated from the verified selected practice board manifest. */"
    yield '#include "practice_actor_assets.h"'
    yield f"static const char dotr_actor_asset_path[] = {json.dumps(ARCHIVE.removeprefix('/cd/'))};"
    yield f"static const uint32_t dotr_actor_asset_bytes = {byte_count}u;"
    yield "static const dotr_model_extent_t dotr_actor_extents[] = {"
    for offset, logical, stored, digest in extents:
        sha = ", ".join(f"0x{byte:02x}" for byte in bytes.fromhex(digest))
        yield f"    {{{offset}, {logical}, {stored}, {{{sha}}}}},"
    yield "};"
    for row, _, _, _, animation in plans:
        if animation is None:
            continue
        tag = row["physical_id"]
        track, cell, runs = animation
        yield f"static const dotr_actor_texture_run_t dotr_actor_runs_{tag}[] = {{"
        for run in runs:
            yield f"    {{{csv(run)}}},"
        yield "};"
        yield f"static const dotr_actor_texture_plan_t dotr_actor_animation_{tag} = {{"
        yield f"    .track = {{{csv(track)}}}, .cell = {{{csv(cell)}}},"
        yield f"    .runs = dotr_actor_runs_{tag}, .count = {len(runs)},"
        yield "};"
    yield "static const dotr_practice_actor_plan_t dotr_actor_plans[] = {"
    for row, body, motion, surfaces, animation in plans:
        yield "    {"
        for key in ("slot", "kind", "xax", "physical_id", "node_count"):
            yield f"        .{key} = {row[key]},"
        yield f"        .body = {{{csv(body)}}},"
        yield "        .motion = {"
        for index in range(MOTION_COUNT):
            clip = motion.get(index, ("DOTR_ACTOR_NO_EXTENT", 0, 0))
            yield f"            [{index}] = {{{csv(clip)}}},"
        yield "        },"
        yield f"        .surface_count = {len(surfaces)},"
        yield "        .surface = {"
        for surface in surfaces:
            yield f"            {{{csv(surface)}}},"
        yield "        },"
        if animation is not None:
            yield f"        .animation = &dotr_actor_animation_{row['physical_id']},"
        yield "    },"
    yield "};"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        plan = generate(args.receipt, args.archive)
    except (OSError, ValueError, struct.error) as exc:
        parser.exit(1, f"{exc}\n")
    args.output.write_text("\n".join(emit(*plan)) + "\n")


if __name__ == "__main__":
    main()
