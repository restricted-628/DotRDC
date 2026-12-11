"""Rebuild changed C units without recompiling the unchanged overlay catalogue.

Only for a sectioned full build whose configuration, generated wrappers,
headers and auxiliary inputs still match. An explicit --resident-data rebuild
can regenerate the resident object from the verified ELF. Never modify the parent.
"""
import argparse
import collections
import concurrent.futures
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from effect_entries import ROOT, generate
from core_sources import (PS2_BOOT_SOURCES, PS2_VU_SOURCES, PS2_DEVICE_SOURCES, PS2_LIBC_SOURCES,
                          ps2_movie_sources, verify_core_providers)

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def refresh(base,cc,elf,force,jobs,rebuild_resident=False,effect_modules=None):
    base=base.resolve()
    r=json.loads((base/'report.json').read_text())
    def require(ok,why):
        if not ok: raise SystemExit(why+'; use a fresh full build')
    require(subprocess.check_output([cc,'--version'],text=True).splitlines()[0]==r['compiler'],
            'compiler mismatch')
    require('-ffunction-sections' in r['flags'] and (base/'entries/inventory.json').is_file(),
            'not a full sectioned catalogue')
    verify_core_providers(r)
    inputs=r['input_sha256']
    generator='dreamcast/resident_data.py'
    table_generator='dreamcast/effect_tables.py'
    table_sources=()
    if effect_modules:
        from effect_tables import TABLE_SOURCES
        table_sources=TABLE_SOURCES
        require(table_generator in inputs and (r.get('module_tables') or {}).get('object')=='effect_tables.o',
                'no existing effect table provider')
    if rebuild_resident:
        from resident_data import RESIDENT_SOURCES
        require(generator in inputs and r.get('resident_data')=='resident_data.o','no resident data object')
    for name,h in inputs.items():
        if rebuild_resident and name in RESIDENT_SOURCES: continue
        if effect_modules and name in table_sources: continue
        require((ROOT/name).is_file() and digest(ROOT/name)==h,'changed input '+name)
    for folder in ['include','src','dreamcast/effects']:
        for p in (ROOT/folder).rglob('*'):
            if p.suffix in ('.h','.inc'): require(str(p.relative_to(ROOT)) in inputs,'new header '+str(p))
    paths={p.relative_to(ROOT) for p in (ROOT/'src').rglob('*.c')}
    sources=paths - PS2_BOOT_SOURCES - PS2_VU_SOURCES - PS2_DEVICE_SOURCES - PS2_LIBC_SOURCES - ps2_movie_sources(paths)
    require(sources=={Path(u['source']) for u in r['units']},'different source list')
    require(set(force)<={u['source'] for u in r['units']},'unknown forced source')
    out=Path(tempfile.mkdtemp(prefix='refresh-',dir=base.parent))
    print(out,flush=True)
    generate(elf.resolve(),out/'entries',[])
    entries=lambda d:{p.name:digest(p) for p in (d/'entries').iterdir() if p.is_file()}
    require(entries(base)==entries(out),'changed generated entry')
    for path in base.iterdir():
        if rebuild_resident and path.name in ('resident_data.S','resident_data.o'): continue
        if effect_modules and path.name in ('effect_tables.S','effect_tables.o'): continue
        if path.is_file() and path.name!='report.json':
            shutil.copyfile(path,out/path.name)
    if rebuild_resident:
        from resident_data import emit
        before={name:digest(ROOT/name) for name in RESIDENT_SOURCES}
        emit(elf.resolve(),out/'resident_data.S')
        subprocess.run([cc,'-ml','-m4-single','-c',out/'resident_data.S','-o',out/'resident_data.o'],check=True)
        require(all(digest(ROOT/name)==h for name,h in before.items()),'resident generator changed during build')
        inputs.update(before)
    if effect_modules:
        from effect_tables import emit_tables
        before={name:digest(ROOT/name) for name in table_sources}
        modules=emit_tables(effect_modules.resolve(),out/'effect_tables.S')
        subprocess.run([cc,'-ml','-m4-single','-Wa,--isa=sh4','-c',out/'effect_tables.S',
                        '-o',out/'effect_tables.o'],check=True)
        require(all(digest(ROOT/name)==h for name,h in before.items()),'table generator changed during build')
        inputs.update(before)
        r['module_tables']=dict(object='effect_tables.o',modules=modules)
    def unit(u):
        src=ROOT/u['source']
        rel=Path(u['source']).with_suffix('.o')
        dest=out/rel; dest.parent.mkdir(exist_ok=True,parents=True)
        flags=[('-I'+str(out)) if x=='-I'+str(base) else x for x in u['flags']]
        h=digest(src);u['flags']=flags
        if h==u['source_sha256'] and u['source'] not in force:
            if u['state']=='object': shutil.copyfile(base/rel,dest)
            log=(base/rel).with_suffix('.log')
            if log.exists(): shutil.copyfile(log,dest.with_suffix('.log'))
            return False
        path=out/'entries'/src.name if (u['entry'] or '').startswith('dotr_play_') else src
        proc=subprocess.run([cc,*flags,'-c',path,'-o',dest],cwd=ROOT,capture_output=True)
        if proc.stderr:dest.with_suffix('.log').write_bytes(proc.stderr)
        require(h==digest(src),'source changed during compile '+u['source'])
        u.update(state='rejected' if proc.returncode else 'object',source_sha256=h,
                 errors=[line for line in proc.stderr.decode(errors='replace').splitlines()
                         if 'error:' in line.lower()])
        if not proc.returncode:
            b=dest.read_bytes()
            require(b[:7]==b'\x7fELF\x01\x01\x01' and struct.unpack_from('<HH',b,16)==(1,42)
                    and struct.unpack_from('<I',b,36)[0]&31==9,'invalid SH-4 object')
        return True
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        changed=list(pool.map(unit,r['units']))
    r['totals']=dict(collections.Counter(u['state'] for u in r['units']))
    r['refresh']={'parent':str(base),'parent_report':digest(base/'report.json'),
                  'rebuilt':[u['source'] for c,u in zip(changed,r['units']) if c],
                  'rebuilt_resident_data':rebuild_resident,'rebuilt_effect_tables':bool(effect_modules)}
    (out/'report.json').write_text(json.dumps(r,indent=2)+'\n')
    print(r['totals'], 'rebuilt:',sum(changed),flush=True)
    return bool(r['totals'].get('rejected'))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path);p.add_argument('cc');p.add_argument('elf',type=Path)
    p.add_argument('--force',action='append',default=[]);p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--resident-data',action='store_true')
    p.add_argument('--effect-modules',type=Path,help='regenerate original numeric effect tables')
    a=p.parse_args()
    raise SystemExit(refresh(a.build,a.cc,a.elf,a.force,a.jobs,a.resident_data,a.effect_modules))
