#!/usr/bin/env python3
"""Exercise actual board packet recording against immediate host emission."""
from math_provider import math_sdk, host_math_flags
import re
import subprocess
import sys
from pathlib import Path

sdk, out = (Path(p).resolve() for p in sys.argv[1:])
native = Path(__file__).resolve().parents[1]
source = (native / 'src/renderer/practice_video.inc').read_text()
def function(name):
    match = re.search(r'^static [^\n(]*\b' + name + r'\([^;]*?\)\s*\{', source, re.M)
    assert match, name
    end = source.index('{', match.start()) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[match.start():end] + '\n'

code = r'''
#include <dc/pvr_chunk_cache.h>
#include "practice_batch.h"
#include "practice_motion.h"
#include "renderer_effects.h"
#include "practice_lighting.h"
#include "practice_shadow.h"
#include "practice_assets.h"
#include "practice_catalog.h"
#include "practice_view.h"
#include "practice_clip.h"
#include "tutorial.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8;
static size_t limit_capacity=65536, initial_capacity=16384, captured, matrix_calls;
static unsigned char immediate[2*1024*1024];
static float layer;
static practice_light_work_t host_light_work;
static practice_light_work_t *practice_light_work=&host_light_work;
static bool focus;
static unsigned focus_z,focus_x=3,zoom;
static tutorial_state_t state;
const tutorial_state_t *tutorial_state(void) {return &state;}
static pvr_poly_hdr_t practice_headers[3][PRACTICE_TEXTURE_COUNT];
static pvr_poly_hdr_t practice_field_headers[PRACTICE_TEXTURE_COUNT];
static bool practice_texture_live[PRACTICE_TEXTURE_COUNT];
static struct {void *p;size_t bytes;} tracked[32];
static size_t live_bytes,peak_bytes,allocation_calls,fail_at;
static void *track(void *p,size_t bytes) {
    if(!p)return NULL;
    for(unsigned i=0;i<32;++i)if(!tracked[i].p) {
        tracked[i].p=p;tracked[i].bytes=bytes;live_bytes+=bytes;
        if(live_bytes>peak_bytes)peak_bytes=live_bytes;return p;
    }
    abort();
}
static void tracked_free(void *p) {
    for(unsigned i=0;i<32;++i)if(p&&tracked[i].p==p) {
        live_bytes-=tracked[i].bytes;tracked[i].p=NULL;break;
    }
    free(p);
}
static void *memalign(size_t alignment,size_t size) {
    if(++allocation_calls==fail_at)return NULL;
    return track(aligned_alloc(alignment,size),size);
}
static void *tracked_calloc(size_t n,size_t size) {
    if(++allocation_calls==fail_at)return NULL;
    return track(calloc(n,size),n*size);
}
int pvr_prim(const void *p,size_t n) {
    assert(captured+n<=sizeof(immediate));memcpy(immediate+captured,p,n);captured+=n;return 0;
}
int pvr_list_prim(pvr_list_t list,const void *p,size_t n) {(void)list;return pvr_prim(p,n);}
void pvr_mod_compile(pvr_mod_hdr_t *p,pvr_list_t l,uint32_t m,uint32_t c) {(void)p;(void)l;(void)m;(void)c;abort();}
static void practice_matrix(matrix_t *m,float x,float y,float z,float scale,float mirror) {
    ++matrix_calls;practice_view_matrix(m,zoom,focus,focus_x,focus_z,x,y,z,scale,mirror);
}
'''
code += source[source.index('static struct {'):source.index('static bool practice_renderer_init')]
code = code.replace('#define PRACTICE_BOARD_PACKET_CAPACITY (2048u*1024u/sizeof(pvr_vertex_t))',
                    '#define PRACTICE_BOARD_PACKET_CAPACITY limit_capacity')
code=code.replace('#define PRACTICE_BOARD_PACKET_INITIAL (512u*1024u/sizeof(pvr_vertex_t))', '#define PRACTICE_BOARD_PACKET_INITIAL initial_capacity')
code += '#define free tracked_free\n#define calloc tracked_calloc\n'
for name in ('practice_scratch_prepare','practice_is_board_texture','practice_note_board_texture_changes','practice_filter_strip', 'practice_begin_strip', 'practice_filter_cached_strip',
             'practice_begin_cached_strip', 'practice_pose_resolve', 'practice_pose_prepare', 'practice_pose_color', 'practice_mesh_emit_clipped', 'practice_draw_mesh', 'practice_draw_terrain_tiles',
             'practice_board_prepare','practice_field_preview'):
    code += function(name)
