"""Rotation-independent reach of a board actor during clip zero."""
import math
import re
import struct


def idle_reach(skeleton, clip, channels, factor, spheres):
    # Keys interpolate linearly. A norm is convex, so each channel's maximum
    # is at a key; a shorter traversal leaves the remaining nodes at rest.
    nodes = list(struct.iter_unpack("<iHH3f3i3f", skeleton))
    if len(nodes) != len(spheres) or channels not in (2, 3):
        raise ValueError("board skeleton/clip mismatch")
    # Node zero's radius can be overridden by gameplay; only bound actors
    # whose traversal does not test it.
    if not nodes[0][1] & 0x8000:
        return 0
    ends = []
    reach = pos = 0
    for i, node in enumerate(nodes):
        parent, flags = node[:2]
        distance, scale = ends[parent] if parent >= 0 else (0., 1.)
        length = 0. if flags & 1 else math.hypot(*node[-3:])
        gain = 1. if flags & 4 else max(map(abs, node[3:6]))
        if pos < len(clip):
            for ch in range(channels):
                n, = struct.unpack_from("<I", clip, pos)
                pos += 4
                if n and ch != 1:
                    keys = list(struct.iter_unpack("<I3f", clip[pos:pos+16*n]))
                    if n > 2 and (keys[0][0] or any(a[0] >= b[0] for a,b in zip(keys,keys[1:]))):
                        return 0
                    if ch == 0:
                        length = max(math.hypot(*k[1:]) for k in keys) * (factor if i else 1.)
                    else:
                        gain = max(abs(x) for k in keys for x in k[1:]) if i else max(map(abs,node[3:6]))
                pos += 16*n
        distance += scale * length
        scale *= gain
        ends.append((distance, scale))
        if not flags & 0x8000:
            x,y,z,r = spheres[i]
            reach = max(reach, distance + scale * (math.hypot(x,y,z) + r*factor))
    # Outward rounding plus margin for the SH-4 rotation/transform chain.
    extent = math.ceil(1.05*reach + 1.)
    return extent if reach and extent <= 65535 else 0


def table(stream, catalog, source, rows, pages):
    def read(key):
        offset, size = catalog[key]
        stream.seek(offset)
        return stream.read(size)

    reach = {}
    for row in pages:
        keys = row["ordinals"]
        slot, _, channels, _ = row["clips"][0]
        if slot != 0:
            raise ValueError("missing field idle")
        reach[row["physical"]] = idle_reach(read(keys[2]), read(keys[5]), channels,
                                            row["translation"], row["spheres"])

    # The two original leader bounds are archive members. The rest are
    # generated exact float literals in the same plan as the body indices.
    start = source.index("dotr_actor_extents[] = {")
    end = source.index("};", start)
    ids = [key for m,key,_ in rows if start < m.start() < end]
    inline = {}
    for name, body in re.findall(r"} (dotr_\w+_bounds_\d+) = \{(.*?)\n};", source, re.S):
        numbers = [float.fromhex(x) for x in re.findall(r"(-?0x[\da-f.]+p[-+]\d+)f", body)]
        inline[name] = numbers[0], list(zip(*[iter(numbers[1:])]*4, strict=True))
    for block in source.split("dotr_actor_plans[] = {")[1].split(".physical_id = ")[1:]:
        physical = int(block.split(",")[0])
        body = block.split(".body = {")[1].split("}")[0].split(",")
        if "DOTR_ACTOR_NO_EXTENT" in body[-1]:
            factor, spheres = inline[block.split(".inline_bounds = &")[1].split(",")[0]]
        else:
            data = read(ids[int(body[-1])])
            factor, = struct.unpack_from("<f", data)
            spheres = list(struct.iter_unpack("<4f", data[4:]))
        motion, _, channels = map(int,block.split(".motion = {")[1].split("[0] = {")[1].split("}")[0].split(","))
        size = idle_reach(read(ids[int(body[2])]), read(ids[motion]), channels, factor, spheres)
        reach[physical] = max(size, reach.get(physical,0)) if size and reach.get(physical,1) else 0
    if set(reach) != set(range(683)):
        raise ValueError("incomplete board bounds")
    return [reach[i] for i in range(683)]


def declaration(reach):
    lines = [", ".join(map(str,reach[i:i+16])) for i in range(0,len(reach),16)]
    return ("\n#define DOTR_BOARD_IDLE_BOUNDS 1\nstatic const uint16_t dotr_board_reach[] = {\n    "
            + ",\n    ".join(lines) + "\n};\n")
