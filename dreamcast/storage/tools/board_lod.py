"""Cook distant board topology as indices into the original packed corners."""
import ctypes as c
from hashlib import sha256
from itertools import groupby
import struct
import subprocess

from graphics.tools.arena_strips import triangles


def library(path):
    lib = c.CDLL(str(path))
    u, f, n, ptr = c.c_uint, c.c_float, c.c_size_t, c.c_void_p
    lib.meshopt_simplifyWithAttributes.argtypes = [
        ptr, ptr, n, ptr, n, n, ptr, n, ptr, n, ptr, n, f, u, ptr]
    lib.meshopt_simplifyWithAttributes.restype = n
    lib.meshopt_optimizeVertexCacheStrip.argtypes = [ptr, ptr, n, n]
    lib.meshopt_optimizeVertexCacheStrip.restype = None
    lib.meshopt_stripify.argtypes = [ptr, ptr, n, n, u]
    lib.meshopt_stripify.restype = n
    return lib


def build(root, work):
    src = root / "src"
    # meshoptimizer v1.0, 73583c335e541c139821d0de2bf5f12960a04941. Host only.
    files = [src / name for name in ("allocator.cpp", "meshoptimizer.h", "simplifier.cpp",
                                     "stripifier.cpp", "vcacheoptimizer.cpp")]
    if sha256(b"".join(f.read_bytes() for f in files)).hexdigest() != "9638231e2271e99bb863aa5b6d8f494101f8feb06060284e6bb3108ca2007a71":
        raise ValueError("board LOD needs meshoptimizer v1.0")
    target = work / "board_lod.so"
    subprocess.run(["c++", "-std=c++11", "-O3", "-ffp-contract=off", "-shared", "-fPIC",
                    *(f for f in files if f.suffix == ".cpp"),
                    "-o", target], check=True)
    return library(target.resolve())


def groups(poly, cuts):
    # The full-detail stream can already contain multi-strip chunks.
    at = first = domain = i = 0
    while at < len(poly)-2:
        head = at + (12 if poly[at+8] == 8 else 8)
        kind, flags, words, count = struct.unpack_from("<BBHH", poly, head)
        if kind not in (64, 84):
            raise ValueError("unexpected actor primitive")
        width = 10 if kind == 84 else 2
        end = head + 4 + 2*words
        pos = head+6
        state = poly[at:head+2]
        for _ in range(count):
            if i in cuts:
                domain = i
            size, = struct.unpack_from("<H", poly, pos)
            pos += 2
            refs = tuple(poly[pos+j*width:pos+(j+1)*width] for j in range(size))
            pos += size*width
            eligible = flags == 0x90 and state[1] == 8 and state[7] == 255
            yield (domain, state) if eligible else None, first, refs
            first += size
            i += 1
        if pos != end:
            raise ValueError("invalid board strip size")
        at = end
    if poly[at:] != b"\xff\0":
        raise ValueError("invalid board polygon terminator")


def oriented_faces(strips, xyz):
    # Board lists are two-sided. Some authored strips traverse a common
    # edge in the same direction, which would look like an open seam.
    faces = list(triangles(strips))
    links = [[] for _ in faces]
    edges = {}
    for i, (a,b,d) in enumerate(faces):
        for x,y in ((a,b),(b,d),(d,a)):
            u,v = xyz[x], xyz[y]
            if u != v:
                edges.setdefault((u,v) if u<v else (v,u), []).append((i,u<v))
    for pair in edges.values():
        if len(pair)==2:
            (i,x),(j,y)=pair
            links[i].append((j,x==y))
            links[j].append((i,x==y))
    flip = {}
    for i in range(len(faces)):
        if i in flip:
            continue
        flip[i]=False
        todo=[i]
        while todo:
            j=todo.pop()
            for k,reverse in links[j]:
                if k not in flip:
                    flip[k]=flip[j]^reverse
                    todo.append(k)
    return [x for i,(a,b,d) in enumerate(faces) for x in ((b,a,d) if flip[i] else (a,b,d))]


