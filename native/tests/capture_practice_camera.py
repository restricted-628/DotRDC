#!/usr/bin/env python3
"""Clean camera-view captures from native model emission; requires board harness."""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
s=(out/'practice-board-test.c').read_text()
s=s[:s.index('    size_t preview_peak=0;')]
s=s.replace('++matrix_calls;practice_view_matrix(m,zoom,focus,focus_x,focus_z,x,y,z,scale,mirror);','++matrix_calls;matrix_t view;practice_camera_matrix(&view,&state.camera.current);practice_camera_model(m,&view,x,y,z,scale,mirror);')
s=s.replace('for(unsigned which=0;which<2+PRACTICE_STAGE_COUNT;++which) {\n        unsigned id=which<2?(which?PRACTICE_WALL_MODEL:2):PRACTICE_STAGE_FIRST+which-2;','for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {')
rows=[x.split()[1:] for x in (out/'camera-poses.txt').read_text().splitlines()]
selected=[rows[i] for i in (0,32,1,33,47)]
poses='static const practice_camera_pose_t poses[]={'+','.join('{{'+','.join(f'{float(v):.9e}f' for v in p[:4])+'},{'+','.join(f'{float(v):.9e}f' for v in p[4:])+'}}' for p in selected)+'};'
s+=poses+r'''
    for(unsigned view=0;view<sizeof(poses)/sizeof(*poses);++view) {
        state.camera.current=poses[view];char path[1024];snprintf(path,sizeof(path),"%s/camera-%u.bin",argv[2],view);
        FILE *file=fopen(path,"wb");assert(file);
        for(unsigned pass=0;pass<3;++pass) {
            practice_pass=pass;practice_material_current=~0u;captured=0;
            practice_draw_terrain_tiles();
            for(unsigned n=0;n<4;++n) {
                unsigned id=n<2?n:n+1;float z=n==0?150:n==1?-150:n==2?50:0;
                float scale=id==1?.45f:1;
                practice_draw_mesh(id,0,5-practice_models[id].min_y*scale,z,scale,n%2?1:-1);
            }
            uint32_t count=captured/32;assert(fwrite(&count,4,1,file)==1&&fwrite(immediate,1,captured,file)==captured);
        }
        assert(!fclose(file));
    }
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {
        free(practice_meshes[id].batch_spans);free(practice_meshes[id].cache_storage);free(practice_meshes[id].index);free(practice_meshes[id].bytes);
    }
    free(practice_batch_packets);puts("CAMERA CAPTURE PASS views=5 native_packets=1 rest_poses=1 GPU=0");return 0;
}
'''
p=out/'camera-capture.c';p.write_text(s)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),*[str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform')],str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'camera-capture')]
vendor=native.parent/'work/KOS-DotRDC-sh4der-review-20261111/addons/libsh4der/upstream'
cmd+=['-isystem',str(vendor.parent.parent/'include'),'-I'+str(vendor/'include'),'-I'+str(vendor/'sh4dow-dc/include'),str(native/'src/renderer/effects.c'),str(vendor/'src/sh4der_core.c'),str(vendor/'src/sh4der_blade.c'),str(vendor/'sh4dow-dc/src/sh4dow_dc.c')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'camera-capture'),str(out/'disc'),str(out)],check=True)
