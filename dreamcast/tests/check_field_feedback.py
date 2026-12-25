"""Exercise the actual ordered-field history submitter with controlled PVR calls."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
header = (ROOT/"dreamcast/graphics/native_world.h").read_text()
scene = (ROOT/"include/dreamcast/native_scene.h").read_text()
src = (ROOT/"dreamcast/platform/kos_display.c").read_text()
test = r"""
#include <assert.h>
#include <stdbool.h>
#include <errno.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
enum { W=640,H=448,PVR_RAM_SIZE=8388608,PVR_LIST_OP_POLY,PVR_LIST_PT_POLY,PVR_LIST_TR_POLY,
       PVR_RENDER_STAGE_DISPLAYED,PVR_TXRFMT_RGB565=1,PVR_TXRFMT_NONTWIDDLED=2,
       PVR_TXRFMT_X32_STRIDE=4,PVR_FILTER_NEAREST,PVR_CULLING_NONE,PVR_ALPHA_ENABLE,
       PVR_DEPTHCMP_ALWAYS,PVR_DEPTHWRITE_DISABLE,PVR_TXRALPHA_DISABLE,PVR_TXRENV_DECAL,PVR_TXRENV_MODULATE,
       PVR_BLEND_SRCALPHA,PVR_BLEND_INVSRCALPHA,PVR_CMD_VERTEX_EOL,PVR_CMD_VERTEX };
typedef int pvr_list_t,pvr_render_stage_t;
typedef void *pvr_ptr_t;
typedef struct { int id,to_texture; void *target; int width,height,stride; } pvr_render_ticket_t;
enum { PVR_RENDER_STAGE_COMPLETE=PVR_RENDER_STAGE_DISPLAYED-1 };
static int copying,writer_stage,released;
static void *render_target=(void *)128;
typedef struct { unsigned flags; float x,y,z,u,v; unsigned argb,oargb; } pvr_vertex_t;
typedef struct { int header[8]; } pvr_poly_hdr_t;
typedef struct { struct {int culling,alpha;} gen; struct {int comparison,write;} depth;
                 struct {int alpha,env;} txr; struct {int src,dst;} blend; } pvr_poly_cxt_t;
