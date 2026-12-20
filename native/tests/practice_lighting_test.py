#!/usr/bin/env python3
"""Check offline lighting and the serialized terrain color records."""
import json
import struct
import subprocess
import sys
from pathlib import Path

out = Path(sys.argv[1]).resolve()
# Direction normalization, back-facing ambient, channel saturation and alpha.
rows = [
    (0, 1, 0, 0, 0, 0, .5, .25, 1, 1),
    (0, -1, 0, .25, .5, .75, 1, 1, 1, .5),
    (0, 1, 0, .5, .5, .5, 2, 2, 2, 1),
]
data = struct.pack('<3f', 0, 2, 0) + b''.join(struct.pack('<10f', *r) for r in rows)
result = subprocess.check_output([str(out / 'bake-practice-lighting')], input=data)
assert struct.unpack('<3I', result) == (0xff8040ff, 0x804080bf, 0xffffffff)
# A partial record must not silently produce a valid asset.
bad = subprocess.run([str(out / 'bake-practice-lighting')], input=data + b'\0',
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
assert bad.returncode != 0
report = json.loads((out / 'practice-provenance.json').read_text())
assert report['lighting']['models'] == [i for i, source in enumerate(report['sources']) if source['file'] == 'DATA/MODEL.MRG']
total = 0
for model in report['models']:
    if not model['lighting_baked']:
        continue
    blob = (out / 'disc' / model['path'][4:]).read_bytes()
    end = 8 + model['vertex_words'] * 4
    offset = 8
    colors = []
    while offset < end - 4:
        tag, count = struct.unpack_from('<2I', blob, offset)
        assert tag & 255 == 35  # XYZ_ARGB, not runtime normals.
        count >>= 16
        assert tag >> 16 == 1 + 4 * count
        for i in range(count):
            colors.append(struct.unpack_from('<I', blob, offset + 20 + i * 16)[0])
        offset += 8 + count * 16
    assert offset == end - 4 and struct.unpack_from('<I', blob, offset)[0] == 255
    assert len(colors) == model['vertices']
    if model['path'].split('/')[-1].startswith('PRFIELD'):assert len(set(colors)) > 1
    assert any(c & 0xffffff != 0xffffff for c in colors)
    total += len(colors)
print('DOTR OFFLINE LIGHTING PASS colored_vertices=', total,
      'normalization=1 saturation=1 alpha=1 truncated_input_rejected=1')
