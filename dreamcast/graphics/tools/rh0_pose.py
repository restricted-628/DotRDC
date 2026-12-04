"""Host pose and channel reader from the first native port. Rotation uses integer turns."""
import math
import struct


def identity():
    return [[1., 0., 0., 0.], [0., 1., 0., 0.],
            [0., 0., 1., 0.], [0., 0., 0., 1.]]


def multiply(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4))
             for j in range(4)] for i in range(4)]


class Motion:
    def __init__(self, blob):
        self.blob = blob
        magic, size, _, _, self.nodes, data, extra = struct.unpack_from('<7I', blob)
        if not (magic == 0x1a544f4d and size == len(blob)):
            raise ValueError("invalid RH0 pose or motion data")
        if not (self.nodes <= 65535 and data + 12 <= size and extra < size):
            raise ValueError("invalid RH0 pose or motion data")
        table, self.frames, kind = struct.unpack_from('<3I', blob, data)
        if not (kind & 63 in (3, 7) and self.frames >= 2):
            raise ValueError("invalid RH0 pose or motion data")
        self.channels = 3 if kind & 4 else 2
        if not (table + self.nodes * self.channels * 8 <= size):
            raise ValueError("invalid RH0 pose or motion data")
        self.tracks = []
        for i in range(self.nodes):
            fields = struct.unpack_from('<' + 'I' * (self.channels * 2), blob,
                                        table + i * self.channels * 8)
            tracks = []
            for channel, (offset, count) in enumerate(zip(fields[:self.channels], fields[self.channels:])):
                if not offset:
                    tracks.append(None)
                    continue
                if not (count and offset + count * 16 <= size):
                    raise ValueError("invalid RH0 pose or motion data")
                keys = [struct.unpack_from('<I3' + ('i' if channel == 1 else 'f'),
                                           blob, offset + j * 16) for j in range(count)]
                times = [k[0] for k in keys]
                if not (all(a < b for a, b in zip(times, times[1:]))):
                    raise ValueError("invalid RH0 pose or motion data")
                if not (times[-1] <= self.frames):
                    raise ValueError("invalid RH0 pose or motion data")
                if not (all(math.isfinite(x) for k in keys for x in k[1:])):
                    raise ValueError("invalid RH0 pose or motion data")
                tracks.append((times, [k[1:] for k in keys]))
            self.tracks.append(tracks)

class Skeleton:
    def __init__(self, blob):
        self.header = struct.unpack_from('<28I', blob)
        h = self.header
        if not (h[0] == 0x304852 and h[3] <= len(blob)):
            raise ValueError("invalid RH0 pose or motion data")
        self.factor = struct.unpack_from('<f', blob, 0x64)[0]
        if not (math.isfinite(self.factor) and self.factor > 0):
            raise ValueError("invalid RH0 pose or motion data")
        self.nodes = []
        visited = set()

        def walk(offset, parent):
            if not (offset not in visited and offset + 52 <= h[5]):
                raise ValueError("invalid RH0 pose or motion data")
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
        if not (len({n[3] for n in self.nodes if n[3]}) == sum(bool(n[3]) for n in self.nodes)):
            raise ValueError("invalid RH0 pose or motion data")

    def palette(self):
        transforms, scales, result = [], [], {}
        for parent, scale, flags, joint, rotation, position in self.nodes:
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
        if not (size >= 28 and offset + size <= len(blob)):
            raise ValueError("invalid RH0 pose or motion data")
        result[slot] = Motion(blob[offset:offset + size])
        offset += size
    return result
