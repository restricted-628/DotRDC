#!/usr/bin/env python3
"""Replay lesson camera poses through the actual SDK geometry emitter.
Conservative scene corpus: both leaders, Celtic Guardian, every lesson-one
opponent, all49 terrain tiles and all7 stage instances. Not a GPU test.
"""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
poses=[]
for line in (out/'camera-poses.txt').read_text().splitlines():
 fields=line.split();assert len(fields)==9
 pose=[float(x) for x in fields[1:]]
 if pose not in poses:poses.append(pose)
assert len(poses)>100
s=(native/'tests/practice_render_test.c').read_text()
header='static const practice_camera_pose_t camera_poses[]={'+','.join('{{'+','.join(f'{v:.9e}f' for v in p[:4])+'},{'+','.join(f'{v:.9e}f' for v in p[4:])+'}}' for p in poses)+'};\n'
s=s.replace('int main(',header+'int main(')
# Static per-mesh baseline was covered by the stage sweep; sample once here.
s=s.replace('all_views=!quick||!strcmp(argv[2],"--models")','all_views=false')
s=s.replace('opponent<(quick?4u:PRACTICE_STAGE_FIRST+1)','opponent<15')
s=s.replace('bool posture=opponent==PRACTICE_STAGE_FIRST;','bool posture=opponent==14;')
s=s.replace('for(unsigned zoom=0;zoom<4;++zoom)for(unsigned focus=0;focus<8;++focus)for(unsigned placement=0;placement<4;++placement) {','for(unsigned camera=0;camera<sizeof(camera_poses)/sizeof(*camera_poses);++camera) {\n        unsigned zoom=0,focus=0,placement=1;\n        matrix_t view;practice_camera_matrix(&view,&camera_poses[camera]);')
old='practice_view_matrix(&m,zoom,focus!=0,3,focus?focus-1:0,x,id==2||stage?0:5-practice_models[id].min_y*scale,z,scale,id==2||stage?1:practice_model_facing(id==1||(instance==52&&!posture)));'
assert old in s
s=s.replace(old,'practice_camera_model(&m,&view,x,id==2||stage?0:5-practice_models[id].min_y*scale,z,scale,id==2||stage?1:practice_model_facing(id==1||(instance==52&&!posture)));')
s=s.replace('DOTR PRACTICE FULL FRAME PASS','DOTR CAMERA FULL FRAME PASS')
path=out/'practice-camera-render-test.c';path.write_text(s)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(path),*[str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry')],str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'practice-camera-render-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'practice-camera-render-test'),str(out/'disc')],check=True)
print('CAMERA SWEEP poses='+str(len(poses))+' actual_sdk=1 GPU=0')
