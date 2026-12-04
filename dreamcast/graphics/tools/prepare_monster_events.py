"""Cook each monster's native CMOT inputs and bounded animation sound cue table."""
import argparse
import json
import math
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from cook_practice import MONSTER, Payloads
from monster_inventory import Iso, digest, extent, words


def camera(source):
    magic, _, length, frames = words(source, 0, 4)
    if magic != 0x544f4d43 or length != len(source) or not frames:
        raise ValueError('invalid camera header')
    channels = struct.unpack_from('<8H', source, 16)
    values = bytearray()
    native_table = []
    for i, width in enumerate((3, 3, 1, 1)):
        offset, count = channels[2*i:2*i+2]
        stride = 4 * (width + 1)
        keys = extent(source, 32 + 8 * offset, count * stride)
        if not count or len(values) // 8 > 65535:
            raise ValueError('invalid camera key count or offset')
        native_table.extend((len(values) // 8, count))
        for key in struct.iter_unpack('<I' + 'f' * width, keys):
            if not all(map(math.isfinite, key[1:])):
                raise ValueError('nonfinite camera input')
        values.extend(keys)
    # The game uses the original CMOT ABI: channel offsets in units of eight
    # from the end of the header. Rebuild them from the cooked channel spans.
    return struct.pack('<4I8H', magic, 0, 32 + len(values), frames, *native_table) + values


def prepare(iso_path, manifest, output):
    if output.exists():
        raise FileExistsError(output)
    meta = json.loads(manifest.read_bytes())
    if meta['source_monster_archive_sha256'] != MONSTER:
        raise ValueError('wrong monster catalogue')
    models = [r for r in meta['models'] if r['archive'] == 'MONSTER']
    if [m['ordinal'] for m in models] != list(range(683)):
        raise ValueError('expected complete monster catalogue')
    with iso_path.open('rb') as stream, TemporaryDirectory(dir=output.parent) as tmp:
        iso = Iso(stream)
        base, total = iso.find('DATA/MONSTER.MRG')
        if total != 683 << 20:
            raise ValueError('unexpected archive size')
        stage = Path(tmp)/'cameras'
        stage.mkdir()
        pool = Payloads(stage)
        rows = []
        cues = []
        for model in models:
            slot = model['ordinal']
            stream.seek(base * 2048 + (slot << 20))
            source = stream.read(1 << 20)
            if digest(source) != model['source_sha256']:
                raise ValueError(f'changed original slot {slot}')
            _, flags, _, at = words(source, 0, 4)
            if flags & 0x700:
                raise ValueError('additional pretexture inputs require a new binding')
            for bit in range(8):
                if flags & (1 << bit):
                    magic, length = words(source, at, 2)
                    if magic != 0x1a544f4d or length < 28:
                        raise ValueError('invalid preceding MOT')
                    extent(source, at, length)
                    at += length
            for bit in range(11, 19):
                if flags & (1 << bit):
                    magic, _, length = words(source, at, 3)
                    if magic != 0x324852 or length < 96:
                        raise ValueError('invalid preceding RH2')
                    extent(source, at, length)
                    at += length
            for bit in (19, 20):
                if flags & (1 << bit):
                    length, = words(source, at + 8, 1)
                    data = extent(source, at, length)
                    native = camera(data)
                    rows.append(dict(slot=slot, selector=bit, source_offset=(slot << 20) + at,
                                     source_bytes=length, source_sha256=digest(data),
                                     payload=pool.put(native)))
                    at += (length + 15) & ~15
            if flags & (1 << 21):
                start = at
                # SzModel_ReqSE reads four bytes per entry, stops before
                # kind 15, and can consume at most 64 entries.
                for _ in range(64):
                    key, code = struct.unpack('<HH', extent(source, at, 4))
                    at += 4
                    if key & 15 == 15:
                        break
                data = extent(source, start, at - start)
                cues.append(dict(slot=slot, source_offset=(slot << 20) + start,
                                 source_bytes=len(data), source_sha256=digest(data),
                                 payload=pool.put(bytes(data))))
        book = dict(version=1, source=MONSTER, cameras=rows, sound_cues=cues)
        (stage/'events.json').write_text(json.dumps(book, sort_keys=True, separators=(',', ':'))+'\n')
        stage.rename(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('iso', 'manifest', 'output'):
        parser.add_argument(key, type=Path)
    a = parser.parse_args()
    prepare(a.iso, a.manifest, a.output)
