"""Optional actor repack. Preserve AFS ordinals, viewer and direct texture reads."""
from concurrent.futures import ThreadPoolExecutor
import ctypes as c
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from storage.tools.pack_data_afs import align
from storage.tools import actor_strips, board_lod

PATH = "DATA/MONSTER.AFS"


def host_codec(sdk, work):
    if sys.byteorder != "little":
        raise ValueError("actor VQ requires a little-endian cooker")
    vq = sdk / "addons/libVQ"
    lz = sdk / "addons/libLZ4/upstream/lib"
    target = work / "actors.so"
    subprocess.run(["cc", "-O3", "-std=c11", "-shared", "-fPIC", "-I", vq,
                    Path(__file__).with_name("actor_vq.c"), vq/"vq.c",
                    lz/"lz4.c", lz/"lz4hc.c", "-lm", "-o", target], check=True)
    codec = c.CDLL(str(target.resolve()))
    codec.actor_vq.argtypes = [c.c_char_p, c.c_uint, c.c_void_p,
                               c.POINTER(c.c_uint), c.POINTER(c.c_uint)]
    return codec


def motion_lanes(raw):
    """Keep every tick and XYZ bit. Group keys in bounded SH-4 restore tiles."""
    counts, keys = bytearray(), bytearray()
    pos = 0
    while pos < len(raw):
        if pos+4 > len(raw):
            raise ValueError("short actor track")
        count, = struct.unpack_from("<I", raw, pos)
        end = pos+4+16*count
        if end > len(raw):
            raise ValueError("short actor key stream")
        counts.extend(raw[pos:pos+4])
        keys.extend(raw[pos+4:end])
        pos = end
    if len(counts) > 4096 or not keys:
        return None
    # The uncompressed prefix lets the decoder bound and cross-check the
    # count table before restoring the original count/key interleave.
    n = len(counts)//4
    for start in range(0, len(keys), 512*16):
        tile = keys[start:start+512*16]
        for lane in range(16):
            counts.extend(tile[lane::16])
    return struct.pack("<I", n), bytes(counts)


