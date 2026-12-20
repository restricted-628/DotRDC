"""Actual native lighting against independent normal/color calculations."""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(p).resolve() for p in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
     '-I'+str(sdk/'utils/pvr-lighting-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),
     '-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),
     str(native/'tests/practice_normal_test.c'),str(hw/'pvr_lighting.c'),
     str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'practice-normal-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'practice-normal-test'),str(out/'disc')],check=True)
