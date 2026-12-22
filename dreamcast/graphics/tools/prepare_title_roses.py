"""Emit geometry spans for the checked two-rose pack. No payload is embedded."""
import argparse
import json
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('manifest', type=Path)
parser.add_argument('header', type=Path)
args = parser.parse_args()
manifest = json.loads(args.manifest.read_text())
size = manifest['geometry_bytes']
rows = manifest['sources']
if [r['slot'] for r in rows] != [34,35] or manifest['yaw']['bytes'] != 402:
    raise ValueError('title model layout')
lines = [f'enum {{ geometry_size = {size}, yaw_offset = {manifest["yaw"]["offset"]} }};',
         'static const unsigned short offsets[2][4] = {']
for row in rows:
    offsets = []
    for kind, length in [('vertex',84), ('polygon',202), ('skin',120), ('material',48)]:
        entry = row[kind]
        offset = entry['offset']
        if entry['bytes'] != length or offset % 4 or not 0 <= offset <= size - length:
            raise ValueError(kind)
        offsets.append(str(offset))
    lines.append('    {' + ', '.join(offsets) + '},')
if not 0 <= manifest['yaw']['offset'] <= size-402 or manifest['yaw']['offset'] % 2 or size>65535:
    raise ValueError('title motion extent')
args.header.write_text('\n'.join([*lines, '};', '']))
