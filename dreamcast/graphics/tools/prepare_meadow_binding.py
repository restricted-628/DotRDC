"""Generate the native map-0 meadow read plan from the final authored MODEL.AFS."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from cook_practice import ELF, MODEL


def generate(manifest, receipt, archive):
    book = json.loads(manifest.read_bytes())
    if (book['source_elf_sha256'], book['source_model_archive_sha256']) != (ELF, MODEL):
        raise ValueError('unexpected original input')
    selector, = [s for s in book['merge_selectors'] if (s['group'], s['selection']) == (6, 0)]
    model, = [r for r in book['rows'] if (r['ordinal'], r['subindex']) == (selector['ordinal'], 7)]
    if (model['slot'], model['role'], model['source_sha256']) != (
        81, 'terrain', 'a700d841da8c5d3782660809867d5322b730200fe7009035b84871f1cdee64a0'
    ):
        raise ValueError('unexpected source model')
    package, = [a for a in json.loads(receipt.read_bytes())['archives'] if a['source'] == 'DATA/MODEL.MRG']
    image = archive.read_bytes()
    if (package['path'] != '/cd/DATA/MODEL.AFS' or len(image) != package['bytes']
            or hashlib.sha256(image).hexdigest() != package['sha256']):
        raise ValueError('sealed MODEL.AFS and receipt disagree')
    if struct.unpack_from('<4sI', image) != (b'AFS\0', len(package['members'])):
        raise ValueError('invalid AFS directory')
    surface, = model['surfaces']
    layout = surface['layout']
    if (layout['format'], layout['width'], layout['height']) != ('twiddled-argb1555', 128, 64):
        raise ValueError('unexpected meadow surface layout')
    if model['motions'] or surface['motion'] or any(d['weighted'] for d in model['draws']):
        raise ValueError('unexpected dynamic meadow input')

    roles = [('field-cache', model['field_cache'])]
    roles += [(s, model['streams'][s]) for s in ('skin', 'material', 'skeleton')]
    roles.append(('surface', surface['payload']))
    lines = [f'static const unsigned meadow_package_bytes = {len(image)}u;',
             'static const dotr_model_extent_t meadow_extents[] = {']
    for kind, ref in roles:
        ordinal = ref['afs_ordinal']
        row = package['members'][ordinal]
        start, size = struct.unpack_from('<II', image, 8 + 8 * ordinal)
        stored = (size + 2047) & ~2047
        if ((start, size) != (row['offset'], row['bytes']) or start % 2048 or start + stored > len(image)
                or row['kind'] != kind or row['ordinal'] != ordinal or size != ref['bytes']
                or hashlib.sha256(image[start:start + size]).hexdigest() != row['sha256']
                or row['sha256'] != ref['sha256'] or any(image[start + size:start + stored])):
            raise ValueError(f'invalid {kind} extent in final archive')
        if kind == 'skin':
            vertices = list(struct.iter_unpack('<4H6h', image[start:start + size]))
            if len(vertices) != 89 or any(v[0] >= 4 or v[1:4] != (1, 1, 4096) for v in vertices):
                raise ValueError('unqualified meadow skin layout')
        if kind == 'material' and size != 4 * 48:
            raise ValueError('unexpected meadow material span')
        values = ','.join(f'0x{x:02x}' for x in bytes.fromhex(ref['sha256']))
        lines.append(f'    {{{start}u,{size}u,{stored}u,{{{values}}}}},')
    return '\n'.join([*lines, '};', ''])


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    for key in ('manifest', 'receipt', 'archive', 'header'):
        args.add_argument(key, type=Path)
    a = args.parse_args()
    a.header.write_text(generate(a.manifest, a.receipt, a.archive))
