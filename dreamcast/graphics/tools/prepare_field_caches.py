"""Append PCC1 members for the authored terrain/stage selection to a cooked batch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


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
            path = stage/'prepared.pcc'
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
            m['pcc1'] = dict(sha256=sha, bytes=len(data), afs_ordinal=entries[sha])
        (stage/'data-afs-input.json').write_text(json.dumps(spec,indent=2,sort_keys=True)+'\n')
        (stage/'manifest.json').write_text(json.dumps(meta,separators=(',',':'),sort_keys=True)+'\n')
        stage.rename(output)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('batch','cache_cooker','output'):
        p.add_argument(key,type=Path)
    a = p.parse_args()
    prepare(a.batch,a.cache_cooker,a.output)
