/* Execute the production loading presenter against a strict scene/list stub.
 * The separate resident test verifies original loading state and fade timing. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "loading_screen.h"
#define LOADING_BYTES 32768u
#define LOADING_CRC 1u
#define LOADING_TEXT_WIDTH 159u
#define PVR_TXR_SURFACE_ARGB1555 1
#define PVR_TXR_SURFACE_TWIDDLED 2
#define PVR_FILTER_NONE 0
#define PVR_CULLING_NONE 0
#define PVR_DEPTHCMP_ALWAYS 0
#define PVR_DEPTHWRITE_DISABLE 0
#define PVR_CMD_VERTEX 0
#define PVR_CMD_VERTEX_EOL 1
#define PVR_LIST_OP_POLY 0
#define PVR_LIST_OP_MOD 1
#define PVR_LIST_PT_POLY 2
#define PVR_LIST_TR_POLY 3
static char atlas[LOADING_BYTES];
typedef struct {void *vram;} pvr_txr_surface_t;
typedef struct {bool texture;} pvr_poly_hdr_t;
typedef struct {struct {int culling;} gen;struct {int comparison,write;} depth;bool texture;} pvr_poly_cxt_t;
typedef struct {unsigned flags;float x,y,z,u,v;uint32_t argb;} pvr_vertex_t;
typedef struct {unsigned id;} pvr_render_ticket_t;
typedef struct {int mode;} dotr_status_t;
static pvr_txr_surface_t loading_surface;
static pvr_poly_hdr_t loading_header,screen_cover_header;
static bool loading_ready,loading_allowed,loading_work;
static uint64_t loading_last_present,loading_elapsed_us,renderer_prepared_at,renderer_prepared_wait;
static bool practice_resident;
static pvr_render_ticket_t last_render;
static uint64_t now=1000000;
static unsigned pass,list,scene_count,pump_count,vertices,prepares,loads;
static bool in_scene,in_list,source_active,needs_io=true;
static void renderer_loading_begin(void);
static void renderer_loading_checkpoint(void);
static uint64_t timer_us_gettime64(void) {return now;}
static int pvr_txr_surface_alloc(pvr_txr_surface_t *s,int w,int h,int fmt,int flags,bool mip) {
    assert(w==256&&h==64&&fmt==1&&flags==2&&!mip);s->vram=atlas;return 0;
}
static bool load_direct(const char *path,size_t bytes,unsigned crc,void *dest) {
    assert(!strcmp(path,"/cd/ASSETS/LOADING.PVR")&&bytes==LOADING_BYTES&&crc==LOADING_CRC&&dest==atlas);
    ++loads;return true;
}
static int pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {assert(s->vram==atlas);return 1;}
static void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,int l,int fmt,int w,int h,void *dest,int filter) {
    assert(l==3&&fmt==1&&w==256&&h==64&&dest==atlas&&filter==0);*c=(pvr_poly_cxt_t){.texture=true};
}
static void pvr_poly_cxt_col(pvr_poly_cxt_t *c,int l) {assert(l==3);*c=(pvr_poly_cxt_t){0};}
static void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {*h=(pvr_poly_hdr_t){c->texture};}
static int pvr_wait_ready(void) {assert(!in_scene);return 0;}
static void pvr_scene_begin(void) {assert(!in_scene);in_scene=true;pass=0;list=0;}
static int pvr_list_begin(unsigned l) {
    assert(in_scene&&!in_list&&l==(pass?3:list));in_list=true;return 0;
}
static int pvr_list_finish(void) {assert(in_list);in_list=false;if(!pass)++list;return 0;}
static void renderer_translucent_pass_begin(void) {
    pvr_list_finish();assert(pass<3);++pass;pvr_list_begin(3);
}
static void renderer_overlay_begin(void) {renderer_translucent_pass_begin();}
static int pvr_prim(const void *data,size_t bytes) {
    assert(in_scene&&in_list&&pass==3);
    if(bytes==sizeof(pvr_poly_hdr_t)) {
        assert(data==&loading_header||data==&screen_cover_header);
    } else {
        assert(bytes==4*sizeof(pvr_vertex_t));const pvr_vertex_t *v=data;
        assert(v[3].flags==PVR_CMD_VERTEX_EOL);vertices+=4;
    }
    return 0;
}
static int pvr_scene_finish_tracked(pvr_render_ticket_t *ticket) {
    assert(in_scene&&!in_list&&pass==3);in_scene=false;ticket->id=++scene_count;return 0;
}
static bool dotr_loading_active(void) {return source_active;}
static void dotr_loading_pump(void) {++pump_count;}
static bool renderer_assets_prepare(int mode) {
    assert(mode==10&&!in_scene);++prepares;
    if(needs_io) {
        renderer_loading_begin();now+=50000;renderer_loading_checkpoint();
        now+=50000;renderer_loading_checkpoint();
    }
    return true;
}
static bool practice_textures_prepare(void) {assert(!in_scene);return true;}
#include "../src/renderer/loading_video.inc"
int main(void) {
    assert(loading_renderer_init()&&loads==1);
    source_active=true;
    dotrdc_renderer_prepare((dotr_status_t){10});
    assert(prepares==1&&scene_count==3&&pump_count==3);
    assert(!in_scene&&!loading_allowed&&last_render.id==scene_count);
    assert(dotrdc_renderer_take_loading_us()==100000&&dotrdc_renderer_take_loading_us()==0);
    unsigned old=scene_count;needs_io=false;
    dotrdc_renderer_prepare((dotr_status_t){10});
    assert(scene_count==old&&dotrdc_renderer_take_loading_us()==0);
    source_active=false;needs_io=true;
    dotrdc_renderer_prepare((dotr_status_t){10});
    assert(scene_count==old&&pump_count==3); /* No source gate, no loading frame. */
    assert(dotrdc_renderer_take_loading_us()==100000);
    assert(loads==1); /* Never stream from inside the loading draw. */
    puts("DOTR LOADING PRESENTER HOST PASS source_gate_only=1 no_in_scene_flash=1 four_passes=1 no_gameplay_submission=1 excluded_load_time=1");
}
