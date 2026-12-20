#!/usr/bin/env python3
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();native=Path(__file__).resolve().parents[1]
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(native/'tests/practice_render_test.c'),*[str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry')],str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'practice-render-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'practice-render-test'),str(out/'disc'),*sys.argv[3:]],check=True)
