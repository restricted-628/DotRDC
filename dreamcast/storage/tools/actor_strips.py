"""Offline actor topology planning, after UV programs are known and before LZ4."""
from collections import defaultdict
from itertools import groupby
import re
import struct

from graphics.tools.arena_strips import emit_batch, plan, triangles

ATLAS = re.compile(r"(atlas_spans_(\d+)\w*\[\] = \{\n)([^;]+?)(\n\};)")
SPAN = re.compile(r"\{(\d+), (\d+), (\d+)\}")


def bindings(plans, pages):
    """Use the union of animation boundaries for every alias of a polygon."""
    actors, cuts = {}, defaultdict(set)
    for header, source, rows in plans:
        if header != "practice_actor_plan.inc":
            continue
        start = source.index("dotr_actor_extents[] = {")
        end = source.index("};", start)
        keys = [key for m,key,_ in rows if start < m.start() < end]
        for physical, vertex, polygon in re.findall(
                r"\.physical_id = (\d+),[^}]+?\.body = \{(\d+), (\d+),", source):
            actors[int(physical)] = keys[int(vertex)], keys[int(polygon)]
        for atlas in ATLAS.finditer(source):
            key = actors[int(atlas[2])][1]
            for a,b,_ in SPAN.findall(atlas[3]):
                cuts[key].update((int(a),int(b)))
    for row in pages:
        vertex, polygon = row["ordinals"][:2]
        actors[row["physical"]] = vertex, polygon
        for span in spans(row):
            cuts[polygon].update(span[:2])
    if set(actors) != set(range(683)):
        raise ValueError("incomplete actor strip ownership")
    return actors, cuts


def spans(row):
    if "compiled" in row:
        yield from row["compiled"][2]
    for motion in row.get("multi") or ():
        if "span" in motion:
            yield motion["span"]


def remap_atlases(source, actors, changed):
    def atlas(match):
        item = changed.get(actors[int(match[2])][1], {})
        bounds = item.get("boundaries")
        if not bounds:
            return match[0]
        def move(span):
            return f"{{{bounds[int(span[1])]}, {bounds[int(span[2])]}, {span[3]}}}"
        return match[1] + SPAN.sub(move, match[3]) + match[4]
    return ATLAS.sub(atlas, source)


def records(poly, cuts):
    pos = domain = index = 0
    while pos < len(poly)-2:
        if index in cuts:
            domain = index
        head = pos + (12 if poly[pos+8] == 8 else 8)
        kind, flags, size, strips, count = struct.unpack_from("<BBHHH", poly, head)
        width = 10 if kind == 84 else 2
        end = head + 4 + 2*size
        if (poly[pos] != 17 or kind not in (64,84) or strips != 1 or
                count < 3 or end > len(poly)-2 or size != 2+count*width//2):
            raise ValueError("invalid source actor strip")
        refs = tuple(poly[i:i+width] for i in range(head+8,end,width))
        # The Compact index identifies the entire skin (including material,
        # normals and weights), not just its rest-pose position. Never weld
        # by position. Keep ordered, cutout, provoking and degenerate faces.
        smooth = (flags == 0x90 and poly[pos+1] == 8 and poly[pos+7] == 255
                  and all(len({c[:2] for c in face}) == 3 for face in triangles([refs])))
        yield (domain,poly[pos:head+2]) if smooth else None, refs, poly[pos:end]
        pos = end
        index += 1
    if poly[pos:] != b"\xff\x00" or any(not 0 <= c <= index for c in cuts):
        raise ValueError("bad actor strip coverage")


def optimize(converter, vertex, polygon, cuts):
    kind, words, first, n = struct.unpack_from("<4H",vertex)
    if (kind != 34 or words != 1+3*n or first or len(vertex) != 12+12*n
            or vertex[-4:] != b"\xff\0\0\0"):
        raise ValueError("unexpected actor vertex table")
    positions = list(struct.iter_unpack("<3f",vertex[8:-4]))
    output = bytearray()
    old = new = 0
    bounds = {0:0}
    for key, run in groupby(records(polygon,cuts), key=lambda r:r[0]):
        rows = list(run)
        if not key or len(rows) == 1:
            for _,_,original in rows:
                if old in cuts:
                    bounds[old] = new
                output.extend(original)
                old += 1
                new += 1
            continue
        if old in cuts:
            bounds[old] = new
        trial = plan(converter, positions, [r[1] for r in rows])
        emit_batch(output,key[1],trial)
        old += len(rows)
        new += len(trial)
    output.extend(b"\xff\x00")
    bounds[old] = new
    if cuts - bounds.keys() or new > old or len(output) > len(polygon):
        raise ValueError("invalid optimized actor plan")
    return bytes(output), bounds
