"""Append CACH members for the authored terrain/stage selection to a cooked batch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys

# Physical vertex/polygon pairs in the sealed input MODEL.AFS, in order of
# caches 259..273 (terrain slots 74..83, stage 0..4). The last two share
# vertices but have different polygons. Never infer a pair from adjacency.
FIELD_STREAMS = ((4, 1), (10, 7), (15, 12), (21, 18), (26, 23),
                 (30, 28), (35, 33), (40, 38), (46, 43), (52, 49),
                 (58, 55), (69, 66), (75, 72), (82, 79), (82, 85))


def recook(sdk, stream, catalog):
    """Use the selected SDK's serializer, not cached host structs or header edits."""
    from graphics.tools.prepare_practice_assets import check_terrain_tint_coverage

    stream.seek(0)
    if hashlib.file_digest(stream, "sha256").hexdigest() != (
            "5cbbe429b1ce98e5cc23e4cc457d50612bef6f92df578095547c6b4ab6ea440a"):
        raise ValueError("field stream ordinals require the sealed MODEL.AFS")

    def member(ordinal):
        start, size = catalog[ordinal]
        stream.seek(start)
        return stream.read(size)

    result = {}
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        tool = tmp / "cache"
        sources = ("chunk_model", "chunk_render", "chunk_cache", "chunk_cache_asset",
                   "chunk_toon", "frustum", "geometry", "lighting", "toon")
        subprocess.run([os.environ.get("HOST_CC", "cc"), "-O2", "-std=gnu11",
                        "-ffunction-sections", "-fdata-sections",
                        "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections",
                        "-Itests/pvr-chunk-cache-test/include", "-Iutils/host/chunk/include",
                        "-Ikernel/arch/dreamcast/include", "-Iaddons/include",
                        Path(__file__).resolve().with_name("cook_model_cache.c"),
                        *(f"addons/libPVR/src/pvr_{name}.c" for name in sources),
                        "-lm", "-o", tool], cwd=sdk, check=True)
        vertex, polygon = tmp / "vertex", tmp / "polygon"
        for i, (v, p) in enumerate(FIELD_STREAMS):
            vertex.write_bytes(member(v))
            polygon.write_bytes(member(p))
            output = tmp / f"{i}.cach"
            subprocess.run([tool, vertex, polygon, output], check=True)
            data = output.read_bytes()
            ordinal = 259 + i
            # Existing skeleton, skin and material bindings depend on this
            # exact strip/vertex order. Only the wire header should change.
            if data[:4] != b"CACH" or data[128:] != member(ordinal)[128:]:
                raise ValueError(f"field geometry changed at MODEL member {ordinal}")
            if i < 10:
                check_terrain_tint_coverage(data, "field-cache", 0, len(data), 74+i, 0, 0, 0)
            result[ordinal] = data
    return result


def prepare(batch, cache_cooker, output):
    if output.exists():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        stage = Path(temp)/'prepared'
        payload = stage/'payload'
        payload.mkdir(parents=True)
        spec = json.loads((batch/'data-afs-input.json').read_bytes())
        meta = json.loads((batch/'manifest.json').read_bytes())
        for src in (batch/'payload').iterdir():
            try:
                os.link(src,payload/src.name)
            except OSError:
                shutil.copyfile(src,payload/src.name)
        archive, = [a for a in spec['archives'] if a['source']=='DATA/MODEL.MRG']
        if any(m['kind']=='field-cache' for m in archive['members']):
            raise ValueError("field caches already authored")
        entries = {}
        for m in meta['models']:
            if m['role'] not in ('terrain','stage'):
                continue
            streams = m['streams']
            raw = []
            for key in ('vertex','polygon'):
                ref = streams[key]
                p = payload/ref['sha256']
                data = p.read_bytes()
                if len(data)!=ref['bytes'] or hashlib.sha256(data).hexdigest()!=p.name:
                    raise ValueError("changed compact "+key)
                raw.append(p)
            path = stage/'prepared.cach'
            subprocess.run([cache_cooker.resolve(),*raw,path],check=True)
            data = path.read_bytes()
            sha = hashlib.sha256(data).hexdigest()
            if sha not in entries:
                entries[sha] = len(archive['members'])
                target = payload/sha
                if not target.exists():
                    path.rename(target)
                    meta['payload_count']+=1
                    meta['payload_bytes']+=len(data)
                archive['members'].append(dict(kind='field-cache',file='payload/'+sha,bytes=len(data),
                    sha256=sha,**{k:m[k] for k in ('source_offset','source_bytes','source_sha256')}))
            path.unlink(missing_ok=True)
            m['field_cache'] = dict(sha256=sha, bytes=len(data), afs_ordinal=entries[sha])
        (stage/'data-afs-input.json').write_text(json.dumps(spec,indent=2,sort_keys=True)+'\n')
        (stage/'manifest.json').write_text(json.dumps(meta,separators=(',',':'),sort_keys=True)+'\n')
        stage.rename(output)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('batch','cache_cooker','output'):
        p.add_argument(key,type=Path)
    a = p.parse_args()
    prepare(a.batch,a.cache_cooker,a.output)
