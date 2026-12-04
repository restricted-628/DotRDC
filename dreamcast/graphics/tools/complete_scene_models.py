"""Complete the native MODEL catalogue while preserving admitted AFS ordinals.

SzModel_LoadMerge and SzModel_Entry retain ownership of slot selection.
Catalogue membership records a source object and does not activate a draw.
"""
import argparse
import json
import os
import shutil
import struct
from pathlib import Path
from tempfile import TemporaryDirectory

from cook_practice import ELF, MODEL, Payloads, convert
from monster_inventory import Iso, digest, extent, image_reader
from practice_afs import emit


TITLE_PACKAGE_SHA = 'c3d71bc749c007dfd819a49228a3ea4b125211476e4df551ae6cec247a9ac788'
TITLE_ORDINAL = 36
LEADER_BASES = (39, 60)


def load(path):
    return json.loads(path.read_bytes())


def original_members(read, archive):
    """Yield physical extents in original order, including unbound slots."""
    def u32(address):
        return struct.unpack('<I', read(address, 4))[0]

    for ordinal in range(81):
        start, end = struct.unpack('<II', read(0x292a50 + 4 * ordinal, 8))
        if ordinal < LEADER_BASES[0]:
            first_slot = u32(0x292ca0 + 4 * ordinal)
            count = u32(0x292de0 + 4 * ordinal)
            table = u32(0x292e80 + 4 * ordinal)
            offsets = struct.unpack(f'<{count}I', read(table, 4 * count))
        else:
            first_slot = 5 + int(ordinal >= LEADER_BASES[1])
            offsets = (0,)
        if not offsets or offsets[0] != 0:
            raise ValueError(f'invalid subindex table in MODEL row {ordinal}')
        for i, (a, b) in enumerate(zip(offsets, (*offsets[1:], end - start))):
            src = extent(archive, start + a, b - a)
            yield ordinal, i, first_slot + i, start + a, src


def import_payloads(batch, members, pool):
    for member in members:
        path = batch / member['file']
        if path.resolve().parent != (batch / 'payload').resolve():
            raise ValueError('prepared member is outside the expected content directory')
        data = path.read_bytes()
        identity = member['sha256']
        if len(data) != member['bytes'] or digest(data) != identity:
            raise ValueError('changed prepared member')
        dest = pool.path / identity
        if not dest.exists():
            try:
                os.link(path, dest)
            except OSError:
                shutil.copyfile(path, dest)
            pool.sizes[identity] = len(data)


def append_members(stage, spec, models):
    """Bind new ranges after the sealed prefix, reusing equal typed payloads."""
    emit(stage, models)
    fresh, = load(stage / 'data-afs-input.json')['archives']
    members = spec['members']
    indices = {(m['kind'], m['sha256']): i for i, m in enumerate(members)}
    mapping = []
    for member in fresh['members']:
        key = member['kind'], member['sha256']
        if key not in indices:
            indices[key] = len(members)
            members.append(member)
        mapping.append(indices[key])

    def rebind(value):
        if isinstance(value, list):
            for item in value:
                rebind(item)
        elif isinstance(value, dict):
            if 'afs_ordinal' in value:
                value['afs_ordinal'] = mapping[value['afs_ordinal']]
            else:
                for item in value.values():
                    rebind(item)
    rebind(models)


def title_inputs(title):
    ranges = load(title / 'ranges.json')
    data = (title / 'TROSES.BIN').read_bytes()
    if digest(data) != TITLE_PACKAGE_SHA or ranges['package_sha256'] != TITLE_PACKAGE_SHA:
        raise ValueError('unexpected title crystal package')
    geometry = extent(data, ranges['geometry_offset'], ranges['geometry_bytes'])
    if digest(geometry) != ranges['geometry_sha256']:
        raise ValueError('title geometry mismatch')
    for source in ranges['sources']:
        pixels = extent(data, source['texture_offset'], source['texture_bytes'])
        if digest(pixels) != source['texture_sha256']:
            raise ValueError('title texture mismatch')
        for kind in ('vertex', 'polygon', 'skin', 'material'):
            desc = source[kind]
            if digest(extent(geometry, desc['offset'], desc['bytes'])) != desc['sha256']:
                raise ValueError(f'title {kind} mismatch')
    return ranges, data


