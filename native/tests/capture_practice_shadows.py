#!/usr/bin/env python3
"""Capture actual modifier packets and current native idle/world packets.
The software raster is a preview, not PVR hardware validation.
"""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(x).resolve() for x in sys.argv[1:3]);native=Path(__file__).resolve().parents[1]
if '--reuse' not in sys.argv:
    for name in ('capture_practice_ranges.py','capture_blue_eyes.py'):
        subprocess.run([sys.executable,str(native/'tests'/name),str(sdk),str(out)],check=True)
s=(out/'blue-eyes-capture.c').read_text()
extra='#include "practice_shadow_assets.h"\nstatic pvr_mod_hdr_t practice_shadow_header;\n'
extra+=(native/'src/renderer/practice_shadows.inc').read_text()
s=s.replace('int main(',extra+'int main(')
s=s.replace('    /* Source card000',r'''
    size_t shadow_peak=0;unsigned shadow_tests=0;
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id)if(practice_shadows[id].path) {
        const __typeof__(practice_shadows[0]) *a=&practice_shadows[id];
        char path[1024];snprintf(path,sizeof(path),"%s%s",argv[1],a->path+3);
        FILE *f=fopen(path,"rb");assert(f);void *data=malloc(a->bytes);assert(data);
        assert(fread(data,1,a->bytes,f)==a->bytes&&fgetc(f)==EOF);fclose(f);
        assert(practice_shadow_open(&practice_meshes[id].shadow,data,a->bytes,practice_animations[id].frames));
        practice_meshes[id].shadow_data=data;
        assert(!practice_shadow_open(&practice_meshes[id].shadow,data,a->bytes-1,practice_animations[id].frames));
        assert(!practice_shadow_open(&practice_meshes[id].shadow,data,a->bytes,0));
        uint32_t saved=((uint32_t *)data)[0];((uint32_t *)data)[0]=0;
        assert(!practice_shadow_open(&practice_meshes[id].shadow,data,a->bytes,practice_animations[id].frames));((uint32_t *)data)[0]=saved;
    }
    for(unsigned side=0;side<2;++side)for(unsigned pose=0;pose<5;++pose) {
        matrix_t camera,expected,actual;practice_camera_matrix(&camera,&poses[pose]);
        practice_camera_model(&expected,&camera,50,5.015f,-100,.45f,practice_model_facing(side));
        shz_mat4x4_t after;shz_xmtrx_init_identity();
        practice_shadow_matrix(&actual,&camera,50,5.015f,-100,.45f,side);shz_xmtrx_store_4x4(&after);
        assert(!memcmp(&actual,&after,sizeof(actual)));
        for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r) {
            float reference=expected[c][r];if(c==1)reference=camera[c][r];
            assert(fabsf(actual[c][r]-reference)<.02f);
        }
        matrix_t aliased;memcpy(&aliased,&camera,sizeof(aliased));
        practice_shadow_matrix(&aliased,&aliased,50,5.015f,-100,.45f,side);
        assert(!memcmp(&actual,&aliased,sizeof(actual)));
    }
    memset(&practice_shadow_header,251,sizeof(practice_shadow_header));
    /* Source card000''')
s=s.replace('        assert(!fclose(file));',r'''
        assert(!fclose(file));captured=0;
        shz_mat4x4_t pass_before,pass_after;shz_xmtrx_init_identity();
        shz_xmtrx_translate(7,11,13);shz_xmtrx_store_4x4(&pass_before);
        practice_draw_shadows();shz_xmtrx_store_4x4(&pass_after);
        assert(!memcmp(&pass_before,&pass_after,sizeof(pass_before)));
        assert(!practice_shadow_omitted);
        if(captured>shadow_peak)shadow_peak=captured;
        snprintf(path,sizeof(path),"%s/blueeyes-%u.shadow",argv[2],frame);file=fopen(path,"wb");assert(file);
        assert(fwrite(immediate,1,captured,file)==captured);assert(!fclose(file));
        assert(captured%96==0);
        for(size_t i=0;i<captured;i+=96) {
            const pvr_modifier_vol_t *m=(const void *)(immediate+i+32);
            const float p[9]={m->ax,m->ay,m->az,m->bx,m->by,m->bz,m->cx,m->cy,m->cz};
            for(unsigned v=0;v<3;++v)assert(isfinite(p[3*v])&&p[3*v]>=-.002f&&p[3*v]<=640.002f&&
                isfinite(p[3*v+1])&&p[3*v+1]>=-.002f&&p[3*v+1]<=480.002f&&p[3*v+2]>0);
        }
        ++shadow_tests;
''')
s=s.replace('    free(practice_meshes[1].motion.vertices);free(motion_data);',r'''
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id)free(practice_meshes[id].shadow_data);
    printf("SHADOW CAPTURE PASS frames=%u peak_bytes=%zu new_euler_matrix_parity=1 pass_matrix_preserved=1 in_place_matrix=1 malformed_rejected=1 skipped_casters=0 GPU=0\n",shadow_tests,shadow_peak);
    free(practice_meshes[1].motion.vertices);free(motion_data);
''')
name='shadow-capture'
if '--lesson' in sys.argv:
    name+='-lesson';s=s.replace('frame<30','frame<0')
    marker='    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id)free(practice_meshes[id].shadow_data);'
    s=s.replace(marker,r'''
    char states_path[1024];snprintf(states_path,sizeof(states_path),"%s/shadow-lesson-states.bin",argv[2]);
    FILE *states=fopen(states_path,"rb");assert(states);unsigned scenes=0;size_t lesson_peak=0;
    while(fread(&state,sizeof(state),1,states)==1) {
        captured=0;practice_draw_shadows();assert(!practice_shadow_omitted);
        if(captured>lesson_peak)lesson_peak=captured;++scenes;
    }
    assert(feof(states)&&!ferror(states)&&scenes);fclose(states);
    printf("SHADOW LESSON PASS sampled_states=%u peak_bytes=%zu omitted_casters=0 GPU=0\n",scenes,lesson_peak);
''' + marker)
if '--bounded' in sys.argv:
    name+='-bounded'
    s=s.replace('    /* Source card000','    static practice_projected_t bounded[512];practice_projection=(practice_projection_workspace_t){.vertices=bounded,.capacity=512,.bounded=true};practice_projection_clear(&practice_projection);\n    /* Source card000')
    s=s.replace('blueeyes-%u','blueeyes-bounded-%u')
p=out/(name+'.c');p.write_text(s)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fno-strict-aliasing','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
 '-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),
 '-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),str(out/'generated/data_tables.c')]
cmd += [str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform','pvr_lighting')]
cmd += [str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/name)]
subprocess.run(cmd,check=True);subprocess.run([str(out/name),str(out/'disc'),str(out)],check=True)
if '--bounded' in sys.argv:
    for frame in range(30):
        for suffix in ('bin','shadow'):
            assert (out/f'blueeyes-{frame}.{suffix}').read_bytes()==(out/f'blueeyes-bounded-{frame}.{suffix}').read_bytes()
    print('SHADOW/CACHE PARITY PASS frames=30 world_and_modifier_packets_exact=1 bounded_entries=512 GPU=0')
