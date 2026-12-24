"""Verify a finished ISO9660 data track against an explicit /cd manifest."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re

SECTOR = 2048


def both_endian(data, offset, width):
    little = int.from_bytes(data[offset:offset + width], "little")
    big = int.from_bytes(data[offset + width:offset + 2 * width], "big")
    if little != big:
        raise ValueError("inconsistent ISO dual-endian field")
    return little


class DataTrack:
    def __init__(self, stream, offset=0, stride=SECTOR, first_lba=0, sectors=None):
        self.stream = stream
        self.offset, self.stride, self.first_lba = offset, stride, first_lba
        length = os.fstat(stream.fileno()).st_size
        if offset < 0 or first_lba < 0 or first_lba > 0xFFFFFFFF:
            raise ValueError("invalid track start")
        if sectors is None:
            if offset or stride != SECTOR or first_lba or length % SECTOR:
                raise ValueError("specify track sector count for a bounded or strided input")
            sectors = length // SECTOR
        if (sectors < 17 or sectors > 0x100000000 - first_lba
                or offset + (sectors - 1) * stride + SECTOR > length):
            raise ValueError("data track extends outside image")
        self.sectors = sectors

    def check(self, lba, size):
        blocks = (size + SECTOR - 1) // SECTOR
        local = lba - self.first_lba
        if local < 0 or local > self.sectors or blocks > self.sectors - local:
            raise ValueError(f"extent outside data track at LBA {lba}")

    def chunks(self, lba, size):
        self.check(lba, size)
        local = lba - self.first_lba
        width = 128 * SECTOR if self.stride == SECTOR else SECTOR
        for offset in range(0, size, width):
            self.stream.seek(self.offset + (local + offset // SECTOR) * self.stride)
            take = min(width, size - offset)
            data = self.stream.read(take)
            if len(data) != take:
                raise ValueError(f"short data at LBA {lba + offset // SECTOR}")
            yield data

    def records(self, lba, size):
        remaining = size
        self.check(lba, size)
        while remaining:
            take = min(SECTOR, remaining)
            sector = next(self.chunks(lba, take))
            pos = 0
            while pos < take and sector[pos]:
                stride = sector[pos]
                if stride > take - pos:
                    raise ValueError(f"directory record crosses sector at LBA {lba}")
                yield sector[pos:pos + stride]
                pos += stride
            lba += 1
            remaining -= take


def directory_record(record, track):
    if len(record) < 34 or record[0] != len(record) or 33 + record[32] > len(record):
        raise ValueError("invalid ISO directory record length")
    flags = record[25]
    if not record[32] or record[1] or record[26:28] != bytes(2) or flags & ~3:
        raise ValueError("unsupported ISO extent flags or interleave")
    if both_endian(record, 28, 2) != 1:
        raise ValueError("unsupported ISO volume number")
    lba, size = both_endian(record, 2, 4), both_endian(record, 10, 4)
    if size or lba:
        track.check(lba, size)
    if size and lba < track.first_lba + 17:
        raise ValueError("ISO extent intersects the system area or primary descriptor")
    return record[33:33 + record[32]], bool(flags & 2), lba, size


def iso_files(track):
    pvd = next(track.chunks(track.first_lba + 16, SECTOR))
    if pvd[:7] != b"\x01CD001\x01" or both_endian(pvd, 128, 2) != SECTOR:
        raise ValueError("expected a 2 KiB ISO9660 primary volume descriptor")
    ident, is_dir, root_lba, root_size = directory_record(pvd[156:156 + pvd[156]], track)
    if ident != b"\0" or not is_dir or not root_size:
        raise ValueError("invalid ISO root directory")

    files, directories, ranges = {}, set(), {}
    pending = [("/cd", root_lba, root_size)]
    while pending:
        parent, lba, size = pending.pop()
        extent = (lba, size)
        if extent in directories or not size or extent in ranges:
            raise ValueError(f"aliased or cyclic ISO directory {parent}")
        directories.add(extent)
        ranges[extent] = parent
        names = set()
        for record in track.records(lba, size):
            ident, is_dir, item_lba, item_size = directory_record(record, track)
            if ident in (b"\0", b"\1"):
                if not is_dir:
                    raise ValueError("invalid ISO directory self/parent record")
                continue
            leaf = ident.decode("ascii")
            if leaf.endswith(";1") and not is_dir:
                leaf = leaf[:-2]
            if not re.fullmatch(r"[A-Za-z0-9_.-]+", leaf) or leaf in (".", ".."):
                raise ValueError(f"unsupported ISO name {leaf!r}")
            path = f"{parent}/{leaf}"
            if leaf.casefold() in names or len(path) >= 256:
                raise ValueError(f"ambiguous or overlong ISO path {path}")
            names.add(leaf.casefold())
            if is_dir:
                pending.append((path, item_lba, item_size))
            else:
                files[path] = (item_lba, item_size)
                key = files[path]
                if key in directories:
                    raise ValueError(f"file aliases ISO directory at {path}")
                if item_size:
                    ranges.setdefault(key, path)

    previous_end = track.first_lba
    for (lba, size), path in sorted(ranges.items()):
        if lba < previous_end:
            raise ValueError(f"partially overlapping ISO extents at {path}")
        previous_end = lba + (size + SECTOR - 1) // SECTOR
    return files


def read_manifest(document):
    if document.get("format") != 1 or not document.get("files"):
        raise ValueError("expected version 1 with a nonempty file manifest")
    expected, seen = {}, set()
    for row in document["files"]:
        path, size, digest = row["path"], row["bytes"], row["sha256"]
        if (not path.startswith("/cd/") or len(path) >= 256 or
                any(not re.fullmatch(r"[A-Za-z0-9_.-]+", leaf) or leaf in (".", "..")
                    for leaf in path[4:].split("/")) or path.casefold() in seen):
            raise ValueError(f"invalid or ambiguous manifest path {path!r}")
        if type(size) is not int or size < 0 or not re.fullmatch(r"[0-9a-f]{64}", digest):
            raise ValueError(f"invalid manifest identity at {path}")
        seen.add(path.casefold())
        expected[path] = (size, digest)
    return expected


def verify_scene(manifest, report):
    """Check the actual input list against the selected resident, before ISO verification."""
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    try:
        from disc_map import TEXTURE_MERGES
    finally:
        sys.path.pop(0)
    scene = report["native_scene"]
    actual = {path[4:]: digest for path, (_, digest) in read_manifest(manifest).items()}
    if scene.get("native_textures"):
        stale = sorted(name for name in actual if name.upper() in TEXTURE_MERGES)
        if stale:
            raise ValueError(f"legacy texture merges in native image: {stale}")
    for name, digest in scene["disc_asset_sha256"].items():
        if actual.get(name) != digest:
            raise ValueError(f"missing or mismatched scene asset: {name}")


def verify(track, manifest):
    expected = read_manifest(manifest)
    files = iso_files(track)
    missing, extra = sorted(expected.keys() - files.keys()), sorted(files.keys() - expected.keys())
    if missing or extra:
        raise ValueError(f"file paths/case differ, missing={missing}, unexpected={extra}")

    verified, checksums = [], {}
    for path, (length, expected_hash) in sorted(expected.items()):
        lba, actual = files[path]
        if actual != length:
            raise ValueError(f"length differs at {path}")
        if (lba, actual) not in checksums:
            digest = hashlib.sha256()
            if actual:
                for chunk in track.chunks(lba, actual):
                    digest.update(chunk)
            checksums[(lba, actual)] = digest.hexdigest()
        if checksums[(lba, actual)] != expected_hash:
            raise ValueError(f"SHA-256 differs at {path}")
        verified.append(dict(path=path, lba=lba, bytes=actual,
                             sectors=(actual + SECTOR - 1) // SECTOR, sha256=expected_hash))
    return verified


def cd_r_budget(first_lba, recorded_sectors, capacity):
    # Include session spacing and recorded padding, not just the ISO volume.
    end = first_lba + recorded_sectors
    if capacity <= 0:
        raise ValueError("CD-R sector capacity must be positive")
    if end > capacity:
        raise ValueError(f"CD-R exceeds {capacity} sectors by {end-capacity}")
    return {"end_lba_exclusive": end, "capacity_sectors": capacity,
            "free_sectors": capacity-end}


def mkdcdisc_data_track(stream, dump):
    from mkdcdisc_track import audio_data_geometry

    recorded = DataTrack(stream, *audio_data_geometry(stream))
    pvd = next(recorded.chunks(recorded.first_lba + 16, SECTOR))
    if pvd[:7] != b"\x01CD001\x01":
        raise ValueError("CDI data session has no ISO9660 primary descriptor")
    volume_sectors = both_endian(pvd, 80, 4)
    if volume_sectors > recorded.sectors:
        raise ValueError("CDI ISO volume exceeds its data session")
    track = DataTrack(stream, recorded.offset, recorded.stride,
                      recorded.first_lba, volume_sectors)

    if dump:
        with dump.open("rb") as file:
            if os.fstat(file.fileno()).st_size != track.sectors * SECTOR:
                raise ValueError("ISO dump length differs from the CDI volume")
            for index, payload in enumerate(track.chunks(track.first_lba, track.sectors * SECTOR)):
                if payload != file.read(SECTOR):
                    raise ValueError(f"ISO dump differs from CDI data at volume sector {index}")
    return track


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--compile-report", type=Path,
                        help="check resident scene assets and native texture exclusions")
    parser.add_argument("--track-offset", type=int, default=0,
                        help="byte offset of first sector user data in the image")
    parser.add_argument("--sector-stride", type=int, choices=(2048, 2336, 2352), default=2048)
    parser.add_argument("--first-lba", type=int, default=0,
                        help="absolute ISO LBA represented by the first supplied sector")
    parser.add_argument("--track-sectors", type=int,
                        help="recorded size of the supplied data track in sectors")
    parser.add_argument("--mkdcdisc-cdi", action="store_true",
                        help="read track geometry from mkdcdisc's Audio/Data CDI footer")
    parser.add_argument("--cd-r-sectors", type=int,
                        help="reject CDI if the final track ends beyond this sector budget")
    parser.add_argument("--iso-dump", type=Path,
                        help="compare every user-data sector with this mkdcdisc -I ISO dump")
    parser.add_argument("--overlay-project", type=Path,
                        help="package report for the selected SDK overlay project")
    parser.add_argument("--sdk", type=Path,
                        help="accepted SDK containing the overlay package verifier")
    args = parser.parse_args()
    try:
        manifest = json.loads(args.manifest.read_text())
        if args.compile_report:
            verify_scene(manifest, json.loads(args.compile_report.read_bytes()))
        with args.image.open("rb") as stream:
            if args.cd_r_sectors is not None:
                if not args.mkdcdisc_cdi:
                    raise ValueError("--cd-r-sectors requires --mkdcdisc-cdi")
                from mkdcdisc_track import audio_data_geometry
                _, _, first, recorded = audio_data_geometry(stream)
                budget = cd_r_budget(first, recorded, args.cd_r_sectors)
            if args.mkdcdisc_cdi:
                if (args.track_offset or args.sector_stride != SECTOR or
                        args.first_lba or args.track_sectors is not None):
                    raise ValueError("CDI geometry comes from the footer")
                track = mkdcdisc_data_track(stream, args.iso_dump)
            else:
                if args.iso_dump:
                    raise ValueError("--iso-dump requires --mkdcdisc-cdi")
                track = DataTrack(stream, args.track_offset, args.sector_stride,
                                  args.first_lba, args.track_sectors)
            result = verify(track, manifest)
            report = {"files": result, "verified_bytes": sum(r["bytes"] for r in result)}
            if args.cd_r_sectors is not None:
                report["cd_r"] = budget
            if args.mkdcdisc_cdi:
                report["track"] = {"first_lba": track.first_lba, "user_data_offset": track.offset,
                                   "sector_stride": track.stride, "sectors": track.sectors,
                                   "dump_compared": bool(args.iso_dump)}
            if args.overlay_project:
                if not args.sdk:
                    raise ValueError("provide --sdk with --overlay-project")
                from overlay_disc_layout import verify_members
                project = json.loads(args.overlay_project.read_text())
                report["overlays"] = verify_members(track, manifest, result, project, args.sdk)
            elif any("overlay_member" in row or row["path"].casefold().endswith(".dco")
                     for row in manifest["files"]):
                raise ValueError("provide --overlay-project for staged overlay members")
    except (ValueError, OSError, KeyError, TypeError, ImportError) as error:
        parser.exit(1, f"Disc layout rejected: {error}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
