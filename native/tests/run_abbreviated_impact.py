#!/usr/bin/env python3
"""Run the staged C604/C605 renderers through selected SDK geometry/software SH4ZAM.
Material constructors are capture stubs, not encoded-header or GPU proof.
The separate target probe compiles the same renderer with real declarations.
"""
from math_provider import math_sdk, host_math_flags
import argparse,re,subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('sdk',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
sdk=a.sdk.resolve();out=a.out.resolve();native=Path(__file__).resolve().parents[1]
def function(text,name):
 m=re.search(r'^static [^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m
 end=text.index('{',m.start())+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]
code=r'''
#include <dc/pvr_geometry.h>
#include <dc/sh4zam.h>
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
typedef void *pvr_ptr_t;
#define PVR_TXRFMT_ARGB1555 2
#define PVR_TXRFMT_PAL8BPP 1
#define PVR_TXRFMT_8BPP_PAL(n) ((n)<<4)
#define PVR_TXRFMT_TWIDDLED 0
#define PVR_FILTER_NONE 0
#define PVR_FILTER_BILINEAR 1
#define PVR_UVCLAMP_UV 3
#define PVR_DEPTHWRITE_DISABLE 1
/* These capture API inputs only. They do not model compiled TA headers. */
typedef struct {
 struct {unsigned culling;} gen;struct {unsigned write;} depth;
 struct {unsigned src,dst;} blend;struct {unsigned uv_clamp;} txr;
 unsigned id,width,height,filter,list,format;
} pvr_poly_cxt_t;
static void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,unsigned list,unsigned format,unsigned w,unsigned h,pvr_ptr_t p,unsigned f) {
 *c=(pvr_poly_cxt_t){.id=(unsigned)(uintptr_t)p,.width=w,.height=h,.filter=f,.list=list,.format=format};
 assert(list==PVR_LIST_TR_POLY&&format==(c->id<=5?(1|32):2));
}
static void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
 assert(c->gen.culling==PVR_CULLING_NONE&&c->depth.write==PVR_DEPTHWRITE_DISABLE);
 assert(c->blend.src==PVR_BLEND_SRCALPHA);
 assert(c->blend.dst==(c->id==1&&c->blend.dst!=PVR_BLEND_ONE?PVR_BLEND_INVSRCALPHA:PVR_BLEND_ONE));
 assert(c->filter==(c->id==1?PVR_FILTER_NONE:PVR_FILTER_BILINEAR));
 assert(c->id==1||c->txr.uv_clamp==PVR_UVCLAMP_UV);
 *h=(pvr_poly_hdr_t){.cmd=c->id,.mode1=c->blend.dst,.mode2=c->width,.mode3=c->height};
}
static unsigned texture,blend,tick,bytes,vertices,headers;static bool capture;
static float layer;
int pvr_list_prim(pvr_list_t list,const void *data,size_t size) {
 (void)list;(void)data;(void)size;assert(!"unexpected sink path");return -1;
}
int pvr_prim(const void *p,size_t size) {
 bytes+=size;
 if(size==sizeof(pvr_poly_hdr_t)) {
  const pvr_poly_hdr_t *h=p;texture=h->cmd;blend=h->mode1;++headers;assert(texture>=1&&texture<=23);
 } else {
  assert(size==4*sizeof(pvr_vertex_t));vertices+=4;const pvr_vertex_t *v=p;
  if(capture)printf("{\"tick\":%u,\"texture\":%u,\"additive\":%u,\"vertices\":[",tick,texture,blend==PVR_BLEND_ONE);
  for(unsigned i=0;i<4;++i) {
   assert(v[i].flags==(i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
   assert(isfinite(v[i].x)&&isfinite(v[i].y)&&v[i].z>0&&v[i].argb>>24==255&&!v[i].oargb);
   assert(v[i].u>=0&&v[i].u<=1&&v[i].v>=0&&v[i].v<=1);
   assert(v[i].z==v[0].z);
   if(capture)printf("%s[%.7f,%.7f,%.7f,%.7f,%u]",i?",":"",v[i].x,v[i].y,v[i].u,v[i].v,v[i].argb);
  }
  if(capture)puts("]}");
 }
 return 0;
}
'''
code+='#include "'+str(native/'src/renderer/card_projection_video.inc')+'"\n'
code+=function((native/'src/renderer.c').read_text(),'quad')+'\n'
code+='#include "'+str(native/'src/renderer/abbreviated_video.inc')+'"\n'
code+='#include "'+str(native/'src/renderer/abbreviated_impact_video.inc')+'"\n'
code+='#include "'+str(native/'src/renderer/abbreviated_destruction_video.inc')+'"\n'
code+=r'''
int main(void) {
 const pvr_ptr_t textures[5]={(void*)1,(void*)2,(void*)3,(void*)4,(void*)5};
 abbreviated_impact_headers_init(textures);
 pvr_ptr_t destruction_textures[18];
 for(unsigned i=0;i<18;++i)destruction_textures[i]=(void*)(uintptr_t)(i+6);
 abbreviated_destruction_headers_init(destruction_textures);
 unsigned peak=0,total=0;
 shz_mat4x4_t saved,after;memset(&saved,0,sizeof(saved));
 saved.col[0].x=2;saved.col[1].y=3;saved.col[2].z=4;saved.col[3].w=1;
 for(unsigned mode=0;mode<4;++mode)for(unsigned fast=0;fast<2;++fast) {
  abbreviated_particles_t particles={.seed=1};abbreviated_impact_t state=abbreviated_impact_begin(mode,true,fast);
  while(!state.done) {
   tick=state.tick+1;capture=!mode&&!fast&&(tick==21||tick==25||tick==30||tick==36);
   abbreviated_impact_frame_t frame=abbreviated_impact_prepare(&particles,&state);
   abbreviated_particles_t before=particles;
   bytes=vertices=headers=0;layer=1;shz_xmtrx_load_4x4(&saved);
   unsigned effect_bytes=abbreviated_draw_impact(&particles,&frame,350);
   shz_xmtrx_store_4x4(&after);assert(!memcmp(&saved,&after,sizeof(saved)));
   assert(!memcmp(&before,&particles,sizeof(before)));
   assert(bytes>=effect_bytes&&bytes<131072&&bytes==vertices*32+headers*32);
   if(!frame.active)assert(!bytes);
   if(bytes>peak)peak=bytes;
   ++total;abbreviated_impact_step(&state);
  }
 }
 fprintf(stderr,"C604 NATIVE RENDER PASS frames=%u peak_bytes=%u TR=1 depth_writes=0 XMTRX_preserved=1 render_mutations=0 material_capture_stubs=1 GPU=0\n",total,peak);
 peak=total=0;
 for(unsigned mode=0;mode<4;++mode) {
  abbreviated_return_t state=abbreviated_return_begin(mode,true);
  abbreviated_destruction_t particles;abbreviated_destruction_frame_t frame;
  abbreviated_destruction_begin(&particles,1);
  while(!state.done) {
   tick=state.tick+1;capture=mode==3&&(tick==1||tick==8||tick==18||tick==25);
   abbreviated_destruction_prepare(&particles,&state,&frame);
   abbreviated_destruction_t before=particles;abbreviated_destruction_frame_t snapshot=frame;
   bytes=vertices=headers=0;layer=1;shz_xmtrx_load_4x4(&saved);
   unsigned effect_bytes=abbreviated_draw_destruction(&frame);
   shz_xmtrx_store_4x4(&after);assert(!memcmp(&saved,&after,sizeof(saved)));
   assert(!memcmp(&before,&particles,sizeof(before))&&!memcmp(&snapshot,&frame,sizeof(frame)));
   assert(bytes==effect_bytes&&bytes<131072&&bytes==vertices*32+headers*32);
   if(bytes>peak)peak=bytes;
   ++total;abbreviated_return_step(&state);
  }
 }
 fprintf(stderr,"C605 NATIVE RENDER PASS frames=%u peak_bytes=%u TR=1 depth_writes=0 XMTRX_preserved=1 render_mutations=0 material_capture_stubs=1 GPU=0\n",total,peak);

}
'''
source=out/'abbreviated-impact-render-test.c';source.write_text(code)
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
 '-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),
 '-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),
 '-I'+str(native/'include'),'-I'+str(out/'prepared-battle'),str(source),
 str(sdk/'kernel/arch/dreamcast/hardware/pvr/pvr_geometry.c'),
 str(math_sdk()/'addons/libsh4zam/upstream/source/sw/shz_xmtrx_sw.c'),
 str(math_sdk()/'addons/libsh4zam/upstream/source/sw/shz_matrix_sw.c'),'-lm','-o',str(out/'abbreviated-impact-render-test')]
subprocess.run(cmd,check=True)
with (out/'abbreviated-impact-packets.jsonl').open('w') as capture:
 subprocess.run([str(out/'abbreviated-impact-render-test')],stdout=capture,check=True)
