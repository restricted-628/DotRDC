#!/usr/bin/env python3
from math_provider import math_sdk, host_math_flags
import json,subprocess,sys
from pathlib import Path
sdk,original,candidate=(Path(p).resolve() for p in sys.argv[1:]);native=Path(__file__).resolve().parents[1];sys.path.insert(0,str(native/'tools'))
from restrip_practice import decode,encode,restrip
# Degenerate connectors, duplicate faces, reversed winding and UV/deformation
# seams must survive as the same oriented nondegenerate triangle multiset.
a=(0,0,0,0,0);b=(1,0,0,0,0);c=(2,0,0,0,0);d=(3,0,0,0,0)
for strips in ([[a,b,c,d]],[[a,b,c],[a,b,c]],[[a,b,c],[a,c,b]],[[a,b,c,c,b,d]],[[a,b,c],[b,a,(0,0,1,0,0)]]):
 for maximum in (3,4,256):restrip(strips,maximum)
report=json.loads((candidate/'report.json').read_text());names=[m['name'] for m in report['models']]
v,r=decode((original/names[0]).read_bytes());corners=r[0][1]
(candidate/'large-strip-test.CHK').write_bytes(encode(v,[(r[0][0],[corners[i%len(corners)] for i in range(4096)])]))
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw';exe=candidate/'sdk-validate'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
 '-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),str(native/'tests/restrip_native_test.c')]
cmd += [str(hw/(s+'.c')) for s in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform')]
cmd += [str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(exe)]
subprocess.run(cmd,check=True);subprocess.run([str(exe),str(original),str(candidate),*names],check=True)
