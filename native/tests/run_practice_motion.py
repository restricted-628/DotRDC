from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(p).resolve() for p in sys.argv[1:3]);native=Path(__file__).resolve().parents[1]
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
 '-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),
 '-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),
 str(native/'tests/practice_motion_test.c'),*[str(hw/(x+'.c')) for x in
 ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform','pvr_lighting')],
 str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'practice-motion-test')]
if '--effects' in sys.argv:
 sys.argv.remove('--effects')
 vendor=native.parent/'work/KOS-DotRDC-sh4der-review-20261111/addons/libsh4der/upstream'
 cmd+=['-DDOTR_TEST_EFFECTS','-I'+str(vendor.parent.parent/'include'),'-I'+str(vendor/'include'),'-I'+str(vendor/'sh4dow-dc/include'),str(native/'src/renderer/effects.c'),str(vendor/'src/sh4der_core.c'),str(vendor/'src/sh4der_blade.c'),str(vendor/'sh4dow-dc/src/sh4dow_dc.c')]
subprocess.run(cmd,check=True)
subprocess.run([str(out/'practice-motion-test'),str(out/'disc'),*sys.argv[3:]],check=True)
