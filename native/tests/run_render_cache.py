#!/usr/bin/env python3
"""Bounded on-chip policy against actual native/SDK packet and animation tests.

Host storage models the 8KiB capacity, not SH-4 cache hardware or timing.
"""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(p).resolve() for p in sys.argv[1:3]);native=Path(__file__).resolve().parents[1]
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
mode=sys.argv[3] if len(sys.argv)>3 else 'unit'
common=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated')]
math=[str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c')]
if mode in ('motion','render'):
    source=(native/f'tests/practice_{mode}_test.c').read_text()
    assert '.capacity=batch.projection_capacity' in source
    source=source.replace('.capacity=batch.projection_capacity','.capacity=512,.bounded=true')
    path=out/f'cache-{mode}-test.c';path.write_text(source)
    exe=out/f'cache-{mode}-test'
    subprocess.run(common+[str(path)]+[str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform')]+math+['-lm','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(out/'disc')],check=True)
else:
    assert mode=='unit'
    exe=out/'render-cache-test'
    subprocess.run(common+[str(native/'tests/render_cache_test.c')]+math+['-lm','-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
