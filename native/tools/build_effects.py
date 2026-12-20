#!/usr/bin/env python3
"""Package C400/C401 for independent fixed-P1 lifetimes in the campaign."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import shutil
import tempfile

def run(*args):
    subprocess.run(list(map(str,args)),check=True)

def main():
    p=argparse.ArgumentParser()
    p.add_argument('out',type=Path)
    p.add_argument('--base',type=lambda x:int(x,0),default=0x8c100000)
    a=p.parse_args();out=a.out.resolve();root=Path(__file__).resolve().parents[1]
    sdk=Path(os.environ['KOS_BASE']);published=out/'overlays';published.mkdir(parents=True,exist_ok=True)
    # The SDK tools deliberately create new directories. Preserve each complete
    # generation and publish its outputs only after every step succeeds.
    ovl=Path(tempfile.mkdtemp(prefix='generation-',dir=published))
    tool=Path(os.environ['KOS_CC_BASE'])/'bin'/os.environ.get('KOS_CC_PREFIX','sh-elf')
    project=[sys.executable,'-B',sdk/'utils/kos-overlay/project.py']
    config=ovl/'overlays.json'
    config.write_text(json.dumps(dict(version=1,slots=[
        dict(name='cloud',profile='p1',base=a.base,bytes=16384),
        dict(name='ribbon',profile='p1',base=a.base+16384,bytes=8192)],
        members=[dict(name='c400',slot='cloud',elf='c400.elf'),
                 dict(name='c401',slot='ribbon',elf='c401.elf')]),indent=2)+'\n')
    run(*project,'layout',config,ovl/'layout')
    flags=['-std=gnu17','-O2','-g0','-Wall','-Wextra','-Werror','-fno-strict-aliasing',
           '-I'+str(root/'include'),'-I'+str(out/'generated')]
    module=['-Wa,--isa=sh4','-ffreestanding','-fno-builtin','-fno-pic','-fno-PIE',
            '-fno-common','-fno-unwind-tables','-fno-asynchronous-unwind-tables']
    for number in [400,401]:
        name='c'+str(number)
        run('kos-cc',*flags,*module,
            '-Dplatform_event=module_event','-c',root/'src'/f'{name}.c','-o',ovl/f'{name}.o')
        run('kos-cc',*flags,*module,f'-DMEMBER_ID={number}','-c',root/'src/effect_module.c','-o',ovl/f'{name}-entry.o')
        run(str(tool)+'-ld','-m','shlelf','--fatal-warnings','-T',ovl/'layout'/f'member_{name}.ld',
            '-T',sdk/'utils/kos-overlay/fixture.ld',ovl/f'{name}.o',ovl/f'{name}-entry.o','-o',ovl/f'{name}.elf')
        assert not subprocess.check_output([str(tool)+'-nm','-u',str(ovl/f'{name}.elf')]).strip()
    run(*project,'package',config,ovl/'packages')
    for name in ['overlay','package','sha256']:
        run('kos-cc',*flags,'-c',sdk/'addons/libkosoverlay'/f'{name}.c','-o',ovl/f'loader-{name}.o')
    run('kos-cc',*flags,'-I'+str(ovl/'packages'),'-c',ovl/'packages/dco_project.c','-o',ovl/'catalog.o')
    text=(sdk/'utils/ldscripts/shlelf.xc').read_text()
    boundary='_end = .; PROVIDE (end = .);'
    assert text.count(boundary)==1
    slots=(ovl/'layout/slots.ld').read_text()
    (ovl/'resident.ld').write_text(text.replace(boundary,'_dotr_resident_end = .;\n'+slots+boundary))
    (out/'disc').mkdir(exist_ok=True)
    for name in ['c400','c401']:
        (out/'disc'/f'{name.upper()}.DCO').write_bytes((ovl/'packages'/f'member_{name}.dco').read_bytes())
    shutil.copytree(ovl,published,dirs_exist_ok=True)
    (published/'prepared').write_text('Two independent slots, 24576 reserved bytes\n')

if __name__=='__main__':main()
