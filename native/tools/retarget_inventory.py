#!/usr/bin/env python3
"""Inventory the pinned PS2 program, disc overlays and current SH-4 link.

A named SH-4 symbol is a navigation aid. It can be a partial provider or a
placeholder. Explicitly record its name without inferring behavior coverage.
"""
import argparse
import csv
import hashlib
import json
import re
import struct
import subprocess
from bisect import bisect_right
from collections import Counter
from pathlib import Path

from extract_data import ELF_SHA
from extract_resident import PIN


def inventory(repo, target, nm):
    revision = subprocess.check_output(['git', '-C', str(repo), 'rev-parse', 'HEAD'], text=True).strip()
    if not revision.startswith(PIN):
        raise ValueError(f'Expected PS2 revision {PIN}, got {revision}')
    exe = (repo / 'assets/SLUS_205.15').read_bytes()
    if hashlib.sha256(exe).hexdigest() != ELF_SHA:
        raise ValueError('Original executable does not match the retail pin')
    config = repo / 'config'
    build = json.loads((repo / 'dk.json').read_text())
    chunks = sorted(build['chunks'])
    starts = [row[0] for row in chunks]
    stops = starts[1:] + [build['data_start']]
    if any(start >= stop for start, stop in zip(starts, stops)):
        raise ValueError('Invalid PS2 resident region boundaries')
    mapped = []
    for (start, kind, name), stop in zip(chunks, stops):
        source = repo / 'src' / (name + '.c')
        has_source = kind == 'c' and source.is_file()
        mapped.append(dict(name=name, kind=kind, address=start, bytes=stop-start,
                           source=str(source.relative_to(repo)) if has_source else None,
                           asm_directives=source.read_text().count('INCLUDE_ASM(') if has_source else None,
                           functions=[]))
    linked = subprocess.check_output([nm, '--defined-only', str(target)], text=True)
    target_functions = {line.split()[-1].removeprefix('_') for line in linked.splitlines()
                        if len(line.split()) == 3 and line.split()[1].lower() in ('t', 'w')}
    function_pattern = r'^(\w+) = (0x[0-9A-Fa-f]+);[^\n]*\btype:func\b'
    outside = []
    for name, address in re.findall(function_pattern, (config / 'symbol_addrs.txt').read_text(), re.M):
        address = int(address, 16)
        slot = bisect_right(starts, address) - 1
        function = dict(name=name, address=address, same_name_in_sh4=name in target_functions)
        if slot >= 0 and address < stops[slot]:
            mapped[slot]['functions'].append(function)
        else:
            outside.append(function)
    offsets = struct.unpack_from('<I', exe, 28)[0]
    stride, count = struct.unpack_from('<HH', exe, 42)
    segments = [struct.unpack_from('<8I', exe, offsets+i*stride) for i in range(count)]
    for row in mapped:
        start, size = row['address'], row['bytes']
        candidates = [s for s in segments if s[0] == 1 and s[2] <= start and start+size <= s[2]+s[4]]
        if len(candidates) != 1:
            raise ValueError(f"Unmapped resident code region {row['name']}")
        seg = candidates[0]
        row['elf_offset'] = seg[1] + start - seg[2]
    with (config / 'modules.tsv').open() as f:
        overlays = list(csv.DictReader(f, delimiter='\t'))
    native_catalog = json.loads((target.parent / 'overlays/overlays.json').read_text())
    native_members = {member['name'] for member in native_catalog['members']}
    for row in overlays:
        name = row['name']
        path = repo / 'assets/modules' / (name + '.mwo')
        image = path.read_bytes()
        fields = ('slot', 'entry', 'text', 'data', 'bss', 'cb_start', 'cb_end')
        original = [int(row[field], 0) for field in fields]
        if (image[:4] != b'MWo3' or list(struct.unpack_from('<7I', image, 4)) != original
                or len(image) != 128+original[2]+original[3]
                or hashlib.sha1(image).hexdigest() != row['sha1']):
            raise ValueError(f'Overlay catalog mismatch at {name}')
        source = repo / 'src/mod' / (name + '.c')
        row['source'] = str(source.relative_to(repo)) if source.is_file() else None
        row['asm_directives'] = source.read_text().count('INCLUDE_ASM(') if row['source'] else None
        row['dco_packaged'] = name in native_members and (target.parent / 'disc' / (name.upper()+'.DCO')).is_file()
    if len({row['name'] for row in overlays}) != len(overlays):
        raise ValueError('Duplicate original overlay name')
    return dict(ps2_revision=revision, ps2_sha256=ELF_SHA,
                sh4_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
                section_counts=dict(Counter(row['name'].partition('/')[0] for row in mapped)),
                resident=mapped, symbols_outside_code_map=outside, overlays=overlays)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('repo', type=Path)
    parser.add_argument('target', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--nm', default='sh-elf-nm')
    args = parser.parse_args()
    result = inventory(args.repo, args.target, args.nm)
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    resident, overlays = result['resident'], result['overlays']
    functions = sum(len(row['functions']) for row in resident)
    packaged = sum(row['dco_packaged'] for row in overlays)
    print(f'{len(resident)} code regions, {functions} named resident entry points, '
          f'{len(overlays)} verified disc overlays, {packaged} packaged DCo modules')


if __name__ == '__main__':
    main()