typedef struct { unsigned red,green,blue,opacity; } dotr_fade_color_t;
static pvr_render_ticket_t last={1,0}, ticket;
static int world_history_id=1, stage=PVR_RENDER_STAGE_DISPLAYED, tile_major_active=1;
static size_t world_vertex_buffer_bytes;
static pvr_ptr_t front=(void *)32, back=(void *)64;
static int begins, pos, strips, world_fade;
static char order[32];
static unsigned char field[64], ui[32];
static _Alignas(32) unsigned char banks[2][256];
static unsigned char *panel;
static int world_device_error(void) { return -EIO; }
static int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,int *out) {
    if(t->to_texture) { *out=writer_stage; return 0; }
    assert(t==&last); *out=stage; return 0;
}
static pvr_ptr_t pvr_get_front_buffer(void) { return front; }
static pvr_ptr_t pvr_get_back_buffer(void) { return back; }
static void pvr_txr_set_stride(int w) { assert(w==W); }
static void pvr_scene_begin(void) { begins++; pos=strips=0; }
static int pvr_list_begin(int l) { assert(l==(copying ? PVR_LIST_OP_POLY : PVR_LIST_TR_POLY)); return 0; }
static int pvr_scene_next_pass(void) { return 0; }
static int pvr_list_finish(void) { return 0; }
static int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    if(copying) {
        *t=(pvr_render_ticket_t){3,1,render_target,W,H,W};
        copying=0; return 0;
    }
    assert(t==&ticket); order[pos]=0; return 0;
}
static int submit_world_borders(void) { assert(0); }
static int dotr_submit_screen_quad(int *h,unsigned c) {
    assert(h==&world_fade && c==0x80000000); order[pos++]='F'; return 0;
}
static void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,int list,int fmt,int w,int h,void *p,int filt) {
    assert(p==front && list==(copying ? PVR_LIST_OP_POLY : PVR_LIST_TR_POLY) && fmt==7 && w==1024 && h==1024 && filt==PVR_FILTER_NEAREST);
    memset(c,0,sizeof(*c));
}
static void pvr_poly_compile(pvr_poly_hdr_t *h,pvr_poly_cxt_t *c) {
    assert(c->depth.write==PVR_DEPTHWRITE_DISABLE && c->blend.dst==PVR_BLEND_INVSRCALPHA);
    memset(h,0,sizeof(*h));
}
static int pvr_prim(const void *data,size_t n) {
    if(panel && data==panel) { assert(n==32); order[pos++]='P'; }
    else if(panel && data==panel+96) { assert(n==160); order[pos++]='V'; }
    else if(panel && data==panel+32) { assert(n==64); order[pos++]='D'; }
    else if(data==field || data==field+32 || data==ui) {
        assert(n==32); order[pos++]=data==ui?'U':data==field?'A':'B';
    } else if(n==32) order[pos++]='H';
    else {
        const pvr_vertex_t *v=data;
        assert(n==16*sizeof(*v));
        for(int j=0;j<4;j++,v+=4) {
            unsigned x=strips++%320;
            unsigned u=x%160*4+(((uintptr_t)front&PVR_RAM_SIZE)?2:0);
            float y=x<160 ? 31.5f : 32.5f;
            if(v[0].argb==0xbfff8090) {
                assert(v[0].x==4.f*x-8 && v[3].x==4.f*x-4 && v[0].y==10 && v[3].y==906);
            } else {
                assert(v[0].x==2*x && v[3].x==2*x+2 && v[0].y==(copying ? 0 : 16) && v[3].y==(copying ? 448 : 464));
            }
            assert(v[0].u*1024==u && v[3].u*1024==u+2);
            assert(v[0].v*1024==y && v[3].v*1024==y+896);
            assert((v[0].argb>>24)==(copying ? 255 : strips<=320 ? 191 : 64));
        }
    }
    return 0;
}
"""
test += header[header.index("enum dotr_world_list {"):header.index("} dotr_world_base_t;")+len("} dotr_world_base_t;")]
test += src[src.index("enum {\n    HISTORY_TOP"):src.index('#include "../graphics/battle_feedback.h"')]
test += """
typedef struct { void *vram; } pvr_txr_surface_t;
typedef struct { pvr_txr_surface_t image; pvr_render_ticket_t writer; int error; bool started; } dotr_battle_feedback_t;
static int pvr_wait_ready(void) { return 0; }
static int waits;
static int pvr_render_ticket_wait(const pvr_render_ticket_t *t,int want,int ms) {
    assert(t->to_texture && t->target==render_target && want==PVR_RENDER_STAGE_COMPLETE && ms>0);
    ++waits;
    writer_stage=want;
    return 0;
}
static int pvr_txr_surface_begin_render(pvr_txr_surface_t *s,int w,int h) {
    assert(w==640 && h==448 && s->vram==render_target);
    strips=pos=0; copying=1; return 0;
}
static void pvr_txr_surface_release(pvr_txr_surface_t *s) { assert(s->vram==render_target); released++; }
static int dotr_pvr_enter_ordered_pass(void) { return 0; }
"""
test += src[src.index("static int feedback_poll("):src.index("static int submit_world_borders(")]
test += scene[scene.index("static inline int dotr_scene_hidden("):scene.index("/* The scene copies")]
test += src[src.index("static int submit_world("):src.index("int dotr_native_world_submit_base(")]
test += r"""
int main(void) {
    dotr_world_base_t base={.history={32,6}};
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT]={
        [DOTR_WORLD_ORDERED_FIELD]={field,64}, [DOTR_WORLD_ORDERED_UI]={ui,32}};
    /* Full black suppresses history and all covered scene geometry. */
    dotr_fade_color_t fade={.opacity=64};
    #define run(blur) submit_world(&base,spans,&fade,1,blur,false,&ticket)
    world_vertex_buffer_bytes=4096+160+96+2*HISTORY_PACKETS;
    last.id=2; assert(run(0)==-ESTALE); last.id=1;
    last.to_texture=1; assert(run(0)==-EPROTO); last.to_texture=0;
    stage=0; assert(run(0)==-EBUSY); stage=PVR_RENDER_STAGE_DISPLAYED;
    back=front; assert(run(0)==-EIO); back=(void *)64;
    base.history.offset=1; assert(run(0)==-EINVAL);
    base.history.offset=96; assert(run(0)==-EINVAL); base.history.offset=32;
    --world_vertex_buffer_bytes; assert(run(2)==-ENOSPC && !begins);
    assert(!run(0) && !strcmp(order,"AHBUF") && strips==320);
    ++world_vertex_buffer_bytes;
    front=(void *)(PVR_RAM_SIZE+32); last.id=world_history_id=2;
    assert(!run(2) && !strcmp(order,"AHBUHF") && strips==640);
    /* Storage is panel, dialogue, preview. Replay relocates this bank. */
    world_vertex_buffer_bytes+=224;
    base.ui_insert_at=32; base.ui_insert_bytes=160;
    for(int bank=0; bank<2; bank++) {
        panel=banks[bank];
        spans[DOTR_WORLD_ORDERED_UI]=(dotr_world_span_t){panel,256};
        assert(!run(2) && !strcmp(order,"AHBPVDHF") && strips==640);
    }
    panel=NULL;
    base.ui_insert_bytes=0;
    spans[DOTR_WORLD_ORDERED_UI]=(dotr_world_span_t){ui,32};
    world_vertex_buffer_bytes-=224;
    base.history.offset=0; spans[DOTR_WORLD_ORDERED_FIELD]=(dotr_world_span_t){0};
    assert(!run(0) && !strcmp(order,"HUF") && strips==320);
    base.history.argb=0xbfff8090;
    assert(run(0)==-EINVAL);
    base.history.rect[0]=4; base.history.rect[1]=3;
    base.history.rect[2]=324; base.history.rect[3]=227;
    assert(!run(0) && !strcmp(order,"HUF") && strips==320);
    base.history.level=0;
    assert(!run(0) && !strcmp(order,"UF") && !strips);
    dotr_battle_feedback_t f={.image={render_target}};
    assert(dotr_battle_feedback_prepare(&f,NULL)==-ESTALE);
    stage=0;
    assert(dotr_battle_feedback_prepare(&f,&last)==-EAGAIN && !f.started);
    stage=PVR_RENDER_STAGE_DISPLAYED;
    assert(dotr_battle_feedback_prepare(&f,&last)==-EAGAIN && f.started && strips==320);
    assert(dotr_battle_feedback_retire(&f)==-EAGAIN && !released);
    f.writer.target=NULL;
    assert(dotr_battle_feedback_retire(&f)==-EIO && !released);
    f.writer.target=render_target;
    writer_stage=PVR_RENDER_STAGE_COMPLETE;
    assert(!dotr_battle_feedback_prepare(&f,&last) && strips==320);
    assert(!dotr_battle_feedback_retire(&f) && released==1 && !f.image.vram);
    /* Save snapshots the displayed map once. A later modal ticket must
       not replace the source or trigger another copy. */
    writer_stage=0;
    f.image.vram=render_target;
    assert(!dotr_save_map_capture(&f) && waits==1 && strips==320);
    last.id++;
    strips=0;
    assert(!dotr_save_map_capture(&f) && waits==1 && !strips);
    assert(!dotr_battle_feedback_retire(&f) && released==2);
    f.image.vram=render_target;
    assert(dotr_save_map_capture(&f)==-ESTALE && !f.started);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/"feedback"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", "-fsanitize=address,undefined",
                    "-x", "c", "-", "-o", exe], input=test, text=True, check=True)
    subprocess.run([exe], check=True)
