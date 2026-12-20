#!/usr/bin/env python3
"""Actual card composer and SDK projector, with software SH4ZAM. No GPU proof."""
from math_provider import math_sdk, host_math_flags
import argparse,re,subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('sdk',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
sdk=a.sdk.resolve();out=a.out.resolve();native=Path(__file__).resolve().parents[1]
def function(text,name):
 m=re.search(r'^static [^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m,name
 end=text.index('{',m.start())+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]+'\n'
code=r'''
#include <dc/pvr_geometry.h>
#include <dc/sh4zam.h>
#include "duel_ui.h"
#include "tutorial_assets.h"
#include "duel_ui_assets.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static float layer;
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT],tutorial_headers[1+TUTORIAL_PICTURE_COUNT],duel_invert_header,duel_additive_header,maple_header;
static bool practice_picture_live[TUTORIAL_PICTURE_COUNT];
#define tutorial_font_header tutorial_headers[0]
#define practice_picture_header(i) (assert(practice_picture_live[(i)]), &tutorial_headers[(i)+1])
CardConstInfo *SzDuel_GetCardConstInfo(s32 card) {assert(card>=0&&card<854);return (CardConstInfo *)(gSzDuel_CardConstInfo+20*card);}
static unsigned packets,vertices,quads,cases,peak,case_bytes;
static float expected[8];static uint32_t expected_color;
int pvr_prim(const void *,size_t);
int pvr_list_prim(pvr_list_t l,const void *p,size_t n) {(void)l;(void)p;(void)n;assert(0);return -1;}
'''
code+='#include "'+str(native/'src/renderer/card_projection_video.inc')+'"\n'
code+=function((native/'src/renderer.c').read_text(),'quad').replace('static void quad(','static void screen_quad(')
code+=r'''
static void quad(const pvr_poly_hdr_t *h,float x,float y,float w,float height,float u0,float v0,float u1,float v1,uint32_t color) {
 float q[8]={x,y,w,height,u0,v0,u1,v1};memcpy(expected,q,sizeof(q));expected_color=color;++quads;
 screen_quad(h,x,y,w,height,u0,v0,u1,v1,color);
}
int pvr_prim(const void *p,size_t n) {
 case_bytes+=n;++packets;
 if(n==sizeof(pvr_poly_hdr_t))return 0;
 assert(n==4*sizeof(pvr_vertex_t));const pvr_vertex_t *v=p;vertices+=4;
 float bottom=fminf(expected[1]+expected[3],card_projection.height),top=fmaxf(expected[1],0);
 for(unsigned i=0;i<4;++i) {
  double x=expected[0]+(i&1?expected[2]:0),y=i/2?bottom:top;
  double uvx=i&1?expected[6]:expected[4];
  double uvy=expected[5]+(y-expected[1])/expected[3]*(expected[7]-expected[5]);
  double px=x-128,py=184-y;const matrix_t *m=&card_projection.matrix;
  double w=(*m)[0][3]*px+(*m)[1][3]*py+(*m)[3][3];
  double xx=((*m)[0][0]*px+(*m)[1][0]*py+(*m)[3][0])/w;
  double yy=((*m)[0][1]*px+(*m)[1][1]*py+(*m)[3][1])/w;
  assert(fabs(v[i].x-xx)<.001&&fabs(v[i].y-yy)<.001&&fabs(v[i].z-1/w)<1e-8);
  assert(fabs(v[i].u-uvx)<1e-6&&fabs(v[i].v-uvy)<1e-6&&v[i].argb==expected_color);
  assert(v[i].flags==(i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
 }
 return 0;
}
'''
practice=(native/'src/renderer/practice_video.inc').read_text();duel=(native/'src/renderer/duel_video.inc').read_text()
for name in ['tutorial_message','tutorial_text_scaled']:code+=function(practice,name)
for name in ['duel_sprite','duel_slice','duel_digits','duel_picture','duel_invert_card','duel_card_with_bonus','duel_card_tinted']:code+=function(duel,name)
code+=r'''
static void card_trig(unsigned a,float *s,float *c){shz_sincos_t t=shz_sincosu16(a);*s=t.sin;*c=t.cos;}
#define ABBREVIATED_CARD_SINCOS card_trig
#include "abbreviated_card_matrix.h"
int main(void) {
 memset(practice_picture_live,1,sizeof(practice_picture_live));
 shz_mat4x4_t saved,after;memset(&saved,0,sizeof(saved));saved.col[0].x=2;saved.col[1].y=3;saved.col[2].z=4;saved.col[3].w=1;
 for(unsigned angle=0;angle<32;++angle)for(unsigned wipe=0;wipe<21;++wipe)for(unsigned card=0;card<4;++card) {
  abbreviated_card_pose_t pose={.position={card&1?150:-150,0,0},.scale={1,1},.rotation={angle*97,angle*2048,angle*43}};
  matrix_t model __attribute__((aligned(32))),projection __attribute__((aligned(32)))={{0}},m __attribute__((aligned(32)));
  abbreviated_card_model(model,&pose);
  projection[0][0]=800;projection[1][1]=-800*(480.0f/448);
  projection[2][0]=320;projection[2][1]=240;projection[2][3]=1;
  projection[3][0]=320*800;projection[3][1]=240*800;projection[3][3]=800;
  abbreviated_card_matrix_multiply(m,projection,model);
  shz_xmtrx_load_4x4(&saved);layer=99;case_bytes=0;
  assert(card_projection_begin(&m,wipe==20?0:368-18.4f*wipe));
  if(card==3)duel_card_tinted(683,0,false,true,0,0,0,256,368,0xffffffff);
  else duel_card_tinted(156,card&1,card==1,true,card==2?2:0,0,0,256,368,0xffffffff);
  card_projection_end();assert(!card_projection.active&&layer==99);
  shz_xmtrx_store_4x4(&after);assert(!memcmp(&saved,&after,sizeof(saved)));
  if(wipe==20)assert(!case_bytes);else assert(case_bytes>0);
  if(case_bytes>peak)peak=case_bytes;++cases;
 }
 /* Rejected full-card admission emits no partial layers and leaves scope off. */
 matrix_t bad __attribute__((aligned(32)))={{0}};unsigned before=packets;
 assert(!card_projection_begin(&bad,368)&&!card_projection.active&&packets==before);
 bad[0][3]=1;bad[3][3]=1;
 assert(!card_projection_begin(&bad,368)&&!card_projection.active&&packets==before);
 printf("CARD PROJECTION PASS compositions=%u quads=%u vertices=%u peak_bytes=%u perspective_UV=1 full_half_empty_wipes=1 back_spell_inversion=1 XMTRX_preserved=1 bad_W_atomic=1 GPU=0\n",cases,quads,vertices,peak);
}
'''
source=out/'card-projection-test.c';source.write_text(code)
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
 '-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),
 '-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),
 '-I'+str(native/'include'),'-I'+str(out/'generated'),str(source),str(out/'generated/data_tables.c'),
 str(sdk/'kernel/arch/dreamcast/hardware/pvr/pvr_geometry.c'),
 str(math_sdk()/'addons/libsh4zam/upstream/source/sw/shz_xmtrx_sw.c'),
 str(math_sdk()/'addons/libsh4zam/upstream/source/sw/shz_matrix_sw.c'),'-lm','-o',str(out/'card-projection-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'card-projection-test')],check=True)
