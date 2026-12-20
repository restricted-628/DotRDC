#!/usr/bin/env python3
"""Check application pass profiles with the selected SDK's actual region builder.
Host checks inspect encoded region words and allocation; no TA/GPU execution.
"""
from math_provider import host_math_flags
import argparse,re,subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('sdk',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
sdk=a.sdk.resolve();out=a.out.resolve();native=Path(__file__).resolve().parents[1]
header=(sdk/'kernel/arch/dreamcast/include/dc/pvr.h').read_text()
# Use selected SDK declarations, rather than a handwritten layout model.
parts=[re.search(r'typedef struct pvr_pass_config .*?} pvr_pass_config_t;',header,re.S).group(),
 re.search(r'typedef enum pvr_pass_depth .*?} pvr_pass_depth_t;',header,re.S).group()]
end=header.index('} pvr_init_params_t;')+len('} pvr_init_params_t;');start=header.rfind('typedef struct {',0,end)
parts += [header[start:end],re.search(r'static const pvr_init_params_t pvr_default_params = \{.*?\};',header,re.S).group()]
code='''#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "pvr_multipass_layout.h"
#define PVR_BINSIZE_0 0
#define PVR_BINSIZE_16 16
#define PVR_LIST_TR_POLY 2
'''+ '\n'.join(parts)+r'''
static float layer;
static unsigned boundary;
static int pvr_list_finish(void) {assert(boundary==0);boundary=1;return 0;}
static int pvr_scene_next_pass(void) {assert(boundary==1);boundary=2;return 0;}
static int pvr_list_begin(unsigned list) {assert(boundary==2&&list==2);boundary=3;return 0;}
static int pvr_init_multipass_depth(const pvr_init_params_t *params,
 const pvr_pass_config_t *profiles,const pvr_pass_depth_t *depth,size_t count) {
 assert(count==4&&!params->dma_enabled&&!params->vbuf_doublebuf_disabled);
 pvr_ta_pass_layout_t pass[4]={0};
 for(unsigned p=0;p<4;++p) {
  for(unsigned i=0;i<5;++i)pass[p].opb_size[i]=profiles[p].opb_sizes[i]*4;
  pass[p].presort=profiles[p].autosort_disabled;
  pass[p].clear_depth=depth[p]==PVR_PASS_DEPTH_CLEAR;
 }
 pvr_ta_layout_t layout,old; pvr_ta_frame_layout_t frame,prior;
 assert(pvr_ta_layout_calculate(&layout,20,15,pass,count)==0);
 pvr_ta_pass_layout_t baseline[2]={{{64,0,64,0,64},0,1},{{0,0,64,0,0},1,1}};
 assert(pvr_ta_layout_calculate(&old,20,15,baseline,2)==0);
 uint32_t *regions=calloc(layout.region_words,sizeof(*regions));assert(regions);
 assert(pvr_ta_layout_build_regions(regions,layout.region_words,0x180000,&layout,pass)==0);
 for(unsigned tile=0;tile<300;++tile) {
  const uint32_t modes[4]={0x10000000,0x70000000,0x50000000,0x20000000};
  for(unsigned p=0;p<4;++p) {
   uint32_t *r=regions+6+(tile*4+p)*6;
   assert((r[0]&0x70000000)==modes[p]);
   assert((bool)(r[0]&0x80000000)==(tile==299&&p==3));
   for(unsigned list=0;list<5;++list)assert((r[1+list]!=0x80000000)==(p==0?(list==0||list==1||list==4):list==2));
  }
 }
 assert(pvr_ta_frame_layout_calculate(&frame,0,0x400000,params->vertex_buf_size,layout.total_opb_size,
  params->opb_overflow_count,layout.region_words,640*480*2)==0);
 assert(pvr_ta_frame_layout_calculate(&prior,0,0x400000,params->vertex_buf_size,old.total_opb_size,
  params->opb_overflow_count,old.region_words,640*480*2)==0);
 printf("PVR PASS LAYOUT PASS tiles=300 passes=4 field_presort=1 world_depth_preserved=1 world_autosort=1 UI_presort=1 UI_depth_clear=1 color_retained=1 bank_bytes=%u previous_bank_bytes=%u additional_double_buffer_bytes=%u remaining_VRAM_before_textures=%u GPU=0\n",
 frame.bank_end,prior.bank_end,2*(frame.bank_end-prior.bank_end),0x800000-2*frame.bank_end);
 free(regions);return 0;
}
'''
code+='#include "'+str(native/'src/renderer/render_passes.inc')+'"\n'
code+='int main(void) {assert(renderer_passes_init());layer=99;renderer_translucent_pass_begin();assert(boundary==3&&layer==99);boundary=0;renderer_translucent_pass_begin();assert(boundary==3&&layer==99);boundary=0;renderer_overlay_begin();assert(boundary==3&&layer==1);return 0;}\n'
source=out/'render-passes-test.c';source.write_text(code)
pvr=sdk/'kernel/arch/dreamcast/hardware/pvr';exe=out/'render-passes-test'
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
 '-I'+str(pvr),str(source),str(pvr/'pvr_multipass_layout.c'),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
