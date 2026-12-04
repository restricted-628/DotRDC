#!/usr/bin/env python3
"""Pack verified, offline-cooked DotRDC data members into original-stem AFS files."""

import argparse
import hashlib
import json
import re
import struct
import tempfile
from pathlib import Path, PurePosixPath

SECTOR = 2048
LIMIT = (1 << 31) - 1  # KOS named-file length/seek contract
OVERLAYS = {"DATA/BMODULE.MRG", "DATA/CMODULE.MRG", "DATA/MMODULE.MRG"}
INVENTORY = Path(__file__).resolve().parents[3] / "disc_files.txt"
CHUNK = 64 * 1024


def align(size):
    return (size + SECTOR - 1) & -SECTOR


def inventory():
    result = {}
    for line in INVENTORY.read_text().splitlines():
        parts = line.split()
        if len(parts) != 3 or not parts[2].endswith(".MRG"):
            continue
        lba, size, name = parts
        if not re.fullmatch(r"(?:[A-Z0-9_]+/)+[A-Z0-9_]+\.MRG", name) or name in result:
            raise ValueError(f"invalid source inventory path: {name}")
        result[name] = (int(lba), int(size))
    if not OVERLAYS <= result.keys():
        raise ValueError("source inventory lacks the executable archive groups")
    return result


def sha256(value):
    if not isinstance(value, str) or not re.fullmatch("[0-9a-f]{64}", value):
        raise ValueError("expected a lower-case SHA-256 digest")
    return value


def payload_path(root, value):
    rel = PurePosixPath(value)
    if rel.is_absolute() or ".." in rel.parts:
        raise ValueError(f"cooked input must stay under its manifest root: {value}")
    result = root.joinpath(*rel.parts).resolve(strict=True)
    if not result.is_relative_to(root) or not result.is_file():
        raise ValueError(f"invalid cooked input file: {value}")
    return result


def prepare(entries, root, logical_bytes):
    if not entries:
        raise ValueError("an archive needs at least one member")
    rows = []
    for item in entries:
        size = item["bytes"]
        if type(size) is not int or not 0 < size <= LIMIT:
            raise ValueError("invalid cooked member size")
        path = payload_path(root, item["file"])
        if path.suffix.upper() in {".MRG", ".AFS", ".DCO", ".ISO", ".CDI", ".ELF"}:
            raise ValueError("use cooked data members, not nested archives or executables")
        kind = item["kind"]
        if not isinstance(kind, str) or not re.fullmatch("[a-z][a-z0-9_-]{0,31}", kind):
            raise ValueError("invalid cooked member kind")
        offset, old_size = item["source_offset"], item["source_bytes"]
        if (type(offset) is not int or type(old_size) is not int or offset < 0
                or old_size <= 0 or offset + old_size > logical_bytes):
            raise ValueError("provenance range is outside the original archive")
        rows.append((path, dict(kind=kind, bytes=size, sha256=sha256(item["sha256"]),
                                source_offset=offset, source_bytes=old_size,
                                source_sha256=sha256(item["source_sha256"]))))
    return rows


def pack(destination, rows):
    cursor = align(16 + 8 * len(rows))
    if cursor > LIMIT:
        raise ValueError("AFS directory exceeds KOS file length limit")
    table = bytearray(cursor)
    struct.pack_into("<4sI", table, 0, b"AFS\0", len(rows))
    for ordinal, (_, row) in enumerate(rows):
        end = cursor + align(row["bytes"])
        if end > LIMIT:
            raise ValueError("AFS payload exceeds KOS file length limit")
        struct.pack_into("<II", table, 8 + 8 * ordinal, cursor, row["bytes"])
        row.update(ordinal=ordinal, offset=cursor)
        cursor = end

    archive = hashlib.sha256()
    with destination.open("xb") as out:
        def emit(data):
            out.write(data)
            archive.update(data)

        emit(table)
        for path, row in rows:
            digest = hashlib.sha256()
            with path.open("rb") as src:
                left = row["bytes"]
                while left:
                    data = src.read(min(CHUNK, left))
                    if not data:
                        raise ValueError(f"short cooked member: {path.name}")
                    emit(data)
                    digest.update(data)
                    left -= len(data)
                if src.read(1) or digest.hexdigest() != row["sha256"]:
                    raise ValueError(f"wrong cooked size or digest: {path.name}")
            emit(bytes(align(row["bytes"]) - row["bytes"]))
    return dict(bytes=cursor, sha256=archive.hexdigest(), members=[row for _, row in rows])


def build(manifest, output, *, partial=False):
    sources = inventory()
    raw = manifest.read_bytes()
    spec = json.loads(raw)
    if spec["schema"] != "dotrdc-data-afs-input-v1":
        raise ValueError("unsupported data AFS manifest")
    rows = {row["source"]: row["members"] for row in spec["archives"]}
    required = sources.keys() - OVERLAYS
    if (not rows or len(rows) != len(spec["archives"]) or rows.keys() - required
            or (not partial and required - rows.keys())):
        raise ValueError("expected one cooked manifest per original non-executable MRG")
    root = manifest.parent.resolve()
    prepared = {name: prepare(entries, root, sources[name][1]) for name, entries in rows.items()}
    output = output.resolve()
    if output.exists():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory(prefix=".dotrdc-afs-", dir=output.parent) as work:
        stage = Path(work) / "stage"
        stage.mkdir()
        archives = []
        for name in sorted(prepared):
            target = name[:-4] + ".AFS"
            dest = stage / target
            dest.parent.mkdir(exist_ok=True, parents=True)
            row = pack(dest, prepared[name])
            lba, size = sources[name]
            row.update(source=name, source_lba=lba, source_bytes=size, path="/cd/" + target)
            archives.append(row)
        receipt = dict(schema="dotrdc-data-afs-v1", manifest_sha256=hashlib.sha256(raw).hexdigest(),
                       complete=not (required - rows.keys()), missing=sorted(required - rows.keys()),
                       archives=archives)
        (stage / "data-afs.json").write_text(json.dumps(receipt, indent=2) + "\n")
        stage.rename(output)
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path, help="new staged directory")
    parser.add_argument("--allow-partial", action="store_true", help="development images only")
    args = parser.parse_args()
    try:
        receipt = build(args.manifest, args.output, partial=args.allow_partial)
    except (OSError, ValueError, KeyError, TypeError, struct.error) as error:
        parser.exit(1, f"pack-data-afs: {error}\n")
    print(f"{len(receipt['archives'])} archives; complete={receipt['complete']}")


if __name__ == "__main__":
    main()
