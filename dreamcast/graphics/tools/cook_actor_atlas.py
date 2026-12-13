"""Immutable, filter-safe motion cells for two opaque Compact actors."""
from dataclasses import dataclass
from hashlib import sha256
import struct

from cook_duel_panels import twiddled


@dataclass
class Atlas:
    side: int
    tracks: list
    cells: list
    spans: list
    views: list
    payload: bytes
    offset: int = 0


def strip_spans(model, index, size, groups, expected):
    # The Compact cache retains source strip order. Require every corner
    # of each moving strip to fit one cell including its bilinear footprint.
    poly = model["streams"]["polygon"]["data"]
    pos = total = 0
    spans = []
    for strip, draw in enumerate(model["draws"]):
        count = draw["corners"]
        pos += 8
        if draw["texture"] is None:
            pos += 8 + 2 * count
            continue
        if draw["texture"] == index:
            if struct.unpack_from("<HH", poly, pos) != (0x3008, 0x4000 | index):
                raise ValueError("unexpected animated sampler")
            uv = [(u*size[0], v*size[1]) for _, u, v in
                  struct.iter_unpack("<Hff", poly[pos+12:pos+12+count*10])]
            group, = [i for i, (left, top, right, bottom) in enumerate(groups)
                      if all(left <= x <= right and top <= y <= bottom for x, y in uv)]
            if spans and spans[-1][1:] == [strip, group]:
                spans[-1][1] += 1
            else:
                spans.append([strip, strip+1, group])
            total += 1
        pos += 12 + 10 * count
    if total != expected or pos+2 != len(poly) or len(model["draws"]) > 65535:
        raise ValueError("changed Compact strip coverage")
    return spans


def bake(physical, model, surface):
    index = surface["texture"]
    size = tuple(surface["layout"][k] for k in ("width", "height"))
    motion = surface["motion"]
    tracks = list(struct.iter_unpack("<BBBB7H", motion["tracks"]["data"]))
    cells = list(struct.iter_unpack("<HH", motion["cells"]["data"]))
    initial = list(struct.iter_unpack("<IbbBB", motion["cursors"]["data"]))
    if physical == 510:
        side = 128
        expected = [(3,0,101,3,3,3,0,32,12,64,0), (3,0,101,8,3,2,3,16,32,0,32),
                    (4,0,16,1,20,130,11,32,12,64,0), (4,0,16,1,10,130,12,16,32,0,32)]
        locations = [(64,0), (32,0), (0,0)] + [(16*i,32) for i in range(8)] + [(64,16), (112,32)]
        if index != 1 or size != (128,64):
            raise ValueError("changed dual-region sampler")
        spans = strip_spans(model, index, size, [(68.5,0,127.5,31.5), (0,31.5,16.5,63.5)], 34)
    elif physical == 622:
        side = 256
        expected = [(3,1,255,16,3,5,0,32,80,0,0)]
        locations = [(32*(i%8), 80*(i//8)) for i in range(16)]
        if index != 5 or size != (256,256):
            raise ValueError("changed sixteen-cell sampler")
        spans = strip_spans(model, index, size, [(0.5,0,31.5,79.5)], 25)
    else:
        raise ValueError("unknown atlas")
    if (tracks != expected or cells != locations or
            initial != [(0,0,int(t[0] == 3),0,0) for t in tracks] or
            not surface["bindings"] or any(b["clamp"] != 5 for b in surface["bindings"])):
        raise ValueError("unexpected animation or edge behavior")
    source = surface["payload"]["data"]
    image = bytearray(side*side*2)
    occupied = set()
    views = []
    for i, (sx, sy) in enumerate(cells):
        if physical == 510 and i == 12:
            continue  # hold selects the same source as cell 10
        if physical == 622:
            # Retain one clamped top row between successive 80-row frames.
            dx, dy, w, h = 0, 0, 32, 80
            left, top, width, height = 0, -1, 32, 81
            x0, y0, swap = sx, 81*(i//8), False
        elif i < 3 or i == 11:
            # Preserve static neighbors of the moving 32x12 rectangle.
            j = min(i, 3)
            dx, dy, w, h = 64, 0, 32, 12
            left, top, width, height = 68, -1, 60, 33
            x0, y0, swap = 60*(j%2), 33*(j//2), False
        else:
            # Transpose the narrow cells to fit all eight below the four
            # wide cells without dropping either the left or upper guard.
            j = i-3
            dx, dy, w, h = 0, 32, 16, 32
            left, top, width, height = -1, 31, 18, 33
            x0, y0, swap = 33*(j%3), 66+18*(j//3), True
        views.append((sx,sy,dx,dy,x0-(top if swap else left),y0-(left if swap else top),int(swap)))
        for y in range(height):
            for x in range(width):
                u, v = max(0,left+x), max(0,top+y)
                if dx <= u < dx+w and dy <= v < dy+h:
                    u, v = sx+u-dx, sy+v-dy
                a, b = (x0+y,y0+x) if swap else (x0+x,y0+y)
                if a >= side or b >= side or (a,b) in occupied:
                    raise ValueError("overlapping or out-of-range atlas")
                occupied.add((a,b))
                src, dst = 2*twiddled(u,v,min(size)), 2*twiddled(a,b,side)
                image[dst:dst+2] = source[src:src+2]
    return Atlas(side, tracks, cells, spans, views, bytes(image))


def declarations(tag, surface, atlas):
    def array(kind, name, rows):
        yield f"static const {kind} {name}_{tag}[] = {{"
        for row in rows:
            yield "    {" + ", ".join(map(str,row)) + "},"
        yield "};"

    yield from array("dotr_texture_track_t", "atlas_tracks", atlas.tracks)
    yield from array("dotr_atlas_point_t", "atlas_cells", atlas.cells)
    yield from array("dotr_actor_uv_span_t", "atlas_spans", atlas.spans)
    yield from array("dotr_actor_uv_view_t", "atlas_views", atlas.views)
    size = len(atlas.payload)
    digest = ",".join(f"0x{x:02x}" for x in sha256(atlas.payload).digest())
    yield f"static const dotr_actor_atlas_t atlas_{tag} = {{"
    yield f"    .side = {atlas.side}, .cells = atlas_cells_{tag},"
    yield f"    .spans = atlas_spans_{tag}, .span_count = {len(atlas.spans)},"
    yield f"    .views = atlas_views_{tag}, .view_count = {len(atlas.views)},"
    yield f"    .base = {{0, {3 if tag == 510 else 0}}},"
    # Relative to PRACPAL, never a MONSTER.AFS archive key.
    yield f"    .image = {{.offset = {atlas.offset}, .logical_bytes = {size},"
    yield f"              .stored_bytes = {size}, .sha256 = {{{digest}}}}},"
    yield "};"
    yield f"static const dotr_actor_texture_plan_t dotr_actor_animation_{tag} = {{"
    yield f"    .surface = {surface}, .track_count = {len(atlas.tracks)},"
    yield f"    .tracks = atlas_tracks_{tag}, .atlas = &atlas_{tag},"
    yield "};"