code += '#undef free\n#undef calloc\n'
code += r'''
static void verify(void) {
    practice_board_prepare();assert(practice_board_ready);
    assert(practice_board_sink.destination.memory.vertices==practice_board_packets);
    assert(practice_board_sink.destination.memory.capacity==practice_board_sink.emitted_vertices);
    assert(practice_board_sink.emitted_vertices*sizeof(pvr_vertex_t)<1024*1024);
    for(unsigned pass=0;pass<3;++pass) {
        captured=0;practice_pass=pass;practice_material_current=~0u;
        practice_draw_terrain_tiles();
        assert(captured==practice_board_count[pass]*sizeof(pvr_vertex_t));
        assert(!memcmp(immediate,practice_board_packets+practice_board_start[pass],captured));
    }
    size_t before=matrix_calls;practice_board_prepare();assert(matrix_calls==before+1);
}
int main(int argc,char **argv) {
    assert(argc==3);
    bool models[PRACTICE_MODEL_COUNT]={0};models[0]=true;
    practice_meshes[0].batch_spans=(void *)1;
    practice_meshes[0].batch.capacity=8192;practice_meshes[0].batch.projection_capacity=4096;
    practice_scratch_prepare(models);assert(live_bytes==8192*32+4096*16);
    practice_meshes[0].batch.capacity=1024;practice_meshes[0].batch.projection_capacity=256;
    peak_bytes=live_bytes;practice_scratch_prepare(models);
    assert(live_bytes==1024*32+256*16&&peak_bytes==8192*32+4096*16);
    size_t before_calls=allocation_calls;practice_scratch_prepare(models);assert(allocation_calls==before_calls);
    practice_meshes[0].batch.capacity=8192;practice_meshes[0].batch.projection_capacity=4096;
    peak_bytes=live_bytes;practice_scratch_prepare(models);
    assert(peak_bytes==8192*32+4096*16); /* No old/new packet buffer overlap. */
    fail_at=allocation_calls+1;practice_meshes[0].batch.capacity=16384;
    practice_scratch_prepare(models);assert(!practice_batch_packets&&!practice_batch_capacity);
    fail_at=allocation_calls+1;practice_scratch_prepare(models);assert(!practice_batch_packets);
    fail_at=0;practice_scratch_prepare(models);assert(practice_batch_capacity==16384);
    fail_at=allocation_calls+1;practice_meshes[0].batch.projection_capacity=8192;
    practice_scratch_prepare(models);assert(!practice_projection.vertices&&!practice_projection.capacity);
    fail_at=0;practice_scratch_prepare(models);assert(practice_projection.capacity==8192);
    models[0]=false;practice_scratch_prepare(models);assert(live_bytes==0);
    memset(practice_meshes,0,sizeof(practice_meshes));
    puts("DOTR SCRATCH RESIZE PASS shrink=1 growth_no_overlap=1 unchanged_no_alloc=1 allocation_failure_fallback=1 retry=1 release=1");
    memset(state.terrain,7,49);memset(practice_texture_live,1,sizeof(practice_texture_live));
    for(unsigned p=0;p<3;++p)for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)
        memset(&practice_headers[p][i],(p*PRACTICE_TEXTURE_COUNT+i)%255,sizeof(pvr_poly_hdr_t));
    for(unsigned which=0;which<10+PRACTICE_STAGE_COUNT;++which) {
        unsigned id=which<10?practice_terrain_models[which]:PRACTICE_STAGE_FIRST+which-10;
        const practice_model_t *a=&practice_models[id];char path[1024];
        snprintf(path,sizeof(path),"%s%s",argv[1],a->path+3);
        FILE *f=fopen(path,"rb");assert(f);void *b=malloc(a->bytes);
        assert(b&&fread(b,1,a->bytes,f)==a->bytes);fclose(f);practice_meshes[id].bytes=b;
        pvr_chunk_model_t m={.vertex_words=(uint32_t *)b+2,.vertex_word_count=a->vwords,
            .polygon_words=(uint16_t *)((uint32_t *)b+2+a->vwords),.polygon_word_count=a->pwords,
            .center={a->center[0],a->center[1],a->center[2]},.radius=a->radius};
        pvr_chunk_model_view_t view;pvr_chunk_model_plan_requirements_t req;
        assert(pvr_chunk_model_open(&m,&view)==0&&pvr_chunk_model_plan_query(&view,&req)==0);
        practice_meshes[id].index=calloc(req.vertex_index_entries,sizeof(*practice_meshes[id].index));
        assert(pvr_chunk_model_plan_build(&view,practice_meshes[id].index,req.vertex_index_entries,&practice_meshes[id].plan)==0);
        pvr_chunk_cache_requirements_t cr;pvr_chunk_model_cache_t cache;
        assert(pvr_chunk_model_cache_query(&practice_meshes[id].plan,&cr)==0);
        practice_meshes[id].cache_storage=aligned_alloc(cr.alignment,cr.bytes);
        assert(pvr_chunk_model_cache_build(&practice_meshes[id].plan,practice_meshes[id].cache_storage,cr.bytes,NULL,NULL,&cache)==0);
        assert(pvr_chunk_model_cache_draw_prepare(&cache,&practice_meshes[id].cached_draw)==0);
    }
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id)if(practice_meshes[id].bytes) {
        size_t strips=practice_meshes[id].cached_draw.cache.strip_count;
        practice_meshes[id].batch_spans=calloc(strips,sizeof(practice_batch_span_t));
        assert(practice_batch_prepare(&practice_meshes[id].batch,&practice_meshes[id].cached_draw,practice_meshes[id].batch_spans,strips,PRACTICE_TEXTURE_COUNT)==0);
        printf("FIELD LISTS id=%u op=%zu pt=%zu tr=%zu\n",id,practice_meshes[id].batch.count[0],practice_meshes[id].batch.count[1],practice_meshes[id].batch.count[2]);
        if(practice_meshes[id].batch.capacity>practice_batch_capacity)practice_batch_capacity=practice_meshes[id].batch.capacity;
    }
    practice_batch_packets=aligned_alloc(32,practice_batch_capacity*sizeof(pvr_vertex_t));assert(practice_batch_packets);
    size_t preview_peak=0;
    for(unsigned which=0;which<10;++which)for(unsigned side=0;side<2;++side)for(unsigned tick=0;tick<128;++tick) {
        captured=0;layer=100;state.frame=tick;float x=side?6:538;
        practice_field_preview(which,x,336);assert(captured>0);
        pvr_vertex_t *v=(pvr_vertex_t *)immediate;
        unsigned count=0;
        for(size_t i=0;i<captured/sizeof(*v);++i)if(v[i].flags==PVR_CMD_VERTEX||v[i].flags==PVR_CMD_VERTEX_EOL) {
            if(!(v[i].x>=x+3-.001f&&v[i].x<=x+93+.001f&&v[i].y>=339*(480.0f/448)-.001f&&v[i].y<=400*(480.0f/448)+.001f)) {fprintf(stderr,"preview bounds field=%u side=%u tick=%u x=%f y=%f\n",which,side,tick,v[i].x,v[i].y);abort();}
            assert(v[i].z>=.001f&&v[i].z<=.1f);++count;
        }
        assert(count>0&&layer==100);
        if(captured>preview_peak)preview_peak=captured;
        assert(captured<=65536); /* Leave half the existing UI reserve for panels/cards. */
    }
    printf("DOTR TERRAIN PREVIEW PASS fields=10 sides=2 rotation_frames=128 viewport_bounds=1 reciprocal_W_depth=1 shared_textures=1 peak_bytes=%zu\n",preview_peak);
    free(practice_batch_packets);practice_batch_packets=NULL;practice_batch_capacity=0;
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {free(practice_meshes[id].batch_spans);practice_meshes[id].batch_spans=NULL;}
    peak_bytes=live_bytes;verify();
    printf("DOTR BOARD RAM initial_bytes=%zu transient_peak_bytes=%zu resident_bytes=%zu\n",initial_capacity*32,peak_bytes,live_bytes);
    assert(peak_bytes<2048*1024); /* Includes compaction destination. */
    FILE *capture=fopen(argv[2],"wb");assert(capture);
    for(unsigned pass=0;pass<3;++pass) {
        uint32_t count=practice_board_count[pass];assert(fwrite(&count,4,1,capture)==1);
        assert(fwrite(practice_board_packets+practice_board_start[pass],32,count,capture)==count);
    }
    assert(!fclose(capture));
    bool needed[PRACTICE_TEXTURE_COUNT];memcpy(needed,practice_texture_live,sizeof(needed));
    unsigned monster=0,board=0;
    while(monster<PRACTICE_TEXTURE_COUNT&&practice_is_board_texture(monster))++monster;
    while(board<PRACTICE_TEXTURE_COUNT&&!practice_is_board_texture(board))++board;
    assert(monster<PRACTICE_TEXTURE_COUNT&&board<PRACTICE_TEXTURE_COUNT);
    unsigned generation=practice_texture_generation;size_t calls=matrix_calls;
    needed[monster]=false;practice_note_board_texture_changes(needed);practice_board_prepare();
    assert(practice_texture_generation==generation&&matrix_calls==calls+1);
    memcpy(practice_texture_live,needed,sizeof(needed));
    needed[monster]=true;practice_note_board_texture_changes(needed);practice_board_prepare();
    assert(practice_texture_generation==generation&&matrix_calls==calls+2);
    memcpy(practice_texture_live,needed,sizeof(needed));
    needed[board]=false;practice_note_board_texture_changes(needed);assert(practice_texture_generation==generation+1);
    memset(&practice_headers[0][board],31,sizeof(pvr_poly_hdr_t));verify();
    state.terrain[24]=8;verify();
    focus=true;focus_z=6;verify();focus_z=0;verify();
    state.camera.duration=30;state.camera.elapsed=0;
    for(unsigned i=0;i<30;++i) {practice_board_prepare();assert(!practice_board_ready&&!practice_board_key_live&&!practice_board_packets&&!practice_board_sink.destination.memory.vertices);}
    assert(!live_bytes);
    state.camera.elapsed=30;verify();
    limit_capacity=1;++practice_texture_generation;practice_board_prepare();assert(!practice_board_ready);
    limit_capacity=65536;initial_capacity=1;++practice_texture_generation;verify();
    initial_capacity=16384;
    fail_at=allocation_calls+1;++practice_texture_generation;practice_board_prepare();
    assert(!practice_board_ready&&!practice_board_packets&&!live_bytes&&!practice_board_recording);
    fail_at=0;++practice_texture_generation;verify();
    /* This view fits the initial allocation: fail only its compact copy. */
    initial_capacity=65536;fail_at=allocation_calls+2;++practice_texture_generation;practice_board_prepare();
    assert(!practice_board_ready&&!practice_board_packets&&!live_bytes&&!practice_board_recording);
    fail_at=0;++practice_texture_generation;verify();
    initial_capacity=16384;size_t sweep_peak=0,sweep_resident=0;unsigned views=0;
    for(unsigned terrain=0;terrain<3;++terrain)for(zoom=0;zoom<4;++zoom)
    for(unsigned f=0;f<2;++f)for(focus_x=0;focus_x<7;focus_x+=3)for(focus_z=0;focus_z<7;focus_z+=3) {
        focus=f;for(unsigned tile=0;tile<49;++tile)state.terrain[tile]=terrain==2?tile%10:terrain&&tile%2?8:7;
        peak_bytes=live_bytes;verify();++views;
        if(peak_bytes>sweep_peak)sweep_peak=peak_bytes;
        if(live_bytes>sweep_resident)sweep_resident=live_bytes;
    }
    printf("DOTR BOARD RAM SWEEP PASS views=%u exact_packets=1 transient_peak_bytes=%zu resident_peak_bytes=%zu\n",views,sweep_peak,sweep_resident);
    assert(sweep_peak<2048*1024);
    for(unsigned i=0;i<PRACTICE_MODEL_COUNT;++i) {
        free(practice_meshes[i].cache_storage);free(practice_meshes[i].index);free(practice_meshes[i].bytes);
    }
    tracked_free(practice_board_packets);assert(!live_bytes);
    puts("DOTR BOARD PACKET PASS byte_parity=1 warm_reuse=1 monster_texture_churn_no_recording=1 board_texture_invalidation=1 moving_camera_no_recording=1 terrain_camera_texture_invalidation=1 capacity_failure_recovery=1");
}
'''
(out / 'practice-board-test.c').write_text(code)
hw = sdk / 'kernel/arch/dreamcast/hardware/pvr'
sw = math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd = ['cc',*host_math_flags(), '-std=gnu17', '-O1', '-g', '-fsanitize=address,undefined',
       '-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
       '-I' + str(sdk / 'utils/pvr-chunk-render-test/include'),
       '-I' + str(sdk / 'kernel/arch/dreamcast/include'),
       '-isystem', str(sdk / 'addons/include'), '-I' + str(native / 'include'),
       '-I' + str(out / 'generated'), str(out / 'practice-board-test.c')]
cmd += [str(hw / (x + '.c')) for x in ('pvr_chunk_model', 'pvr_chunk_route',
        'pvr_chunk_render', 'pvr_chunk_cache', 'pvr_frustum', 'pvr_geometry', 'pvr_deform')]
cmd += [str(sw / 'shz_xmtrx_sw.c'), str(sw / 'shz_matrix_sw.c'), '-lm', '-o', str(out / 'practice-board-test')]
vendor=native.parent/'work/KOS-DotRDC-sh4der-review-20261111/addons/libsh4der/upstream'
cmd+=['-isystem',str(vendor.parent.parent/'include'),'-I'+str(vendor/'include'),'-I'+str(vendor/'sh4dow-dc/include'),str(native/'src/renderer/effects.c'),str(vendor/'src/sh4der_core.c'),str(vendor/'src/sh4der_blade.c'),str(vendor/'sh4dow-dc/src/sh4dow_dc.c')]
subprocess.run(cmd, check=True)
subprocess.run([str(out / 'practice-board-test'), str(out / 'disc'),str(out / 'field-packets.bin')], check=True)
