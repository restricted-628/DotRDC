"""Use the SDK's strip planner offline, keeping DotRDC's own vertex and skin tables."""
from collections import Counter
from itertools import groupby
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def triangles(strips):
    for strip in strips:
        for i in range(len(strip)-2):
            a, b, c = strip[i:i+3]
            yield (b, a, c) if i & 1 else (a, b, c)


def oriented(strips):
    # Cyclic rotations preserve winding. Do not collapse coincident faces.
    return Counter(min((a,b,c), (b,c,a), (c,a,b)) for a,b,c in triangles(strips))


def plan(converter, positions, strips):
    # The SDK sees one OBJ position per unique reference. The reference
    # includes the original index (normal, material, joint) AND exact UV bits.
    # Only the resulting topology comes back; never round-trip vertex data.
    corners = dict.fromkeys(c for strip in strips for c in strip)
    ids = {c:i for i,c in enumerate(corners, 1)}
    lines = []
    for corner in corners:
        index, = struct.unpack_from('<H', corner)
        lines.append('v %.9g %.9g %.9g' % positions[index])
    for face in triangles(strips):
        lines.append('f %d %d %d' % tuple(ids[c] for c in face))
    with TemporaryDirectory() as tmp:
        obj = Path(tmp)/'run.obj'
        obj.write_text('\n'.join(lines)+'\n')
        pb = obj.with_suffix('.p')
        subprocess.run([converter, obj, obj.with_suffix('.v'), pb], check=True,
                       stdout=subprocess.DEVNULL)
        data = pb.read_bytes()
    refs = list(corners)
    words = struct.unpack(f'<{len(data)//2}H', data)
    # One untextured position-only material, then one or more strip records.
    at = 4
    result = []
    while at < len(words)-1:
        kind, size, count = words[at:at+3]
        end = at+2+size
        at += 3
        if kind != 64 or not count or end >= len(words):
            raise ValueError('invalid SDK topology record')
        for _ in range(count):
            n = words[at]
            at += 1
            if not 3 <= n <= 32767 or at+n > end:
                raise ValueError('invalid SDK strip length')
            result.append(tuple(refs[x] for x in words[at:at+n]))
            at += n
        if at != end:
            raise ValueError('invalid SDK strip extent')
    if words[at:] != (255,) or oriented(result) != oriented(strips):
        raise ValueError('arena strip conversion changed oriented corners')
    return result if len(result) < len(strips) else strips


def records(model, polygon):
    at = 0
    for draw in model['draws']:
        textured = draw['texture'] is not None
        width = 10 if textured else 2
        head = at + (12 if textured else 8)
        kind, flags, size, strips, count = struct.unpack_from('<BBHHH', polygon, head)
        if (kind != (84 if textured else 64) or strips != 1 or count != draw['corners']
                or size != 2+count*width//2):
            raise ValueError('unexpected arena polygon format')
        end = head+8+count*width
        strip = tuple(polygon[i:i+width] for i in range(head+8, end, width))
        # Only smooth, opaque, rigid surfaces. Keep cutouts, alpha, flat
        # shading and degenerates in place, including their original state.
        eligible = (flags == 0x90 and draw['section'] == 2 and not draw['weighted']
                    and not draw.get('blend_enabled') and all(
                        len({c[:2] for c in face}) == 3 for face in triangles([strip])))
        key = (polygon[at:head+2], draw['binding'], draw['material']) if eligible else None
        yield key, strip, polygon[at:end]
        at = end
    if polygon[at:] != b'\xff\x00':
        raise ValueError('invalid arena polygon terminator')


def emit_batch(output, state, strips):
    # Chunk has a 14-bit strip count and a 16-bit word count. Reuse the
    # material and sampler even when the authored strips already win.
    count = 0
    for strip in strips:
        corners = b''.join(strip)
        words = 1 + len(corners)//2
        if words >= 0xffff:
            raise ValueError("Chunk strip exceeds record limit")
        if not count or count == 0x3fff or size+words > 0xffff:
            output.extend(state)
            header = len(output)
            output.extend(bytes(4))
            count, size = 0, 1
        count += 1
        size += words
        struct.pack_into('<HH', output, header, size, count)
        output.extend(struct.pack('<H', len(strip)))
        output.extend(corners)


def optimize(converter, model, vertex, polygon):
    # prepare_battle_fields admits fewer than 12,000 vertices (one block).
    if struct.unpack_from('<HHHH', vertex) != (34, 1+3*model['vertices'], 0, model['vertices']):
        raise ValueError('unexpected arena vertex block')
    positions = list(struct.iter_unpack('<3f', vertex[8:-4]))
    output = bytearray()
    saved = 0
    for key, run in groupby(records(model, polygon), key=lambda r:r[0]):
        rows = list(run)
        if not key or len(rows) == 1:
            for _, _, original in rows:
                output.extend(original)
            continue
        trial = plan(converter, positions, [r[1] for r in rows])
        saved += len(rows)-len(trial)
        emit_batch(output, key[0], trial)
    output.extend(b'\xff\x00')
    return bytes(output), saved