def encode(codec, role, raw):
    n = len(raw)
    if role == "texture":
        size = 2048 + n//8
        if n % 256 or align(size) >= align(n):
            return None
        data = c.create_string_buffer(size)
        error, peak = c.c_uint(), c.c_uint()
        status = codec.actor_vq(raw, n//2, data, c.byref(error), c.byref(peak))
        if status < 0:
            raise ValueError("libVQ training failed")
        if status:
            return data.raw, dict(rgb_sse=error.value, peak=peak.value)
    elif n > 2048:
        # One independent block per member. Never expand a read.
        tmp = c.create_string_buffer(n)
        best = None
        bound = align(n)
        streams = [(b"", raw)]
        if role == "motion" and (lanes := motion_lanes(raw)):
            streams.append(lanes)
        for prefix, stream in streams:
            count = codec.LZ4_compress_HC(stream, tmp, n, n, 9)
            if not count or align(count + len(prefix)) >= bound:
                continue
            decoded = c.create_string_buffer(n)
            if codec.LZ4_decompress_safe(tmp, decoded, count, n) != n or decoded.raw != stream:
                raise ValueError("LZ4 round trip failed")
            best = prefix + tmp.raw[:count], ({"lanes": True} if prefix else {})
            bound = align(count + len(prefix))
        return best
    return None


def packed_length(item):
    return (0xc0000000 if item.get("lanes") else 0x80000000) | item["size"]


def encode_polygon(codec, converter, vertex, raw, cuts, lod=None):
    baseline = encode(codec, "body", raw)
    data, bounds = actor_strips.optimize(converter, vertex, raw, cuts)
    if lod:
        tier = board_lod.append(lod, vertex, data, set(bounds.values()))
        if tier:
            payload, detail = tier
            encoded = encode(codec, "body", payload)
            if encoded and align(len(encoded[0])) <= align(len(raw)):
                return encoded[0], dict(decoded=len(payload), boundaries=bounds, lod=detail)
    if len(data) >= len(raw):
        return baseline
    candidate = encode(codec, "body", data)
    # A smaller decoded stream need not compress as well. Never add a GD sector.
    if not candidate or align(len(candidate[0])) > align(len(baseline[0]) if baseline else len(raw)):
        return baseline
    return candidate[0], dict(decoded=len(data), boundaries=bounds)


def compact(sdk, dest, stream, catalog, pages, pinned, inline, actors, cuts):
    roles = dict(inline)
    excluded = set(pinned)
    for row in pages:
        cut = 5 + len(row["clips"])
        animated = any(row.get(k) for k in ("program", "graded", "blink", "multi", "compiled"))
        for i, key in enumerate(row["ordinals"]):
            role = "body" if i < 5 else "motion" if i < cut else "texture"
            if roles.setdefault(key, role) != role:
                excluded.add(key)
            if role == "texture" and (animated or row["books"][i-cut]):
                excluded.add(key)
    target = dest / "files" / PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    directory = bytearray(align(16+8*len(catalog)))
    struct.pack_into("<4sI", directory, 0, b"AFS\0", len(catalog))
    changed = {}
    polygons = {p:v for v,p in actors.values()}
    converter = sdk / "utils/pvr-model-convert/pvr-model-convert"
    with tempfile.TemporaryDirectory() as temp, target.open("xb") as out:
        codec = host_codec(sdk, Path(temp))
        default = Path(__file__).resolve().parents[3]/"build/dreamcast/tools/meshoptimizer"
        source = os.environ.get("DOTR_MESHOPTIMIZER", default if default.is_dir() else None)
        lod = board_lod.build(Path(source), Path(temp)) if source else None
        # The viewer also reads physical 0. Never rewrite its raw spans.
        # Both board aliases share one small resident corner map instead.
        viewer_lod = None
        if lod and actors[0][1] in pinned:
            def read(key):
                offset, length = catalog[key]
                stream.seek(offset)
                return stream.read(length)
            vertex, polygon = actors[0]
            viewer_lod = board_lod.inline_map(lod, read(vertex), read(polygon), cuts[polygon])
        out.write(directory)
        with ThreadPoolExecutor(max_workers=4) as pool:
            # Bound outstanding payloads even on Python versions without
            # Executor.map(buffersize). Emit in original ordinal order.
            for start in range(0, len(catalog), 96):
                jobs = []
                for key, (offset, n) in enumerate(catalog[start:start+96], start):
                    stream.seek(offset)
                    raw = stream.read(n)
                    if len(raw) != n:
                        raise ValueError("truncated source member")
                    job = None
                    if key in roles and key not in excluded:
                        if key in polygons:
                            start_v, size_v = catalog[polygons[key]]
                            stream.seek(start_v)
                            job = pool.submit(encode_polygon, codec, converter, stream.read(size_v), raw, cuts[key], lod)
                        else:
                            job = pool.submit(encode, codec, roles[key], raw)
                    jobs.append((key, raw, job))
                for key, data, job in jobs:
                    encoded = job.result() if job else None
                    if encoded:
                        data, metrics = encoded
                        changed[key] = dict(role=roles[key], original=catalog[key][1],
                                            size=len(data), sha256=sha256(data).hexdigest(), **metrics)
                    struct.pack_into("<II", directory, 8+key*8, out.tell(), len(data))
                    out.write(data)
                    out.write(bytes(align(len(data))-len(data)))
                if start % 1920 == 0:
                    print("MONSTER.AFS:", start+len(jobs), "/", len(catalog), flush=True)
        out.seek(0)
        out.write(directory)
    for row in pages:
        cut = 5 + len(row["clips"])
        row["lz4"] = {}
        for i, key in enumerate(row["ordinals"]):
            if key not in changed:
                continue
            item = changed[key]
            if i < cut:
                if "decoded" in item:
                    if i != 1:
                        raise ValueError("non-polygon actor alias")
                    bounds = item["boundaries"]
                    if bounds[max(bounds)] > row["strips"] or max(bounds) != row["strips"]:
                        raise ValueError("actor strip count mismatch")
                    for span in actor_strips.spans(row):
                        span[:2] = bounds[span[0]], bounds[span[1]]
                row["lz4"][key] = item
            else:
                row["books"][i-cut] = 256
                row["surfaces"][i-cut][2] = [item["sha256"], item["size"]]
    receipt = dest / "compact-monsters.json"
    receipt.write_text(json.dumps(changed, sort_keys=True, indent=2)+"\n")
    return target, receipt, directory, changed, viewer_lod
