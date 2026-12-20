"""Compare production cached triangle clipping against KOS Compact emission."""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import re,sys,subprocess
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
source=(native/'src/renderer/practice_video.inc').read_text()
a=source.index('static int practice_mesh_emit_clipped(');b=source.index('static void practice_draw_mesh',a)
helper=source[a:b].replace('practice_filter_cached_strip','cached_filter').replace('practice_begin_cached_strip','cached_begin').replace('practice_pose_prepare','prepare')
context='''
static struct {pvr_chunk_cache_draw_t cached_draw;void *motion_data;practice_motion_t motion;} practice_meshes[1];
static pvr_vertex_t practice_clip[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
static pvr_vertex_t practice_workspace[PRACTICE_STRIP_MAX] __attribute__((aligned(32)));
static unsigned practice_stage_brightness=128;
'''
test=(native/'tests/practice_motion_test.c').read_text().replace('int main(',context+helper+'\nint main(')
needle='                    ++clipped_draws;'
test=test.replace(needle,'''                    size_t expected_count=sink.emitted_vertices;
                    pvr_vertex_t *expected=malloc(expected_count*sizeof(*expected));assert(expected);
                    memcpy(expected,output,expected_count*sizeof(*expected));
                    practice_meshes[0].cached_draw=draw;practice_meshes[0].motion=motion;practice_meshes[0].motion_data=data;
                    texture=~0u;assert(!pvr_geometry_sink_init_memory(&sink,output,1000000));
                    assert(!practice_mesh_emit_clipped(0,&close_frustum,PVR_CHUNK_CLIP_SPLIT,&sink,&result));
                    assert(expected_count==sink.emitted_vertices);
                    assert(!memcmp(expected,output,expected_count*sizeof(*expected)));
                    free(expected);
'''+needle,1)
path=out/'cached-clip-test.c';path.write_text(test)
sw=math_sdk()/'addons/libsh4zam/upstream/source/sw';hw=sdk/'kernel/arch/dreamcast/hardware/pvr'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(path)]
cmd += [str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform','pvr_lighting')]
cmd += [str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'cached-clip-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'cached-clip-test'),str(out/'disc'),'lighting'],check=True)
print('CACHED CLIP PASS exact KOS output for animated close views; host only')
