"""Compare campaign submission batching with the previous per-strip packet stream."""
from pathlib import Path
from math_provider import math_sdk
import subprocess,sys
out=Path(sys.argv[1]).resolve();native=Path(__file__).resolve().parents[1]
sdk=math_sdk()
shz=sdk/'addons/libsh4zam/upstream'
source=(native/'src/renderer/campaign_video.inc').read_text()
start=source.index('static pvr_vertex_t stone_packets[256]')
end=source.index('typedef struct {\n    float eye_y',start)
code=source[start:end]
# Exercise the actual production clipping code twice; only its submission
# sink changes. This test verifies batching, not the clipping algorithm.
clip=code[code.index('static void clipped_triangle'):].replace('clipped_triangle','reference_clipped_triangle').replace('stone_submit','reference_submit')
(out/'campaign_packet_impl.inc').write_text(code+'\n'+clip)
subprocess.run(['cc','-std=gnu17','-O1','-g','-ffp-contract=off','-fsanitize=address,undefined',
 '-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(shz/'include'),'-I'+str(native/'include'),
 '-I'+str(out),'-I'+str(out/'generated'),str(native/'tests/campaign_packet_test.c'),
 str(shz/'source/sw/shz_xmtrx_sw.c'),str(shz/'source/sw/shz_matrix_sw.c'),'-lm','-o',str(out/'campaign-packet-test')],check=True)
subprocess.run([str(out/'campaign-packet-test'),str(out/'disc/ASSETS/STONE.BIN')],check=True)