def complete(iso_path, batch, title, output):
    if output.exists():
        raise FileExistsError(output)
    with iso_path.open('rb') as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find('SLUS_205.15'))
        archive = iso.read(*iso.find('DATA/MODEL.MRG'))
    if digest(elf) != ELF or digest(archive) != MODEL:
        raise ValueError('unexpected retail source')
    read = image_reader(elf)
    old = load(batch / 'manifest.json')
    if old['source_elf_sha256'] != ELF or old['source_model_archive_sha256'] != MODEL:
        raise ValueError('batch refers to a different original')
    inputs = load(batch / 'data-afs-input.json')
    spec, = [a for a in inputs['archives'] if a['source'] == 'DATA/MODEL.MRG']
    rows = [m for m in old['models'] if m['archive'] == 'MODEL']
    existing = {(m['ordinal'], m['subindex']): m for m in rows}
    if len(existing) != len(rows):
        raise ValueError('duplicate prior MODEL identity')
    title_map, roses = title_inputs(title)
    group_info = struct.unpack('<28H', read(0x292ba0, 56))
    selectors = [
        dict(group=group, selection=i, ordinal=group_info[4 * group + 2] + i)
        for group, sets in enumerate((22, 1, 10, 5, 5, 5, 1)) for i in range(sets)
    ]

    with TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp) / 'scene'
        stage.mkdir()
        pool = Payloads(stage)
        import_payloads(batch, spec['members'], pool)
        new = []
        crystals = []
        for ordinal, i, slot, offset, src in original_members(read, archive):
            sha = digest(src)
            prior = existing.pop((ordinal, i), None)
            if prior is not None:
                if prior['source_sha256'] != sha or prior['source_offset'] != offset:
                    raise ValueError('changed source of an existing member')
                continue
            row = dict(archive='MODEL', ordinal=ordinal, subindex=i, slot=slot,
                       source_offset=offset, source_bytes=len(src), source_sha256=sha)
            if ordinal == TITLE_ORDINAL:
                entry, = [s for s in title_map['sources'] if s['slot'] == slot]
                if digest(src[:entry['source_bytes']]) != entry['sha256'] or entry['source_offset'] != offset:
                    raise ValueError('title model source span mismatch')
                row.update(role='title-crystal', crystal=entry)
                crystals.append(row)
                continue
            row['role'] = 'merged-scene'
            if ordinal >= LEADER_BASES[0]:
                side = int(ordinal >= LEADER_BASES[1])
                row.update(role='leader', leader_value=100 * side + ordinal - LEADER_BASES[side])
            try:
                row.update(convert(src, pool))
            except (ValueError, IndexError, KeyError, struct.error) as exc:
                raise ValueError(f'MODEL ordinal {ordinal} member {i}: {exc}') from exc
            new.append(row)
        if existing or len(crystals) != 2:
            raise ValueError('unexpected prior catalogue or title group')

        append_members(stage, spec, new)
        start, end = struct.unpack('<II', read(0x292a50 + 4 * TITLE_ORDINAL, 8))
        package = pool.put(roses)
        package['afs_ordinal'] = len(spec['members'])
        spec['members'].append(dict(kind='title-crystals', file='payload/' + package['sha256'],
            bytes=package['bytes'], sha256=package['sha256'], source_offset=start,
            source_bytes=end-start, source_sha256=digest(archive[start:end])))
        for row in crystals:
            row['sealed_package'] = package
        rows.extend(new)
        rows.extend(crystals)
        meta = dict(version=1, source_elf_sha256=ELF, source_model_archive_sha256=MODEL,
                    rows=sorted(rows, key=lambda r: (r['ordinal'], r['subindex'])),
                    merge_selectors=selectors, title_package_ranges=title_map,
                    payload_bytes=sum(pool.sizes.values()), payload_count=len(pool.sizes))
        (stage / 'scene-models.json').write_text(json.dumps(meta, sort_keys=True, separators=(',', ':')) + '\n')
        spec = dict(schema=inputs['schema'], archives=[spec])
        (stage / 'data-afs-input.json').write_text(json.dumps(spec, sort_keys=True, indent=2) + '\n')
        stage.rename(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('iso', 'batch', 'title', 'output'):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    complete(args.iso, args.batch, args.title, args.output)
