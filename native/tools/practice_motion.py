"""Read RH0/MOT data offline and prepare joint palettes for native skinning.

The runtime need not walk PS2 nodes or evaluate Euler keyframes. This module
preserves source DFS track order, local influence positions, scale propagation,
the root-scale exception, and shortest-arc integer-turn interpolation.
"""
import bisect
import math
import struct
import zlib


def identity():
    return [[1., 0., 0., 0.], [0., 1., 0., 0.],
            [0., 0., 1., 0.], [0., 0., 0., 1.]]


def multiply(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4))
             for j in range(4)] for i in range(4)]


def transform(matrix, position):
    return [sum(matrix[i][j] * position[j] for j in range(3)) + matrix[i][3]
            for i in range(3)]


def rotation_blend(start, end, weight):
    start &= 65535
    end &= 65535
    if end - start > 32768:
        end -= 65536
    elif end - start < -32768:
        end += 65536
    return int(start * (1. - weight) + end * weight + .5)


class Motion:
    def __init__(self, blob):
        self.blob = blob
        magic, size, _, _, self.nodes, data, extra = struct.unpack_from('<7I', blob)
        assert magic == 0x1a544f4d and size == len(blob)
        assert self.nodes <= 65535 and data + 12 <= size and extra < size
        table, self.frames, kind = struct.unpack_from('<3I', blob, data)
        assert kind & 63 in (3, 7) and self.frames >= 2
        self.channels = 3 if kind & 4 else 2
        assert table + self.nodes * self.channels * 8 <= size
        self.tracks = []
        for i in range(self.nodes):
            fields = struct.unpack_from('<' + 'I' * (self.channels * 2), blob,
                                        table + i * self.channels * 8)
            tracks = []
            for channel, (offset, count) in enumerate(zip(fields[:self.channels], fields[self.channels:])):
                if not offset:
                    tracks.append(None)
                    continue
                assert count and offset + count * 16 <= size
                keys = [struct.unpack_from('<I3' + ('i' if channel == 1 else 'f'),
                                           blob, offset + j * 16) for j in range(count)]
                times = [k[0] for k in keys]
                assert all(a < b for a, b in zip(times, times[1:]))
                assert times[-1] <= self.frames
                assert all(math.isfinite(x) for k in keys for x in k[1:])
                tracks.append((times, [k[1:] for k in keys]))
            self.tracks.append(tracks)

    def sample(self, node, channel, frame):
        if node >= self.nodes or channel >= self.channels:
            return None
        track = self.tracks[node][channel]
        if track is None:
            return None
        times, values = track
        # The source treats a one/two-key track as a constant.
        if len(times) < 3:
            return values[0]
        left = max(0, bisect.bisect_right(times, frame) - 1)
        if left == len(times) - 1:
            return values[left]
        weight = (frame - times[left]) / (times[left + 1] - times[left])
        if channel == 1:
            return tuple(rotation_blend(a, b, weight)
                         for a, b in zip(values[left], values[left + 1]))
        return tuple(a * (1. - weight) + b * weight
                     for a, b in zip(values[left], values[left + 1]))


class Skeleton:
    def __init__(self, blob):
        self.header = struct.unpack_from('<28I', blob)
        h = self.header
        assert h[0] == 0x304852 and h[3] <= len(blob)
        self.factor = struct.unpack_from('<f', blob, 0x64)[0]
        assert math.isfinite(self.factor) and self.factor > 0
        self.nodes = []
        visited = set()

        def walk(offset, parent):
            assert offset not in visited and offset + 52 <= h[5]
            visited.add(offset)
            fields = struct.unpack_from('<3fHH3iI3fI', blob, h[4] + offset)
            scale, flags, joint = fields[:3], fields[3], fields[4]
            rotation, child, position, sibling = fields[5:8], fields[8], fields[9:12], fields[12]
            index = len(self.nodes)
            self.nodes.append((parent, scale, flags, joint, rotation, position))
            if child:
                walk(child & 0xfffffff, index)
            if sibling:
                walk(sibling & 0xfffffff, parent)
        walk(0, -1)
        assert len({n[3] for n in self.nodes if n[3]}) == sum(bool(n[3]) for n in self.nodes)

    def palette(self, motion=None, frame=0, coordinates=None):
        transforms, scales, result = [], [], {}
        for index, (parent, scale, flags, joint, rotation, position) in enumerate(self.nodes):
            if motion is not None:
                animated = motion.sample(index, 0, frame)
                if animated is not None:
                    position = tuple(x * (1. if index == 0 else self.factor) for x in animated)
                    flags &= ~1
                animated = motion.sample(index, 1, frame)
                if animated is not None:
                    rotation = animated
                    flags &= ~2
                animated = motion.sample(index, 2, frame)
                if animated is not None:
                    if index != 0:  # root keeps authored RH0 scale
                        scale = animated
                    flags &= ~4
            inherited = scales[parent] if parent >= 0 else (1., 1., 1.)
            matrix = identity()
            if not flags & 2:
                ax, ay, az = [(a & 65535) * math.tau / 65536 for a in rotation]
                cx, cy, cz = map(math.cos, (ax, ay, az))
                sx, sy, sz = map(math.sin, (ax, ay, az))
                matrix[:3] = [[cy*cz, cz*sx*sy-cx*sz, cz*cx*sy+sx*sz, 0.],
                              [cy*sz, sz*sx*sy+cx*cz, sz*cx*sy-sx*cz, 0.],
                              [-sy, sx*cy, cx*cy, 0.]]
            if not flags & 1:
                for i in range(3):
                    matrix[i][3] = position[i] * inherited[i]
            if parent >= 0:
                matrix = multiply(transforms[parent], matrix)
            scale = inherited if flags & 4 else tuple(a*b for a, b in zip(inherited, scale))
            transforms.append(matrix)
            if coordinates is not None:
                coordinates.append(matrix)
            scales.append(scale)
            if joint:
                output = [row[:] for row in matrix]
                for row in range(3):
                    for column in range(3):
                        output[row][column] *= scale[column]
                result[joint] = output
        return result


