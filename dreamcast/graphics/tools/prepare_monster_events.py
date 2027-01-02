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
        # Physical monster 7 has three empty eye records between keys 387
        # and 391. Remove only interior blank records before binary search.
        if count > 2:
            keys = b"".join(keys[j:j+stride] for j in range(0, len(keys), stride)
                            if j == 0 or j == len(keys)-stride or any(keys[j:j+stride]))
            count = len(keys) // stride
        native_table.extend((len(values) // 8, count))
        previous = -1
        for key in struct.iter_unpack('<I' + 'f' * width, keys):
            if key[0] <= previous:
                raise ValueError('unordered camera keys')
            previous = key[0]
            if not all(map(math.isfinite, key[1:])):
                raise ValueError('nonfinite camera input')
        values.extend(keys)
    # The game uses the original CMOT ABI: channel offsets in units of eight
    # from the end of the header. Rebuild them from the cooked channel spans.
    return struct.pack('<4I8H', magic, 0, 32 + len(values), frames, *native_table) + values


def event_ranges(source):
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
    cameras = {}
    for bit in (19, 20):
        if flags & (1 << bit):
            length, = words(source, at + 8, 1)
            cameras[bit] = (at, extent(source, at, length))
            at += (length + 15) & ~15
    start = at
    if flags & (1 << 21):
        for _ in range(64):
            key, _ = struct.unpack('<HH', extent(source, at, 4))
            at += 4
            if key & 15 == 15:
                break
    return cameras, start, extent(source, start, at - start)


def cook_cues(iso, base, output):
    from hashlib import sha256
    check = sha256()
    # Keep the two moves together. Only the combatants need their tracks.
    tracks = output.parent / "actor-cameras"
    tracks.mkdir(exist_ok=True)
    offsets, entries = [0], []
    for physical in range(683):
        source = iso.read(base + 512 * physical, 1 << 20)
        check.update(source)
        cameras, _, cues = event_ranges(source)
        first = camera(cameras[19][1])
        second = camera(cameras[20][1]) if 20 in cameras else b""
        # The unused second CMOT header word stays zero. A leading pair
        # of offsets keeps each track 16-byte aligned and absent moves null.
        offset = (16 + len(first) + 15) & ~15
        payload = struct.pack("<4I", 16, offset if second else 0, 0, 0) + first
        payload = payload.ljust(offset, b"\0") + second
        (tracks / str(physical)).write_bytes(payload.ljust((len(payload)+2047) & ~2047, b"\0"))
        groups = {}
        for key, code in struct.iter_unpack('<HH', cues):
            kind, frame = key & 15, key >> 4
            if kind == 15:
                break
            if frame >= 1024 or code & 0x7fe0:
                raise ValueError(f'unrepresentable cue on monster {physical}')
            groups.setdefault(kind, []).append(frame << 6 | (code >> 15) << 5 | (code & 31))
        # One clip at a time. Preserve source order, even for overlapping
        # frames and non-monotonic timestamps within a clip.
        for kind, values in groups.items():
            entries.append(kind << 8 | len(values))
            entries.extend(values)
        offsets.append(len(entries))
    if check.hexdigest() != MONSTER or len(entries) > 65535:
        raise ValueError('unexpected monster cue catalogue')
    lines = []
    for name, values in [('actor_cue_offsets', offsets), ('actor_cues', entries)]:
        lines.append('static const uint16_t ' + name + '[] = {')
        for at in range(0, len(values), 16):
            lines.append(','.join(map(str, values[at:at+16])) + ',')
        lines.append('};')
    output.write_text('\n'.join(lines) + '\n')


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
            cameras, start, data = event_ranges(source)
            for bit, (at, track) in cameras.items():
                rows.append(dict(slot=slot, selector=bit, source_offset=(slot << 20) + at,
                                 source_bytes=len(track), source_sha256=digest(track),
                                 payload=pool.put(camera(track))))
            if data:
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
