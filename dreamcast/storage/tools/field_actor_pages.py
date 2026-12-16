"""Resolve actor descriptions into digest-checked pages and immutable texture pairs."""
from hashlib import sha256
import json
import math
import struct
from storage.tools import field_actor_sheets

PATH = "DATA/ACTORS.BIN"


def primary_image(row, stream, i):
    width, height, (digest, size) = row["surfaces"][i]
    if row["books"][i] or size != width*height*2 or size % 2048:
        raise ValueError("expected a sector-aligned twiddled actor image")
    stream.seek(row["offsets"][5+len(row["clips"])+i])
    primary = stream.read(size)
    if sha256(primary).hexdigest() != digest:
        raise ValueError("changed primary actor texture")
    return primary


def guarded_sheet(row, stream, motion):
    # Preserve the original texels below the 80-row copy on every frame.
    # All six views still fit the original 256 square with 85-row pitch.
    i = motion["surface"]
    raw = primary_image(row, stream, i)
    if row["surfaces"][i][:2] != [256,256] or motion["tracks"][0][7:] != [128,80,0,0]:
        raise ValueError("invalid six-cell layout")
    def spread(x):
        return sum(((x>>b)&1) << (2*b) for b in range(8))
    offsets = list(map(spread,range(256)))
    out = bytearray(raw)
    for n,(sx,sy) in enumerate(motion["cells"]):
        for y in range(85):
            src = offsets[sy+y if y < 80 else y]
            dst = offsets[n//2*85+y]
            for x in range(128):
                a = 4*offsets[sx+x if y < 80 else x]+2*src
                b = 4*offsets[n%2*128+x]+2*dst
                out[b:b+2] = raw[a:a+2]
    return out


def pair_images(row, stream, blink):
    i = blink["surface"]
    width, height, _ = row["surfaces"][i]
    primary = primary_image(row, stream, i)
    tracks, cells = blink["tracks"], blink["cells"]
    if not 1 <= len(tracks) == len(cells) <= 4:
        raise ValueError("invalid field texture tracks")
    # A single alternate is sufficient only for identical writes (blink
    # and hold) or multiple rectangles driven by exactly the same clock.
    if any((t[7:], p) != (tracks[0][7:], cells[0]) for t,p in zip(tracks,cells)):
        if any(t[:6] != tracks[0][:6] for t in tracks):
            raise ValueError("independent texture destinations need separate states")

    side = min(width, height)
    def texel(x, y):
        offset = (x//side + y//side)*side*side
        for bit in range(side.bit_length()-1):
            offset |= ((y>>bit)&1) << (2*bit) | ((x>>bit)&1) << (2*bit+1)
        return 2*offset

    alternate = bytearray(primary)
    for n, (track, (sx, sy)) in enumerate(zip(tracks, cells)):
        kind, counted, mask, count, period, second, first, w, h, dx, dy = track
        if (kind not in (4,5,6) or counted not in (0,1) or (counted and kind != 6) or not mask or
                count != 1 or first != n or not period or not second or
                not w or not h or min(sx,sy,dx,dy) < 0 or max(sx,dx)+w > width or
                max(sy,dy)+h > height or (abs(sx-dx) < w and abs(sy-dy) < h)):
            raise ValueError("unsupported field texture copy")
        for y in range(h):
            for x in range(w):
                src, dst = texel(sx+x,sy+y), texel(dx+x,dy+y)
                alternate[dst:dst+2] = primary[src:src+2]
    if alternate == primary:
        raise ValueError(f"empty alternate: {row['physical']}")
    return primary + alternate


def collect(path, catalog, stream):
    by_offset = {start: i for i, (start, _) in enumerate(catalog)}
    rows = json.loads(path.read_text())
    if not rows or len(rows) > 683:
        raise ValueError("invalid field actor count")
    used, verified = set(), set()
    previous = -1
    for row in rows:
        physical = row["physical"]
        if not previous < physical < 683 or not 0 <= row["xax"] < 854:
            raise ValueError("unordered field actor")
        previous = physical
        refs = row["body"] + [c[-1] for c in row["clips"]] + [s[-1] for s in row["surfaces"]]
        row["ordinals"] = []
        for start, (digest, size) in zip(row["offsets"], refs, strict=True):
            ordinal = by_offset[start]
            if catalog[ordinal][1] != size:
                raise ValueError("field actor must use a whole member")
            if (ordinal, digest) not in verified:
                stream.seek(start)
                stored = (size + 2047) & ~2047
                data = stream.read(stored)
                if len(data) != stored or sha256(data[:size]).hexdigest() != digest or any(data[size:]):
                    raise ValueError(f"wrong MONSTER member {ordinal}")
                verified.add((ordinal, digest))
            used.add(ordinal)
            row["ordinals"].append(ordinal)
        if "program" in row:
            field_actor_sheets.prepare(row,stream)
        if row.get("blink"):
            row["images"] = pair_images(row, stream, row["blink"])
        if multi := row.get("multi"):
            if len(multi) == 2:
                row["pairs"] = [pair_images(row,stream,m) for m in multi]
            elif physical == 8:
                row["guarded"] = guarded_sheet(row,stream,multi[0])
    return rows, used


def write_cycle(row, index, pack, lines, name):
    motions = row["multi"]
    def descriptor(motion, data):
        ordinal = row["ordinals"][5+len(row["clips"])+motion["surface"]]
        key = 0x8000 | index[ordinal]
        seal = ",".join(map(str,sha256(data).digest()))
        start = len(pack)
        pack.extend(data)
        return f'{{{key}, {{{start}, {len(data)}, {len(data)}, {{{seal}}}}}}}'

    extra = ''
    if len(motions) == 2:
        # One counted track per texture. The two enabled bits select the
        # material combination, even when the periods are different.
        tracks, cells = [], []
        for n,m in enumerate(motions):
            t, = m["tracks"]
            p, = m["cells"]
            if t[:4] != [6,1,255,1] or not 0 < t[5] < t[4]:
                raise ValueError("invalid paired field clocks")
            tracks.append([*t[:6], n, *t[7:]])
            cells.append(p)
        second = motions[1]["surface"]
        if second <= motions[0]["surface"]:
            raise ValueError("unordered field clocks")
        phase_count, spans = 4, []
        pair = descriptor(motions[0],row["pairs"][0])
        other = descriptor(motions[1],row["pairs"][1])
        lines.append(f'static const dotr_actor_pair_t {name}_second = {other};')
        extra = f', .second=&{name}_second'
    else:
        # Every sheet advances at the same rate. The longest clock also
        # drives shorter sheets whose cell count divides its length.
        primary = motions[0]
        tracks, cells = primary["tracks"], primary["cells"]
        second, phase_count = 0, len(cells)
        spans = []
        for m in sorted(motions,key=lambda x:x["span"]):
            t, = m["tracks"]
            if (t[:3] != [1,1,255] or t[4] != 1 or t[3] not in (3,6) or phase_count % t[3]
                    or m["span"][0] >= m["span"][1] or (spans and spans[-1][1] > m["span"][0])):
                raise ValueError("unmatched sheet cycle")
            spans.append([*m["span"],m["surface"],t[3]//3,85 if t[3]==6 else t[8]])
        if not 1 <= len(spans) <= 4 or (phase_count==6) != ("guarded" in row):
            raise ValueError("invalid guarded sheet count")
        pair = descriptor(primary,row["guarded"]) if "guarded" in row else '{0}'
    def array(values):
        return ','.join('{' + ','.join(map(str,x)) + '}' for x in values)
    lines.extend((f'static const dotr_texture_track_t {name}_tracks[] = {{{array(tracks)}}};',
                  f'static const dotr_atlas_point_t {name}_cells[] = {{{array(cells)}}};',
                  f'static const dotr_actor_cycle_t {name}_cycle = {{',
                  f'    .cells={name}_cells, .phases={phase_count}, .second={second},',
                  f'    .count={len(spans)}, .spans={{{array(spans) or "{0}"}}}}};',
                  f'static const dotr_field_blink_t {name} = {{',
                  f'    .motion = {{.surface={motions[0]["surface"]}, .track_count={len(tracks)}, '
                  f'.tracks={name}_tracks, .cycle=&{name}_cycle}},',
                  f'    .pair={pair}{extra}}};'))


def write(dest, rows, index):
    pack = bytearray()
    lines = ['#include "practice_actor_page.h"', '#define DOTR_FIELD_ACTOR_PAGES 1']
    directory = []
    for row in rows:
        if row["physical"] == 671:
            # SzView holds the borrowed track across actor retirement. Keep
            # it immutable; never place it in the recyclable actor page.
            track = bytes.fromhex(row["summon_camera"])
            if sha256(track).hexdigest() != "c321000e6b0dd170de36b19c7b9074ad6573463f107606dbe0442e2e23dcc6d1":
                raise ValueError("changed summon camera")
            lines.append("static const uint32_t summon_camera[] = {")
            for i in range(0, len(track), 32):
                lines.append(",".join(hex(v) for v, in struct.iter_unpack("<I", track[i:i+32])) + ",")
            lines.append("};")
        clips, surfaces, bounds = row["clips"], row["surfaces"], row["spheres"]
        count, nodes = len(surfaces), len(bounds)
        indices = [c[0] for c in clips]
        if (len(row["body"]) != 5 or indices not in ([0, 2], [0, 1, 2, 4, 5, 6], [0, 2, 4, 5, 6], [0, 2, 3, 4, 5, 6], list(range(7)))
                or not 1 <= count <= 15 or not 2 <= nodes <= 230 or bounds[0][3] <= 0
                or not math.isfinite(row["translation"]) or row["translation"] <= 0):
            raise ValueError("invalid field page dimensions")
        head = [row["xax"], row["physical"], nodes, count]
        head.extend([0]*14)
        for clip, frames, channels, _ in clips:
            if not frames or channels not in (2, 3):
                raise ValueError("invalid field clip")
            head[4+2*clip:6+2*clip] = frames, channels
        books = row["books"]
        for i, ((width, height, (_, size)), book) in enumerate(zip(surfaces, books, strict=True)):
            expected = 8*book + width*height//4 if book else 2*width*height
            if i in row.get("graded",[]):
                expected = width*height + 1024
            if (not width or not height or not 0 <= book <= 256 or book % 4
                    or size != expected or size % 32):
                raise ValueError("invalid direct texture")
            # Separate from the resident palette extent namespace. Sharing
            # uses immutable archive identity, never a page-local index.
            head.extend((0x8000 | index[row["ordinals"][5+len(clips)+i]], width, height))
        page = bytearray(struct.pack("<63H", *head, *([0]*(63-len(head)))))
        ids = row["identifiers"]
        if len(ids) != count or ids != sorted(set(ids)):
            raise ValueError("invalid field texture identifiers")
        page.extend(bytes(ids).ljust(15, b"\0"))
        page.extend(bytes(b//4 for b in books).ljust(15, b"\0"))
        refs = row["body"] + [c[-1] for c in clips] + [s[-1] for s in surfaces]
        # Keep motion indices stable across sparse clips. Only the sampled
        # texture extents precede the inline sphere block.
        slots = list(range(5)) + [5+i for i in indices] + list(range(12, 12+count))
        page.extend(bytes(44*(12+count)))
        for slot, ordinal, (digest, size) in zip(slots, row["ordinals"], refs, strict=True):
            key = 0x80000000 | index[ordinal] << 16
            stored = (size+2047)&~2047
            packed = row.get("lz4", {}).get(ordinal)
            if packed:
                if slot >= 12 or packed["original"] != size or packed["size"] >= size:
                    raise ValueError("invalid compressed body or clip")
                # High bit marks an exact packed byte count. The page
                # authenticates the compressed bytes before in-place decode.
                stored = 0x80000000 | packed["size"]
                digest = packed["sha256"]
            struct.pack_into("<III32s", page, 156+44*slot, key, size, stored, bytes.fromhex(digest))
        page.extend(struct.pack("<f", row["translation"]))
        for sphere in bounds:
            if not all(map(math.isfinite, sphere)) or sphere[3] < 0:
                raise ValueError("invalid field bounds")
            page.extend(struct.pack("<4f", *sphere))
        logical = len(page)
        if logical > 6144:
            raise ValueError("field recipe exceeds three sectors")
        digest = ",".join(map(str, sha256(page).digest()))
        page.extend(bytes(-logical % 2048))
        directory.append(f'    {{{row["xax"]}, {row["physical"]}, '
                         f'{{{len(pack)}, {logical}, {len(page)}, {{{digest}}}}}, ')
        pack.extend(page)
    lines.append(f'enum {{ FIELD_RECIPE_BYTES = {len(pack)} }};')
    for entry, row in enumerate(rows):
        if "compiled" in row:
            directory[entry] += 'NULL,'+field_actor_sheets.write(row,pack,lines)+'},'
            continue
        if row.get("multi"):
            name = f'field_cycle_{row["physical"]}'
            write_cycle(row,index,pack,lines,name)
            directory[entry] += '&' + name + ',NULL},'
            continue
        blink = row.get("blink")
        if not blink:
            directory[entry] += 'NULL,NULL},'
            continue
        name = f'field_blink_{row["physical"]}'
        surface = blink["surface"]
        key = 0x8000 | index[row["ordinals"][5+len(row["clips"])+surface]]
        images = row["images"]
        seal = ",".join(map(str, sha256(images).digest()))
        tracks = blink["tracks"]
        lines.append(f'static const dotr_texture_track_t {name}_tracks[] = {{')
        for t in tracks:
            # Only the yes/no selection is needed at runtime; the alternate
            # already includes every synchronized destination.
            lines.append('    {' + ','.join(map(str, [*t[:6], 0, *t[7:]])) + '},')
        x, y = blink["cells"][0]
        lines.extend(('};', f'static const dotr_field_blink_t {name} = {{',
                      f'    .motion = {{.surface={surface}, .track_count={len(tracks)}, '
                      f'.tracks={name}_tracks, .cell={{{x},{y}}}}},',
                      f'    .pair = {{{key}, {{{len(pack)}, {len(images)}, {len(images)}, {{{seal}}}}}}},',
                      '};'))
        directory[entry] += '&' + name + ',NULL},'
        pack.extend(images)
    lines.extend(('static const dotr_actor_page_ref_t field_pages[] = {', *directory))
    target = dest / "files" / PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(pack)
    lines.extend(("};", f'enum {{ FIELD_PAGE_BYTES = {len(pack)} }};',
                  f'static const char field_page_path[] = "{PATH}";'))
    return target, "\n".join(lines) + "\n"
