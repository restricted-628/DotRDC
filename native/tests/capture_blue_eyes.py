#!/usr/bin/env python3
"""Clean native Blue-Eyes idle packets; run capture_practice_ranges first.

This is a posed render test, not a gameplay screenshot or a new camera default.
Uses the actual runtime skinning, world draw, card/rose, and field composition.
"""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess, sys
sdk, out = (Path(x).resolve() for x in sys.argv[1:])
native = Path(__file__).resolve().parents[1]
s = (out / 'range-capture.c').read_text()
s = s.replace('#include "practice_motion.h"', '#include "practice_motion.h"\n#include "practice_motion_assets.h"')
a = s.index('    unsigned checks=0;')
b = s.index('    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {\n        free', a)
s = s[:a] + r'''
    /* Source card000 / native model1: Blue-Eyes White Dragon. */
    assert(practice_cards[1]==0);
    const __typeof__(practice_animations[0]) *animation=&practice_animations[1];
    char motion_path[1024];snprintf(motion_path,sizeof(motion_path),"%s%s",argv[1],animation->path+3);
    FILE *motion_file=fopen(motion_path,"rb");assert(motion_file);
    void *motion_data=aligned_alloc(32,(animation->bytes+31)&~31u);assert(motion_data);
    assert(fread(motion_data,1,animation->bytes,motion_file)==animation->bytes&&fgetc(motion_file)==EOF);fclose(motion_file);
    assert(practice_motion_open(&practice_meshes[1].motion,motion_data,animation->bytes,animation->vertices));
    practice_meshes[1].motion_data=motion_data;
    const __typeof__(practice_normal_assets[0]) *normal_asset=&practice_normal_assets[1];
    snprintf(motion_path,sizeof(motion_path),"%s%s",argv[1],normal_asset->path+3);
    FILE *normal_file=fopen(motion_path,"rb");assert(normal_file);
    void *normal_data=aligned_alloc(32,(normal_asset->bytes+31)&~31u);assert(normal_data);
    assert(fread(normal_data,1,normal_asset->bytes,normal_file)==normal_asset->bytes&&fgetc(normal_file)==EOF);fclose(normal_file);
    assert(practice_lighting_open(&practice_meshes[1].lighting,normal_data,normal_asset->bytes,&practice_meshes[1].motion,animation->crc));
    state.units[1][0]=(tutorial_unit_t){.card=0,.x=3,.z=3,.active=true,.visible=true,.flags=4};
    state.camera.current=(practice_camera_pose_t){.target={1,23,-12,1},.polar={115,.8f,.38f,0}};
    state.blackout=128;state.control=TUTORIAL_SUMMON_SQUARE;duelState.s.turnOwner=1;
    DUEL_PLAYER(1)->cursorX=3;DUEL_PLAYER(1)->cursorZ=3;
    memset(&practice_range_header,254,32);((uint8_t *)&practice_range_header)[1]=253;
    memset(&practice_field_inverse_header,254,32);((uint8_t *)&practice_field_inverse_header)[1]=252;
    for(unsigned tick=0;tick<64;++tick){++state.revision;practice_field_prepare();}
    for(unsigned frame=0;frame<30;++frame) {
        state.units[1][0].motion_frame=frame*2;
        /* Keep the highlight backdrop fixed: its128-tick cursor pulse does
         * not share the60-tick idle period. Do not introduce a false pulse
         * when this short render-test GIF loops. Gameplay clocks unchanged. */
        state.frame=frame*2;
        char path[1024];snprintf(path,sizeof(path),"%s/blueeyes-%u.bin",argv[2],frame);
        FILE *file=fopen(path,"wb");assert(file);
        for(unsigned pass=0;pass<4;++pass) {
            captured=0;practice_material_current=~0u;
            if(pass==2)practice_field_draw();else practice_draw_world(pass==3?2:pass);
            uint32_t count=captured/32;assert(fwrite(&count,4,1,file)==1&&fwrite(immediate,1,captured,file)==captured);
        }
        assert(!fclose(file));
    }
    free(practice_meshes[1].lighting.colors);free(normal_data);
    free(practice_meshes[1].motion.vertices);free(motion_data);
''' + s[b:]
s = s.replace('RANGE CAPTURE PASS views=5 native_packets=1 rest_poses=1', 'BLUE EYES CAPTURE PASS frames=30 native_packets=1 native_idle=1')
p = out / 'blue-eyes-capture.c'
p.write_text(s)
hw = sdk / 'kernel/arch/dreamcast/hardware/pvr'
sw = math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd = ['cc',*host_math_flags(), '-std=gnu17', '-O1', '-g', '-fsanitize=address,undefined', '-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
       '-I'+str(sdk/'utils/pvr-chunk-render-test/include'), '-I'+str(sdk/'kernel/arch/dreamcast/include'),
       '-isystem', str(sdk/'addons/include'), '-I'+str(native/'include'), '-I'+str(out/'generated'), str(p),str(out/'generated/data_tables.c')]
cmd += [str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform','pvr_lighting')]
cmd += [str(sw/'shz_xmtrx_sw.c'), str(sw/'shz_matrix_sw.c'), '-lm', '-o', str(out/'blue-eyes-capture')]
subprocess.run(cmd, check=True)
subprocess.run([str(out/'blue-eyes-capture'),str(out/'disc'),str(out)],check=True)