def simplify(lib, positions, rows, locked):
    ids = {}
    original = {}
    strips = []
    for _, first, refs in rows:
        strips.append([ids.setdefault(ref, len(ids)) for ref in refs])
        for j, ref in enumerate(refs):
            original.setdefault(ref, first+j)
    n, m = len(ids), 3*sum(len(strip)-2 for strip in strips)
    if m < 24:
        return None
    xyz = [positions[struct.unpack_from("<H", ref)[0]] for ref in ids]
    uv = [struct.unpack_from("<ff", ref, 2) if len(ref)==10 else (0.,0.) for ref in ids]
    points = (c.c_float*(3*n))(*(x for p in xyz for x in p))
    attrs = (c.c_float*(2*n))(*(x for p in uv for x in p))
    locks = (c.c_ubyte*n)(*(p in locked for p in xyz))
    indices = oriented_faces(strips, xyz)
    src = (c.c_uint*m)(*indices)
    dst = (c.c_uint*m)()
    # Permit collapses across attribute seams within this run (two-sided,
    # smooth opaque only). Keep UV error in the metric and use source samples.
    size = lib.meshopt_simplifyWithAttributes(
        dst, src, m, points, n, 12, attrs, 8, (c.c_float*2)(0.1, 0.1), 2, locks,
        max(3, m//15*3), 0.045, 32, None)
    if not size or size >= m:
        return None
    lib.meshopt_optimizeVertexCacheStrip(src, dst, size, n)
    stream = (c.c_uint*(size*2))()
    end = lib.meshopt_stripify(stream, src, size, n, 0xffffffff)
    refs = list(original.values())
    result = [[]]
    for index in stream[:end]:
        if index == 0xffffffff:
            result.append([])
        else:
            result[-1].append(refs[index])
    if len(result) > len(rows) or sum(map(len, result)) >= sum(map(len, strips)):
        return None
    return result + [[] for _ in range(len(rows)-len(result))]


def cook(lib, vertex, polygon, cuts):
    positions = list(struct.iter_unpack("<3f", vertex[8:-4]))
    runs = [list(group) for _, group in groupby(groups(polygon, cuts), lambda r:r[0])]
    # Preserve shared boundaries across materials, ordered surfaces and UV clocks.
    locked, seen = set(), set()
    for run in runs:
        points = {positions[struct.unpack_from("<H", ref)[0]] for _,_,refs in run for ref in refs}
        locked.update(points & seen)
        seen.update(points)
    out = []
    full = 0
    for run in runs:
        full += sum(len(row[2]) for row in run)
        reduced = run[0][0] and simplify(lib, positions, run, locked)
        out.extend(reduced or [range(start, start+len(refs)) for _,start,refs in run])
    return full, out

def append(lib, vertex, polygon, cuts):
    full, rows = cook(lib, vertex, polygon, cuts)
    small = sum(map(len, rows))
    if small * 4 > full * 3:
        return None
    # Keep strip ordinals (including empty placeholders) for animation spans.
    # Both counts and original corner references fit 16 bits.
    words = [len(row) for row in rows] + [i for row in rows for i in row]
    tail = struct.pack(f"<{len(words)}HI4s", *words, len(polygon), b"BLOD")
    return polygon + tail, dict(full=full, small=small, prefix=len(polygon))


def inline_map(lib, vertex, polygon, cuts):
    full, rows = cook(lib, vertex, polygon, cuts)
    if sum(map(len, rows)) >= full:
        return None
    words = [len(row) for row in rows] + [i for row in rows for i in row]
    lines = [", ".join(map(str, words[i:i+16])) for i in range(0, len(words), 16)]
    return ("static const uint16_t dotr_viewer_board_map[] = {\n    " +
            ",\n    ".join(lines) + "\n};\n")