def read_motions(blob):
    h = struct.unpack_from('<4I', blob)
    offset = h[3]
    result = {}
    for slot in range(8):
        if not h[1] & (1 << slot):
            continue
        size = struct.unpack_from('<I', blob, offset + 4)[0]
        assert size >= 28 and offset + size <= len(blob)
        result[slot] = Motion(blob[offset:offset + size])
        offset += size
    return result


def write_idle(blob, influences, path):
    skeleton = Skeleton(blob)
    motion = read_motions(blob)[0]
    joints = sorted({entry[0] for vertex in influences for entry in vertex})
    groups = [[] for _ in joints]
    for vertex, entries in enumerate(influences):
        total = sum(entry[1] for entry in entries)
        assert total > 0 and vertex < 65536
        for joint, weight, position in entries:
            groups[joints.index(joint)].append(struct.pack('<HH4f', vertex, 0, weight/total, *position))
    count = sum(len(group) for group in groups)
    binding_offset = (32 + len(joints)*8 + 31) & ~31
    palette_offset = (binding_offset + count*20 + 31) & ~31
    bounds_offset = palette_offset + (motion.frames-1)*len(joints)*64
    payload = bytearray(struct.pack('<8I', 0x324d4e41, len(influences), count,
                                    len(joints), motion.frames-1, binding_offset, palette_offset, bounds_offset))
    first = 0
    for group in groups:
        payload += struct.pack('<2I', first, len(group))
        first += len(group)
    payload += bytes(binding_offset-len(payload))
    for group in groups:
        payload += b''.join(group)
    payload += bytes(palette_offset-len(payload))
    # SzModel loops 1..frameCount-1, including the final pose before wrapping.
    bounds = bytearray()
    decoded_groups = [[struct.unpack('<HH4f', entry) for entry in group] for group in groups]
    for frame in range(1, motion.frames):
        palette = skeleton.palette(motion, frame)
        positions = [[0.,0.,0.] for _ in influences]
        for joint, group in zip(joints, decoded_groups):
            matrix = palette[joint]
            packed = struct.pack('<16f', *(matrix[row][column]
                                          for column in range(4) for row in range(4)))
            payload += packed
            m = struct.unpack('<16f', packed)
            for vertex, _, weight, x, y, z in group:
                p = positions[vertex]
                for axis in range(3):
                    p[axis] += (m[axis]*x+m[4+axis]*y+m[8+axis]*z+m[12+axis])*weight
        # Conservative margin exceeds the measured SH-4/software float error;
        # host tests check every actual runtime pose against these bounds.
        lo = [min(p[axis] for p in positions)-.01 for axis in range(3)]
        hi = [max(p[axis] for p in positions)+.01 for axis in range(3)]
        bounds += struct.pack('<8f', *lo, 1., *hi, 1.)
    assert len(payload) == bounds_offset
    payload += bounds
    path.write_bytes(payload)
    return dict(bytes=len(payload), crc=zlib.crc32(payload), vertices=len(influences),
                influences=count, joints=len(joints), frames=motion.frames-1,
                path='/cd/ASSETS/'+path.name)
