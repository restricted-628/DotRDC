/* DotR's startup display path. The game's surface addresses are in 256-byte
 * units, NOT Dreamcast VRAM offsets. Full-page clears are represented once,
 * including pages outside both color buffers; nothing clears unowned PVR RAM. */
#include <dc/pvr.h>
#include <dc/video.h>
#include <dc/biosfont.h>
#include <arch/arch.h>
#include <arch/timer.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <malloc.h>
#include "dreamcast/scanout.h"
#include "dreamcast/game_clock.h"

#include "dreamcast/card_popup.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/viewer_entry.h"
#include "../graphics/screen_quad.h"
#include "../graphics/boot_card_room.h"
#include "../graphics/title_room.h"
#include "../graphics/loading_room.h"
#include "../graphics/native_world.h"
#include "../graphics/native_pvr.h"
#include "dreamcast/title_legacy.h"
#include "dreamcast/title_state.h"
#include <kos/thread.h>

extern int32_t SzFile_DoRequestS(void);
#ifdef DOTR_DC_BGM_CHECKPOINT
#include "dreamcast/bgm.h"
extern int *g_SDValue;
#endif

#define W 640
#define H 448
#define PAGES 512
typedef struct { uint16_t pixel[16]; unsigned valid; } clear_page_t;
static clear_page_t pages[PAGES];
static uint64_t dimx;
static pvr_ptr_t texture;
static pvr_poly_hdr_t header;
static pvr_poly_hdr_t solid_header;
static _Alignas(32) dotr_screen_fade_t world_fade;
static bool tile_major_active;
static uint32_t native_color[2], pending_color;
static int native_active, recording, waiting_bank = -1;
enum { FRAME_EMPTY, FRAME_BOOT, FRAME_TITLE, FRAME_LOADING, FRAME_WORLD, FRAME_RETIRED };
static unsigned bank_kind[2];
static dotr_boot_layer_t pending_boot, boot_banks[2];
static unsigned boot_save_start_ms, boot_save_age_ms, boot_save_last;
static bool boot_save_active;
static dotr_title_layer_t pending_title, title_banks[2];
static dotr_loading_frame_t pending_loading, loading_banks[2];
typedef struct {
    const void *frame;
    dotr_fade_color_t fades[2];
    size_t fade_count;
    bool submitted;
#ifdef DOTR_DC_PVR_TRACE
    int mode;
    unsigned prepare_us, capture_us, retries, submit_us, revealing;
    unsigned replay_bytes, replay_us;
#endif
} world_frame_t;
static const dotr_native_world_renderer_t *world_renderer;
static world_frame_t pending_world, world_banks[2];
static pvr_render_ticket_t last;
static pvr_render_id_t world_history_id;
static bool world_palette_live;
static int faulted, depth_known;
enum {
    OPEN, CLOSE_BOOT, CLOSE_TITLE, CLOSE_LOADING, CLOSE_WORLD, CLOSE_WORLD_OWNER, CLOSE_PVR,
};
static int world_close_error;
static bool world_switching;
static int world_vertex_buffer_bytes;
static unsigned close_phase;
static unsigned depth24;

static int reject(int e) { errno=e; return -1; }

#ifdef DOTR_DC_PVR_TRACE
#include "../graphics/replay_copy.h"
#include "pvr_trace.h"
#endif

enum { WORLD_PASSES = 4 };

static int open_tile_major(int vertex_buffer_bytes) {
    static const pvr_pass_config_t passes[WORLD_PASSES] = {
#ifdef DOTR_BOARD_SHADOWS
        {.opb_sizes = {PVR_BINSIZE_16, PVR_BINSIZE_8, 0, 0, PVR_BINSIZE_16}},
#else
        {.opb_sizes = {PVR_BINSIZE_16, 0, 0, 0, PVR_BINSIZE_16}},
#endif
        {.opb_sizes = {0, 0, PVR_BINSIZE_16, 0, 0}, .autosort_disabled = true},
        {.opb_sizes = {0, 0, PVR_BINSIZE_16, 0, 0}},
        {.opb_sizes = {0, 0, PVR_BINSIZE_16, 0, 0}, .autosort_disabled = true},
    };
    static const pvr_pass_depth_t depth[WORLD_PASSES] = {
        PVR_PASS_DEPTH_CLEAR, PVR_PASS_DEPTH_PRESERVE,
        PVR_PASS_DEPTH_PRESERVE, PVR_PASS_DEPTH_PRESERVE
    };
    const pvr_multipass_options_t options = {.depth = depth, .overflow = PVR_PASS_OVERFLOW_LARGEST};
    pvr_init_params_t params = pvr_default_params;
    if(vertex_buffer_bytes > params.vertex_buf_size)
        params.vertex_buf_size = vertex_buffer_bytes;
    const int status = pvr_init_multipass_ex(&params, passes, WORLD_PASSES, &options);
#ifdef DOTR_BOARD_SHADOWS
    if(status == 0)
        pvr_set_shadow_scale(true, .65f);
#endif
    if(status == 0)
        world_vertex_buffer_bytes = params.vertex_buf_size;
    return status;
}

void dotr_pvr_prepare_ordered(void) {
    if(!tile_major_active)
        pvr_set_presort_mode(true);
}

int dotr_pvr_enter_ordered_pass(void) {
    if(tile_major_active)
        for(unsigned i = 1; i < WORLD_PASSES; ++i)
            if(pvr_scene_next_pass() < 0)
                return -1;
    return 0;
}

static int ensure_scanout_texture(void) {
    if(texture)
        return 0;
    texture = pvr_mem_malloc(1024*512*2);
    if(!texture)
        return reject(ENOMEM);
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_OP_POLY,PVR_TXRFMT_RGB565|PVR_TXRFMT_NONTWIDDLED,
                     1024,512,texture,PVR_FILTER_NONE);
    c.gen.culling=PVR_CULLING_NONE;
    c.txr.env=PVR_TXRENV_REPLACE;
    pvr_poly_compile(&header,&c);
    return 0;
}

static int open_device(bool tile_major, bool legacy_scanout) {
    if(!vid_mode || vid_mode->width!=W || vid_mode->height!=480 || vid_mode->pm!=PM_RGB565)
        return reject(ENOTSUP);
    int status = tile_major ? open_tile_major(world_renderer->vertex_buffer_bytes) : pvr_init_defaults();
    if(status < 0)
        return -1;
#ifdef DOTR_DC_PVR_TRACE
    prior_display=false;
    memset((void *)display_edges,0,sizeof display_edges);
    /* The PVR tears down its event handlers on shutdown, including movie switches. */
    if(pvr_event_handler_add(PVR_EVENT_DISPLAY,display_edge,NULL)<0) {
        int cause=errno;
        close_phase=CLOSE_PVR;
        if(dotr_display_close()<0) return -1;
        return reject(cause);
    }
#endif
    tile_major_active = tile_major;
    if(pvr_set_vertical_scale(1.0f)<0 || (legacy_scanout && ensure_scanout_texture()<0)) {
        /* A failed allocator/setup can still own an initialized PVR. */
        int cause=errno ? errno : EIO;
        close_phase=CLOSE_PVR;
        if(dotr_display_close()<0) return -1;
        return reject(cause);
    }
    pvr_set_bg_color(0,0,0);
    depth_known=0;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c,PVR_LIST_OP_POLY);
    c.gen.culling=PVR_CULLING_NONE;
    pvr_poly_compile(&solid_header,&c);
    if(tile_major_active) {
        pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
        c.gen.culling = PVR_CULLING_NONE;
        c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
        c.depth.write = PVR_DEPTHWRITE_DISABLE;
        dotr_prepare_screen_fade(&world_fade, &c);
    }
    memset(&last,0,sizeof(last));
    world_history_id = 0;
    world_palette_live = false;
    return 0;
}

int dotr_native_display_open(void) {
    if(native_active || texture || faulted || close_phase!=OPEN) return reject(EBUSY);
    if(open_device(world_renderer && world_renderer->tile_major,false)<0) return -1;
    /* Main_Init clears both targets to black before the first draw. */
    native_color[0]=native_color[1]=0xff000000;
    pending_color=0;
    recording=0;
    waiting_bank=-1;
    memset(bank_kind,0,sizeof(bank_kind));
    memset(boot_banks,0,sizeof(boot_banks));
    boot_save_active = false;
    native_active=1;
    return 0;
}

int dotr_native_display_active(void) { return native_active || close_phase!=OPEN; }

void dotr_native_unsupported(const char *operation) {
#ifdef DOTR_DC_PVR_TRACE
    trace_dump();
#endif
    printf("DotR native scene stopped at %s (errno=%d)\n",operation,errno);
    arch_panic("DotR: unsupported native scene");
    __builtin_unreachable();
}

static int record_card_layer(const dotr_vmu_layer_t *layer, unsigned tick) {
    const dotr_card_popups_t *popups = &layer->popups;
    if(!native_active || faulted || close_phase!=OPEN) return reject(ENODEV);
    if(popups->count > 4 || recording || pending_color) return reject(EINVAL);
    bool saving = false;
    for(unsigned i = 0; i < popups->count; ++i)
        saving |= dotr_card_popup_is_saving(&popups->dialogs[i]) != 0;
    if(saving && (!boot_save_active || tick != boot_save_last)) {
        const unsigned now = (unsigned)timer_ms_gettime64();
        if(!boot_save_active || tick - boot_save_last > 1)
            boot_save_start_ms = now;
        boot_save_age_ms = now - boot_save_start_ms;
    }
    boot_save_active = saving;
    boot_save_last = tick;
    pending_boot = (dotr_boot_layer_t){
        .layer = *layer, .tick = saving ? boot_save_age_ms : 0
    };
    recording = FRAME_BOOT;
    return 0;
}

int dotr_native_boot_record(const dotr_card_popups_t *popups, unsigned tick) {
    if(!popups)
        return reject(EINVAL);
    const dotr_vmu_layer_t layer = {.popups = *popups};
    return record_card_layer(&layer, tick);
}

int dotr_native_vmu_record(const dotr_vmu_layer_t *layer, unsigned tick) {
    if(!layer || (!layer->pick && !layer->popups.count))
        return reject(EINVAL);
    return record_card_layer(layer, tick);
}

static void card_bank_displayed(unsigned bank) {
    const dotr_vmu_layer_t *layer = &boot_banks[bank].layer;
    if(layer->progress)
        dotr_game_vmu_presented(layer->sequence);
}

int dotr_native_title_release_legacy(void) {
    if(last.id && pvr_render_ticket_wait(&last,PVR_RENDER_STAGE_COMPLETE,5000)<0) return -1;
    int status;
    while((status=dotr_text_prepare_native_title())==-EAGAIN) {
        SzFile_DoRequestS();
        thd_pass();
    }
    return status<0 ? reject(-status) : 0;
}

int dotr_native_title_record(const dotr_title_state_t *state) {
    if(!native_active || faulted || close_phase!=OPEN) return reject(ENODEV);
    if(!state || recording || pending_color) return reject(EINVAL);
    dotr_title_layer_t next={.title=*state};
    if(!state->prompt_only || state->menu_alpha==128) {
        int status=dotr_title_state_status();
        if(status==-EAGAIN) return 1;
        if(status<0) return reject(-status);
        status=dotr_rose_frame_capture(&next.roses);
        if(status<0) return reject(-status);
    }
    pending_title=next;
    recording=FRAME_TITLE;
    return 0;
}

int dotr_native_loading_record(const dotr_loading_layer_t *layer) {
    if (!native_active || faulted || close_phase!=OPEN) return reject(ENODEV);
    if (!layer || recording || pending_color) return reject(EINVAL);
    pending_loading = (dotr_loading_frame_t){ .layer = *layer };
    recording = FRAME_LOADING;
    return 0;
}

void dotr_native_loading_idle_wait(void) {
    vid_waitvbl();
}

int dotr_native_world_install(const dotr_native_world_renderer_t *renderer) {
    if(native_active || texture || faulted || close_phase != OPEN)
        return reject(EBUSY);
    if(renderer && (!renderer->accepts || !renderer->capture || !renderer->submit || !renderer->release))
        return reject(EINVAL);
    world_renderer = renderer;
    return 0;
}

bool dotr_native_world_palette_retained(void) {
    return world_palette_live;
}

int dotr_native_world_preceding_ticket(pvr_render_ticket_t *ticket) {
    if(!ticket)
        return -EINVAL;
    if(!native_active || faulted || close_phase != OPEN)
        return -ENODEV;
    if(recording || pending_color)
        return -EBUSY;
    *ticket = last;
    return 0;
}

int dotr_native_world_accepts(int mode) {
    return !world_switching && world_renderer && world_renderer->accepts(mode);
}

struct dotr_viewer_host *dotr_viewer_deck_host(void) {
    if(!native_active || faulted || close_phase != OPEN || !tile_major_active ||
       world_vertex_buffer_bytes < DOTR_VIEWER_TA_BYTES || !dotr_native_world_accepts(6))
        return NULL;
    return world_renderer->viewer;
}

int dotr_native_world_before_view(int mode) {
    if(!world_renderer || !world_renderer->before_view)
        return 0;
    if(!native_active || faulted || close_phase != OPEN)
        return -ENODEV;
    if(recording || pending_color || pending_world.frame)
        return -EBUSY;
    if(!dotr_native_world_accepts(mode))
        return -ENOTSUP;
    return world_renderer->before_view(mode);
}

int dotr_native_world_record(int mode) {
    if(!native_active || faulted || close_phase != OPEN)
        return reject(ENODEV);
    if(recording || pending_color)
        return reject(EBUSY);
    if(!dotr_native_world_accepts(mode))
        return reject(ENOTSUP);
#ifdef DOTR_DC_PVR_TRACE
    static uint64_t start;
    static unsigned retries;
    if(!retries) {
        start = timer_us_gettime64();
        replay_bytes = replay_us = 0;
        dotr_trace_world_phase("prepare", 0);
    }
#endif
    if(world_renderer->prepare) {
        int status = world_renderer->prepare(mode);
        if(status == -EAGAIN) {
#ifdef DOTR_DC_PVR_TRACE
            ++retries;
#endif
            /* Don't wait a whole field per texture band. Give the file
             * queue one turn and yield to workers when it can't advance. */
            int progress = SzFile_DoRequestS();
#ifdef DOTR_DC_BGM_CHECKPOINT
            dotr_bgm_refill_due(g_SDValue);
#endif
            if(!progress) thd_pass();
            return 1;
        }
        if(status != 0) {
#ifdef DOTR_DC_PVR_TRACE
            trace_failure(mode, status, retries, start);
#endif
            return reject(status < 0 ? -status : EIO);
        }
    }
#ifdef DOTR_DC_PVR_TRACE
    const uint64_t prepared = timer_us_gettime64();
    trace_phase = "capture";
#endif
    const void *frame = NULL;
    int status = world_renderer->capture(mode, &frame);
#ifdef DOTR_DC_PVR_TRACE
    if(status || !frame)
        trace_failure(mode, status ? status : -EIO, retries, start);
#endif
    if(status < 0)
        return reject(-status);
    if(status != 0 || !frame)
        return reject(EIO);
    pending_world = (world_frame_t){.frame = frame};
#ifdef DOTR_DC_PVR_TRACE
    pending_world.mode = mode;
    pending_world.revealing = trace_revealing;
    pending_world.prepare_us = (unsigned)(prepared - start);
    pending_world.capture_us = (unsigned)(timer_us_gettime64() - prepared);
    pending_world.retries = retries;
    retries = 0;
    pending_world.replay_bytes = replay_bytes;
    pending_world.replay_us = replay_us;
#endif
    recording = FRAME_WORLD;
    return 0;
}

static void release_world(world_frame_t *frame) {
    if(frame->frame) {
        world_renderer->release(frame->frame);
        *frame = (world_frame_t){0};
    }
}

static void drop_world_banks(void) {
    world_history_id = 0;
    world_palette_live = false;
    for(unsigned bank = 0; bank < 2; ++bank) {
        if(bank_kind[bank] != FRAME_WORLD && bank_kind[bank] != FRAME_RETIRED)
            continue;
        if(waiting_bank == (int)bank)
            waiting_bank = -1;
        release_world(&world_banks[bank]);
        bank_kind[bank] = FRAME_EMPTY;
        native_color[bank] = 0xff000000;
    }
}

int dotr_native_world_drain(const dotr_native_world_renderer_t *renderer) {
    if(!native_active || faulted || close_phase != OPEN)
        return -ENODEV;
    if(!renderer || renderer != world_renderer)
        return -ESTALE;
    if(world_switching || recording || pending_color || pending_world.frame)
        return -EBUSY;
    if(last.id) {
        pvr_render_stage_t stage;
        if(pvr_render_ticket_get_stage(&last, &stage) < 0)
            return errno ? -errno : -EIO;
        if(stage < PVR_RENDER_STAGE_COMPLETE)
            return -EAGAIN;
    }
    drop_world_banks();
    if(renderer->invalidate_palette)
        renderer->invalidate_palette();
    return 0;
}

int dotr_native_world_switch(const dotr_native_world_renderer_t *renderer) {
    if(!native_active || faulted || close_phase != OPEN)
        return -ENODEV;
    if(recording || pending_color || pending_world.frame)
        return -EBUSY;
    if(renderer && (!renderer->accepts || !renderer->capture || !renderer->submit ||
                    !renderer->release || renderer->tile_major != tile_major_active ||
                    renderer->vertex_buffer_bytes > world_vertex_buffer_bytes))
        return -ENOTSUP;

    if(!world_switching) {
        if(renderer == world_renderer)
            return 0;
        if(last.id && pvr_render_ticket_wait(&last, PVR_RENDER_STAGE_COMPLETE, 5000) < 0)
            return errno ? -errno : -EIO;
        world_switching = true;
        drop_world_banks();
    }
    if(world_renderer && world_renderer->close) {
        const int status = world_renderer->close();
        if(status)
            return status < 0 ? status : -EIO;
    }
    world_renderer = renderer;
    world_switching = false;
    return 0;
}

int dotr_native_fade(const dotr_fade_color_t *color) {
    if(!native_active || faulted || close_phase!=OPEN) return reject(ENODEV);
    if (recording == FRAME_WORLD) {
        if (!color || color->opacity > 128 || pending_world.fade_count == 2)
            return reject(ENOTSUP);
        pending_world.fades[pending_world.fade_count++] = *color;
        return 0;
    }
    if (recording == FRAME_LOADING) {
        if (!color || color->opacity > 128 || pending_loading.fade_count == 2)
            return reject(ENOTSUP);
        pending_loading.fades[pending_loading.fade_count++] = *color;
        return 0;
    }
    if(recording==FRAME_TITLE) {
        if(!color || color->opacity>128 || pending_title.fade_count==2) return reject(ENOTSUP);
        pending_title.fades[pending_title.fade_count++]=*color;
        return 0;
    }
    if(recording==FRAME_BOOT && (pending_boot.layer.popups.count || pending_boot.layer.pick)) {
        if(!color || color->opacity > 128 || pending_boot.fade_count == 2) return reject(ENOTSUP);
        pending_boot.fades[pending_boot.fade_count++] = *color;
        return 0;
    }
    if(!color || color->opacity>128)
        return reject(ENOTSUP);
    /* The empty boot frame may carry both transition fades. Black over
     * an already black target leaves the same solid result. */
    if(pending_color) {
        if(recording == FRAME_BOOT && pending_color == 0xff000000 &&
           !color->red && !color->green && !color->blue)
            return 0;
        return reject(ENOTSUP);
    }
    if(color->opacity<128 && (color->red || color->green || color->blue))
        return reject(ENOTSUP);
    if((color->red!=0 && color->red!=255) || (color->green!=0 && color->green!=255) ||
       (color->blue!=0 && color->blue!=255)) return reject(ENOTSUP);
    pending_color=0xff000000u | ((uint32_t)color->red<<16) | ((uint32_t)color->green<<8) | color->blue;
    return 0;
}

int dotr_display_open(const void *packet, unsigned bytes) {
    const uint32_t *v=packet;
    const uint64_t *q=packet;
    if(native_active || texture || faulted || close_phase!=OPEN) return reject(EBUSY);
    if(bytes!=160 || !q || ((uintptr_t)q & 15) ||
       v[0]!=0x10000009 || v[1] || v[2]!=0x01000404 || v[3]!=0x20000000 ||
       v[4]!=0x05000000 || v[5] || v[6] || v[7]!=0x51000008 ||
       q[4]!=UINT64_C(0x1000000000008007) || q[5]!=14 ||
       q[6]!=1 || q[7]!=0x46 || q[8]!=UINT64_C(0x01bf0000027f0000) || q[9]!=0x40 ||
       q[10]!=1 || q[11]!=0x1a || q[12]!=(UINT64_C(128)<<32) || q[13]!=0x3b ||
       q[14]!=0xc0c0c0 || q[15]!=0x3d || q[16]!=1 || q[17]!=0x45 || q[19]!=0x44)
        return reject(ENOTSUP);
    if(open_device(false,true)<0) return -1;
    dimx=q[18];
    memset(pages,0,sizeof(pages));
    memset(&last,0,sizeof(last));
    return 0;
}

static unsigned channel5(unsigned c,int d) {
    int n=(int)c+d;
    return (unsigned)(n<0?0:n>255?255:n)>>3;
}

static void fill_pages(unsigned first,unsigned n,uint32_t rgba) {
    clear_page_t value={.valid=1};
    for(unsigned i=0;i<16;++i) {
        int d=(int)((dimx>>(4*i))&7);
        if(d>=4) d-=8;
        unsigned r=channel5(rgba&255,d), g=channel5((rgba>>8)&255,d);
        unsigned b=channel5((rgba>>16)&255,d);
        value.pixel[i]=r|(g<<5)|(b<<10)|((rgba>>16)&0x8000);
    }
    for(unsigned i=0;i<n;i++) pages[first+i]=value;
}

int dotr_display_clear(const void *packet,unsigned bytes) {
    if(native_active) return reject(ENOTSUP);
    const uint64_t *q=packet;
    if(!texture || faulted || close_phase!=OPEN) return reject(ENODEV);
    if(!q || ((uintptr_t)q&15) || bytes!=288) return reject(EINVAL);
    unsigned w=((q[10]>>16)&2047)+1, h=((q[10]>>48)&2047)+1;
    unsigned n=(w/64)*(h/64);
    if((w|h)&63 || w>1024 || h>1024 || !n || n>PAGES) return reject(ENOTSUP);
    uint64_t ox=(2048-w/2)*16, oy=(2048-h/2)*16;
    if(q[0]!=0x10000010 || q[1] || q[2]!=UINT64_C(0x1000000000000008) || q[3]!=14 ||
       q[4]!=(UINT64_C(10)<<24 | (uint64_t)(w/64)<<16) || q[5]!=0x4c ||
       q[6]!=(UINT64_C(1)<<32 | n) || q[7]!=0x4e || q[8]!=(oy<<32|ox) ||
       q[9]!=0x18 || q[10]!=((uint64_t)(w-1)<<16|(uint64_t)(h-1)<<48) || q[11]!=0x40 ||
       q[12]!=1 || q[13]!=0x1a || q[14]!=1 || q[15]!=0x46 || q[16]!=1 ||
       q[17]!=0x45 || q[18]!=0x30000 || q[19]!=0x47 ||
       q[20]!=UINT64_C(0x1000000000008006) || q[21]!=14 || q[22]!=0x30000 ||
       q[23]!=0x47 || q[24]!=6 || q[25]!=0 || q[26]>>32!=0x3f800000 ||
       q[27]!=1 || q[28] || q[29]!=5 || q[30]!=0xfff0fff0 || q[31]!=5 ||
       q[32]!=0x50000 || q[33]!=0x47 || q[34]!=0x70000000 || q[35])
        return reject(ENOTSUP);
    fill_pages(0,n,(uint32_t)q[26]);
    if(n>140) depth_known=0;
    return 0;
}

void dotr_submit_clear_packet(const void *q,unsigned bytes) {
    if(dotr_display_clear(q,bytes)<0) arch_panic("DotR: unsupported or unowned display clear");
}

int dotr_display_read_page(unsigned page,unsigned x,unsigned y,unsigned *pixel) {
    if(native_active) return reject(ENOTSUP);
    if(!texture || !pixel || page>=PAGES || x>=64 || y>=64) return reject(EINVAL);
    if(!pages[page].valid) return reject(ENODATA);
    *pixel=pages[page].pixel[(y&3)*4+(x&3)];
    return 0;
}

static int submit_scanout(const pvr_poly_hdr_t *hdr,uint32_t argb,
                          float u,float v,float inset_u,float inset_v);

static int draw_scanout(const pvr_poly_hdr_t *hdr,uint32_t argb) {
    if(submit_scanout(hdr,argb,640.0f/1024,448.0f/512,0,0)<0)
        return -1;
    if(pvr_render_ticket_wait(&last,PVR_RENDER_STAGE_DISPLAYED,5000)<0) {
        faulted=1;
        return -1;
    }
    return 0;
}

int dotr_display_present(int w,int h,int base,int psm,int blend) {
    if(native_active) return reject(ENOTSUP);
    if(!texture || faulted || close_phase!=OPEN) return reject(ENODEV);
    if(w!=W || h!=H || (base!=0 && base!=70*32) || psm!=10 || (blend!=127 && blend!=255))
        return reject(ENOTSUP);
    unsigned start=(unsigned)base>>5;
    for(unsigned i=0;i<70;i++) {
        if(!pages[start+i].valid) return reject(ENODATA);
        /* Half-blend is exact for a vertically invariant image; don't
         * substitute dimming for the displaced second display circuit. */
        if(blend==127) {
            for(unsigned j=4;j<16;j++)
                if(pages[start+i].pixel[j]!=pages[start+i].pixel[j&3]) return reject(ENOTSUP);
            if(i>=10 && memcmp(pages[start+i].pixel,pages[start+i-10].pixel,8))
                return reject(ENOTSUP);
        }
    }
    /* This producer waits for DISPLAYED below. A failed wait poisons the
     * owner: even shutdown cannot free or overwrite the sampled texture. */
    if(pvr_wait_ready()<0) return -1;
    _Alignas(32) uint16_t row[W];
    for(unsigned y=0;y<H;y++) {
        for(unsigned x=0;x<W;x++) {
            unsigned p=pages[start+(y>>6)*10+(x>>6)].pixel[(y&3)*4+(x&3)];
            unsigned g=(p>>5)&31;
            row[x]=((p&31)<<11)|((g*2+(g>>4))<<5)|((p>>10)&31);
        }
        pvr_txr_load(row,(uint8_t *)texture+y*2048,sizeof(row));
    }
    return draw_scanout(&header,0xffffffff);
}

enum movie_surface_state { MOVIE_FREE, MOVIE_READY, MOVIE_DRAWING };
enum { MOVIE_RETIRE_TIMEOUT_MS = 5000 };

struct movie_surface {
    pvr_txr_surface_t texture;
    pvr_poly_hdr_t header;
    pvr_render_ticket_t ticket;
    uint64_t deadline;
    enum movie_surface_state state;
};

static struct {
    struct movie_surface surfaces[2];
    pvr_txr_request_t *transfer;
    pvr_render_ticket_t last_draw;
    uint8_t *blocks;
    size_t block_bytes;
    unsigned width, rows, texture_width, texture_height;
    unsigned upload, draw;
    bool opened, exclusive, packed;
    int (*restore_world)(void);
} movie;

int dotr_display_movie_finish(void);

static void restore_game_display(void) {
    if(pvr_shutdown()<0)
        arch_panic("DotR: movie PVR did not retire");
    if((movie.restore_world && movie.restore_world()<0) || dotr_native_display_open()<0)
        arch_panic("DotR: game PVR could not resume after movie");
}

int dotr_display_movie_open(unsigned width,unsigned rows,bool title_transition) {
    if(movie.opened || (!native_active && !texture) || faulted || close_phase!=OPEN)
        return reject(ENODEV);
    if(!width || !rows || width>W || rows>H || (width&15) || (rows&15))
        return reject(EINVAL);
    if(recording || world_switching || (waiting_bank>=0 && bank_kind[waiting_bank]==FRAME_WORLD))
        return reject(EBUSY);

#ifdef DOTR_DC_TM2X
    /* libTM2X submits a single opaque pass, not the game's tile-major plan. */
    if(native_active && tile_major_active) {
        if(world_renderer && !world_renderer->reopen)
            return reject(ENOTSUP);
        title_transition=true;
    }
#endif
    movie.exclusive=title_transition && native_active && (!world_renderer || world_renderer->reopen);
    if(movie.exclusive) {
        movie.restore_world=world_renderer ? world_renderer->reopen : NULL;
        /* This happens before movie audio starts. Retire the game's owners
         * before changing the allocator or the TA pass configuration. */
        const uint64_t deadline=timer_ms_gettime64()+MOVIE_RETIRE_TIMEOUT_MS;
        int status;
        do {
            status=dotr_display_close_status();
            if(status==0) thd_pass();
        } while(status==0 && timer_ms_gettime64()<deadline);
        if(status!=1)
            arch_panic("DotR: game PVR did not retire for movie");
        pvr_init_params_t params=pvr_default_params;
        params.opb_sizes[PVR_LIST_OP_POLY]=PVR_BINSIZE_8;
        for(unsigned i=1;i<5;++i) params.opb_sizes[i]=0;
        params.vertex_buf_size=128*1024;
        if(pvr_init(&params)<0) {
            const int error=errno ? errno : EIO;
            if((movie.restore_world && movie.restore_world()<0) || dotr_native_display_open()<0)
                arch_panic("DotR: game PVR could not resume after movie setup");
            memset(&movie,0,sizeof(movie));
            return reject(error);
        }
        memset(&last,0,sizeof(last));
        pvr_set_bg_color(0,0,0);
    }
    movie.opened=true;
#ifdef DOTR_DC_TM2X
    /* The player allocates and retires its own texture and render ticket. */
    return 0;
}
#else
    movie.width=width;
    movie.rows=rows;
    movie.texture_width=width<=256 ? 256 : width<=512 ? 512 : 1024;
    movie.texture_height=rows<=256 ? 256 : 512;
    for(unsigned i=0;i<2;++i) {
        struct movie_surface *surface=&movie.surfaces[i];
        if(pvr_txr_surface_alloc(&surface->texture,movie.texture_width,movie.texture_height,
                                 PVR_TXR_SURFACE_YUV422,PVR_TXR_SURFACE_LINEAR,false)<0)
            goto fail;
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_OP_POLY,PVR_TXRFMT_YUV422|PVR_TXRFMT_NONTWIDDLED,
                         movie.texture_width,movie.texture_height,surface->texture.vram,
                         PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;
        c.txr.env=PVR_TXRENV_REPLACE;
        pvr_poly_compile(&surface->header,&c);
    }
    if(pvr_txr_surface_yuv_input_size(&movie.surfaces[0].texture,PVR_TXR_YUV420,&movie.block_bytes)<0)
        goto fail;
    movie.blocks=memalign(32,movie.block_bytes);
    if(!movie.blocks)
        goto fail;
    /* Initialize the macroblocks outside the active picture once. */
    for(size_t offset=0;offset<movie.block_bytes;offset+=384) {
        memset(movie.blocks+offset,128,128);
        memset(movie.blocks+offset+128,16,256);
    }
    return 0;

fail: {
        const int error=errno ? errno : ENOMEM;
        dotr_display_movie_finish();
        return reject(error);
    }
}

static int movie_service(void) {
    struct movie_surface *upload=&movie.surfaces[movie.upload];
    if(movie.transfer) {
        pvr_txr_request_status_t status;
        if(pvr_txr_request_get_status(movie.transfer,&status)<0)
            return -1;
        if(status.state>=PVR_TXR_REQUEST_COMPLETE) {
            if(pvr_txr_request_destroy(movie.transfer)<0)
                return -1;
            movie.transfer=NULL;
            if(status.state!=PVR_TXR_REQUEST_COMPLETE)
                return reject(status.result ? status.result : EIO);
            upload->state=MOVIE_READY;
            movie.upload^=1;
        } else if(timer_ms_gettime64()>=upload->deadline) {
            return reject(ETIMEDOUT);
        }
    }
    if(movie.packed) {
        if(pvr_txr_surface_yuv_upload_async(&upload->texture,PVR_TXR_YUV420,
                                            movie.blocks,movie.block_bytes,&movie.transfer)<0) {
            if(errno!=EBUSY) return -1;
            if(timer_ms_gettime64()>=upload->deadline) return reject(ETIMEDOUT);
        } else {
            movie.packed=false;
        }
    }

    struct movie_surface *draw=&movie.surfaces[movie.draw];
    if(draw->state==MOVIE_READY && pvr_check_ready()==0) {
        if(submit_scanout(&draw->header,0xffffffff,
                          (float)movie.width/movie.texture_width,(float)movie.rows/movie.texture_height,
                          0.5f/movie.texture_width,0.5f/movie.texture_height)<0)
            return -1;
        draw->ticket=last;
        movie.last_draw=last;
        draw->deadline=timer_ms_gettime64()+MOVIE_RETIRE_TIMEOUT_MS;
        draw->state=MOVIE_DRAWING;
        movie.draw^=1;
    } else if(draw->state==MOVIE_READY && timer_ms_gettime64()>=draw->deadline) {
        return reject(ETIMEDOUT);
    }
    return 0;
}

int dotr_display_movie_ready(void) {
    if(!movie.opened || !movie.blocks || faulted)
        return reject(ENODEV);
    if(movie_service()<0)
        return -1;
    if(movie.transfer || movie.packed)
        return reject(EAGAIN);
    struct movie_surface *surface=&movie.surfaces[movie.upload];
    if(surface->state==MOVIE_DRAWING) {
        pvr_render_stage_t stage;
        if(pvr_render_ticket_get_stage(&surface->ticket,&stage)<0)
            return -1;
        /* Rasterization has finished sampling the old texture. The display
         * controller owns the framebuffer, so DMA may now reuse the surface. */
        if(stage>=PVR_RENDER_STAGE_COMPLETE)
            surface->state=MOVIE_FREE;
        else if(timer_ms_gettime64()>=surface->deadline)
            return reject(ETIMEDOUT);
    }
    return surface->state==MOVIE_FREE ? 0 : reject(EAGAIN);
}

static inline __attribute__((always_inline)) void movie_pack_planes(uint8_t *blocks,
    const uint8_t *luma,const uint8_t *cb,const uint8_t *cr,unsigned width,unsigned rows,
    unsigned texture_width) {
    /* Holly consumes U64, V64, then four Y 8×8 blocks in raster order. */
    for(unsigned y=0;y<rows;y+=16) {
        for(unsigned x=0;x<width;x+=16) {
            uint8_t *dst=blocks+384*((y/16)*(texture_width/16)+x/16);
            const unsigned uv=(y/2)*(width/2)+x/2;
            for(unsigned row=0;row<8;++row) {
                memcpy(dst+row*8,cb+uv+row*(width/2),8);
                memcpy(dst+64+row*8,cr+uv+row*(width/2),8);
                const uint8_t *top=luma+(y+row)*width+x;
                const uint8_t *bottom=top+8*width;
                memcpy(dst+128+row*8,top,8);
                memcpy(dst+192+row*8,top+8,8);
                memcpy(dst+256+row*8,bottom,8);
                memcpy(dst+320+row*8,bottom+8,8);
            }
        }
    }
}

int dotr_display_movie(const uint8_t *luma,const uint8_t *cb,const uint8_t *cr,
                       unsigned width,unsigned rows) {
    if(!movie.opened || !luma || !cb || !cr || width!=movie.width || rows!=movie.rows)
        return reject(EINVAL);
    if(movie.transfer || movie.packed || movie.surfaces[movie.upload].state!=MOVIE_FREE)
        return reject(EBUSY);

    /* Select word copies once per picture. Width and block offsets preserve
     * alignment on every row. Other plane layouts use ordinary byte loads. */
    uint8_t *blocks=__builtin_assume_aligned(movie.blocks,32);
    if(!(((uintptr_t)luma | (uintptr_t)cb | (uintptr_t)cr)&3)) {
        movie_pack_planes(blocks,__builtin_assume_aligned(luma,4),
                          __builtin_assume_aligned(cb,4),__builtin_assume_aligned(cr,4),
                          width,rows,movie.texture_width);
    } else {
        movie_pack_planes(blocks,luma,cb,cr,width,rows,movie.texture_width);
    }
    /* Start DMA before the next decode slice. Only staging bytes remain
     * borrowed after this call, so the decoder can release its picture. */
    movie.surfaces[movie.upload].deadline=timer_ms_gettime64()+MOVIE_RETIRE_TIMEOUT_MS;
    movie.packed=true;
    return movie_service();
}

#endif

int dotr_display_movie_finish(void) {
    if(!movie.opened)
        return 0;
    int error=0;
#ifndef DOTR_DC_TM2X
    const uint64_t deadline=timer_ms_gettime64()+MOVIE_RETIRE_TIMEOUT_MS;
    while(movie.transfer || movie.packed || movie.surfaces[movie.draw].state==MOVIE_READY) {
        if(movie_service()<0) {
            error=errno ? errno : EIO;
            break;
        }
        if(timer_ms_gettime64()>=deadline) {
            error=ETIMEDOUT;
            break;
        }
        thd_pass();
    }
    if(movie.transfer) {
        pvr_txr_request_status_t status;
        if(pvr_txr_request_wait(movie.transfer,MOVIE_RETIRE_TIMEOUT_MS,&status)<0 && !error)
            error=errno ? errno : EIO;
        if(pvr_txr_request_destroy(movie.transfer)<0)
            arch_panic("DotR: movie texture transfer did not retire");
    }
    if(faulted)
        arch_panic("DotR: movie PVR submission did not retire");
    if(movie.last_draw.id &&
       pvr_render_ticket_wait(&movie.last_draw,PVR_RENDER_STAGE_DISPLAYED,MOVIE_RETIRE_TIMEOUT_MS)<0)
        arch_panic("DotR: movie display did not retire");
    for(unsigned i=0;i<2;++i)
        pvr_txr_surface_release(&movie.surfaces[i].texture);
    free(movie.blocks);
#endif
    if(movie.exclusive)
        restore_game_display();
    memset(&movie,0,sizeof(movie));
    return error ? reject(error) : 0;
}

static int submit_scanout(const pvr_poly_hdr_t *hdr,uint32_t argb,
                          float u,float v,float inset_u,float inset_v) {
    pvr_scene_begin();
    if(pvr_list_begin(PVR_LIST_OP_POLY)<0 || dotr_submit_screen_quad_region(hdr,argb,inset_u,inset_v,u-inset_u,v-inset_v)<0 || pvr_list_finish()<0 ||
       dotr_pvr_enter_ordered_pass()<0 || pvr_scene_finish_tracked(&last)<0) {
        faulted=1;
        return -1;
    }
    if(!last.id || last.to_texture) {
        faulted=1;
        return reject(EPROTO);
    }
    return 0;
}

static int world_device_error(void) {
    return errno ? -errno : -EIO;
}

enum {
    HISTORY_TOP = (480 - H) / 2,
    HISTORY_PACKETS = sizeof(pvr_poly_hdr_t) + (W / 2) * 4 * sizeof(pvr_vertex_t),
};

static int submit_world_history(pvr_ptr_t front, unsigned level, const dotr_field_history_t *field, bool copy) {
    const bool tinted = field && field->argb;
    const float *r = tinted ? field->rect : NULL;
    const float sx = r ? W / (r[2] - r[0]) : 1.f;
    const float sy = r ? H / (r[3] - r[1]) : 1.f;
    const float left = r ? r[0] : 0.f;
    const float top = r ? r[1] : 0.f;
    const bool high_bank = ((uintptr_t)front & PVR_RAM_SIZE) != 0;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, copy ? PVR_LIST_OP_POLY : PVR_LIST_TR_POLY,
                     PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED | PVR_TXRFMT_X32_STRIDE,
                     1024, 1024, front, PVR_FILTER_NEAREST);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.alpha = PVR_ALPHA_ENABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.txr.alpha = PVR_TXRALPHA_DISABLE;
    c.txr.env = tinted ? PVR_TXRENV_MODULATE : PVR_TXRENV_DECAL;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_hdr_t hdr;
    pvr_poly_compile(&hdr, &c);
    if(pvr_prim(&hdr, sizeof(hdr)) < 0)
        return world_device_error();

    /* Each 32-bit framebuffer word occupies two adjacent texels on
     * one half of the 64-bit aperture. Point sampling avoids reading
     * the other framebuffer's interleaved words. A displayed row
     * spans two stride-640 texture rows. Sample at their centers. */
    const uint32_t argb = tinted ? field->argb : ((level * 16 * 255 + 64) >> 7) << 24 | 0xffffffu;
    enum { STRIPS_PER_BATCH = 4 };
    _Static_assert((W / 2) % STRIPS_PER_BATCH == 0, "whole history batches");
    pvr_vertex_t vertices[STRIPS_PER_BATCH][4];
    for(unsigned first = 0; first < W / 2; first += STRIPS_PER_BATCH) {
        for(unsigned j = 0; j < STRIPS_PER_BATCH; ++j) {
            const unsigned strip = first + j;
            const float x = (float)(strip * 2);
            const float u = (float)((strip % (W / 4)) * 4 + (high_bank ? 2 : 0));
            const float v = 2 * HISTORY_TOP + (strip < W / 4 ? -0.5f : 0.5f);
            for(unsigned corner = 0; corner < 4; ++corner) {
                const bool right = corner & 1;
                const bool bottom = corner & 2;
                vertices[j][corner] = (pvr_vertex_t){
                    .flags = corner == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x = (x + (right ? 2 : 0) - left) * sx,
                    .y = (copy ? 0 : HISTORY_TOP) + ((bottom ? H : 0) - top) * sy, .z = 1.0f,
                    .u = (u + (right ? 2 : 0)) / 1024,
                    .v = (v + (bottom ? 2 * H : 0)) / 1024,
                    .argb = argb,
                };
            }
        }
        if(pvr_prim(vertices, sizeof(vertices)) < 0)
            return world_device_error();
    }
    return 0;
}

#include "../graphics/battle_feedback.h"

static int feedback_poll(dotr_battle_feedback_t *f) {
    if(!f->started) return 0;
    const pvr_render_ticket_t *t=&f->writer;
    if(!t->id || !t->to_texture || t->target!=f->image.vram ||
       t->width!=W || t->height!=H || t->stride!=W) return -EIO;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(t,&stage)<0) return world_device_error();
    return stage<PVR_RENDER_STAGE_COMPLETE ? -EAGAIN : 0;
}

int dotr_battle_feedback_prepare(dotr_battle_feedback_t *f,const pvr_render_ticket_t *previous) {
    if(!f->image.vram) return 0;
    if(f->started) {
        int rc=feedback_poll(f);
        return rc ? rc : f->error;
    }
    if(!previous || previous->to_texture || !world_history_id ||
       previous->id!=world_history_id || previous->id!=last.id) return -ESTALE;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(previous,&stage)<0) return world_device_error();
    if(stage!=PVR_RENDER_STAGE_DISPLAYED) return -EAGAIN;
    pvr_ptr_t front=pvr_get_front_buffer();
    if(!front || front==pvr_get_back_buffer()) return -EIO;
    if(pvr_wait_ready()<0) return world_device_error();
    pvr_txr_set_stride(W);
    if(pvr_txr_surface_begin_render(&f->image,W,H)<0) return world_device_error();
    f->started=true;
    int rc=0;
    if(pvr_list_begin(PVR_LIST_OP_POLY)<0) rc=world_device_error();
    else {
        rc=submit_world_history(front,8,NULL,true);
        if(pvr_list_finish()<0 && !rc) rc=world_device_error();
    }
    if(dotr_pvr_enter_ordered_pass()<0 && !rc) rc=world_device_error();
    if(pvr_scene_finish_tracked(&f->writer)<0) return f->error=world_device_error();
    f->error=rc;
    return rc ? rc : feedback_poll(f);
}

int dotr_battle_feedback_retire(dotr_battle_feedback_t *f) {
    int rc=feedback_poll(f);
    if(rc) return rc;
    if(f->image.vram) pvr_txr_surface_release(&f->image);
    *f=(dotr_battle_feedback_t){0};
    return 0;
}

int dotr_save_map_capture(dotr_battle_feedback_t *map) {
    /* Capture only the last displayed world, before the first card frame.
     * The modal owns this copy, not a replay bank or the live front page. */
    int rc=dotr_battle_feedback_prepare(map,&last);
    if(rc==-EAGAIN && map->started && map->writer.id) {
        if(pvr_render_ticket_wait(&map->writer,PVR_RENDER_STAGE_COMPLETE,5000)<0)
            return world_device_error();
        rc=dotr_battle_feedback_prepare(map,&last);
    }
    if(rc) return rc;
    return pvr_wait_ready()<0 ? world_device_error() : 0;
}

static int submit_world_borders(void) {
    static _Alignas(32) const pvr_vertex_t vertices[8] = {
        {.flags = PVR_CMD_VERTEX,     .x =   0, .y =   0, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX,     .x = 640, .y =   0, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX,     .x =   0, .y =  16, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX_EOL, .x = 640, .y =  16, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX,     .x =   0, .y = 464, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX,     .x = 640, .y = 464, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX,     .x =   0, .y = 480, .z = 1, .argb = 0xff000000u},
        {.flags = PVR_CMD_VERTEX_EOL, .x = 640, .y = 480, .z = 1, .argb = 0xff000000u},
    };
    return pvr_prim(&world_fade.header, sizeof(world_fade.header)) < 0 ||
           pvr_prim(vertices, sizeof(vertices)) < 0 ? world_device_error() : 0;
}

static int submit_world(const dotr_world_base_t *base,
                                     const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                     const dotr_fade_color_t *fades, size_t fade_count,
                                     unsigned blur_level, bool letterbox, pvr_render_ticket_t *ticket) {
    static const pvr_list_t lists[DOTR_WORLD_LIST_COUNT] = {
        PVR_LIST_OP_POLY, PVR_LIST_PT_POLY, PVR_LIST_TR_POLY, PVR_LIST_TR_POLY, PVR_LIST_TR_POLY
    };
    if(!tile_major_active)
        return -ENOTSUP;
    if(!spans || !ticket || fade_count > 2 || (fade_count && !fades) || blur_level > 6)
        return -EINVAL;
    /* Capture and advance the original scene, but do not send obscured
     * geometry to the TA. Keep the normal tracked display and retirement. */
    static const dotr_world_span_t empty[DOTR_WORLD_LIST_COUNT] = {0};
    if(dotr_scene_hidden(fades, fade_count)) {
        spans = empty;
        base = NULL;
        blur_level = 0;
    }
    const dotr_world_span_t prefix[DOTR_WORLD_LIST_COUNT] = {
        [DOTR_WORLD_OPAQUE] = base ? base->opaque : (dotr_world_span_t){0},
        [DOTR_WORLD_CUTOUT] = base ? base->cutout : (dotr_world_span_t){0},
    };
    pvr_ptr_t history = NULL;
    const dotr_field_history_t field = base ? base->history : (dotr_field_history_t){0};
    const size_t inset = base ? base->ui_insert_bytes : 0;
    size_t modifiers = 0;
#ifdef DOTR_BOARD_SHADOWS
    modifiers = base ? base->modifier_bytes : 0;
    if(modifiers > spans[DOTR_WORLD_OPAQUE].bytes || modifiers % 96)
        return -EINVAL;
#endif
    const size_t ui_bytes = spans[DOTR_WORLD_ORDERED_UI].bytes;
    if(inset && (((base->ui_insert_at | inset | ui_bytes) & 31u) ||
                 inset > ui_bytes || base->ui_insert_at > ui_bytes - inset))
        return -EINVAL;
    if(field.level && (field.level > 6 ||
                       (field.argb && !(field.rect[2] > field.rect[0] && field.rect[3] > field.rect[1])) ||
                       (field.offset & 31u) ||
                       field.offset > spans[DOTR_WORLD_ORDERED_FIELD].bytes))
        return -EINVAL;
    const bool previous = world_history_id && last.id == world_history_id;
    if(field.level && !previous)
        return -ESTALE;
    if((blur_level || field.level) && previous) {
        pvr_render_stage_t stage;
        if(last.to_texture || pvr_render_ticket_get_stage(&last, &stage) < 0)
            return last.to_texture ? -EPROTO : world_device_error();
        if(stage != PVR_RENDER_STAGE_DISPLAYED)
            return -EBUSY;
        history = pvr_get_front_buffer();
        if(!history || history == pvr_get_back_buffer())
            return -EIO;

        /* The existing TA reservation is shared. Leave the same overhead
         * margin as the scene and account for the two final fade quads. */
        size_t bytes = HISTORY_PACKETS * (!!field.level + !!blur_level) +
                       4096 + fade_count * 5 * sizeof(pvr_vertex_t);
        for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
            if(bytes > (size_t)world_vertex_buffer_bytes ||
               prefix[i].bytes > (size_t)world_vertex_buffer_bytes - bytes)
                return -ENOSPC;
            bytes += prefix[i].bytes;
            if(spans[i].bytes > (size_t)world_vertex_buffer_bytes - bytes)
                return -ENOSPC;
            bytes += spans[i].bytes;
        }
        pvr_txr_set_stride(W);
    }

#ifdef DOTR_DC_PVR_TRACE
    const uint64_t submission_start = timer_us_gettime64();
#endif
    pvr_scene_begin();
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        if(i >= DOTR_WORLD_ORDERED_FIELD && pvr_scene_next_pass() < 0)
            return world_device_error();
        const bool draw_fade = i == DOTR_WORLD_ORDERED_UI && fade_count;
        const bool field_history = i == DOTR_WORLD_ORDERED_FIELD && field.level;
        const bool draw_history = field_history || (i == DOTR_WORLD_ORDERED_UI && blur_level && history);
        const bool draw_borders = i == DOTR_WORLD_ORDERED_UI && letterbox;
        if(!prefix[i].bytes && !spans[i].bytes && !draw_fade && !draw_history && !draw_borders)
            continue;
        if(pvr_list_begin(lists[i]) < 0)
            return world_device_error();
        if(prefix[i].bytes) {
            if(base->run_count) {
                for(unsigned j=0;j<base->run_count;++j) {
                    const dotr_board_run_t *run=&base->runs[j];
                    if(run->bytes[i] && pvr_prim((const uint8_t *)prefix[i].packets +
                            run->offset[i], run->bytes[i]) < 0)
                        return world_device_error();
                }
            } else if(pvr_prim(prefix[i].packets, prefix[i].bytes) < 0)
                return world_device_error();
        }
        const size_t before = field_history ? field.offset :
            spans[i].bytes - (i == DOTR_WORLD_OPAQUE ? modifiers : 0);
        if(i == DOTR_WORLD_ORDERED_UI && inset) {
            /* Keep the late preview and both original UI ranges in this list. */
            const uint8_t *ui = spans[i].packets;
            const size_t at = base->ui_insert_at, end = ui_bytes - inset;
            if((at && pvr_prim(ui, at) < 0) ||
               pvr_prim(ui + end, inset) < 0 ||
               (at < end && pvr_prim(ui + at, end - at) < 0))
                return world_device_error();
        } else if(before && pvr_prim(spans[i].packets, before) < 0)
            return world_device_error();
        if(draw_history) {
            /* B545 maps 640x448 texel centers 1:1. Sample the same word
             * lanes as blur, before the field cards rather than over UI. */
            const int status = submit_world_history(history, field_history ? field.level : blur_level,
                                                    field_history ? &field : NULL, false);
            if(status < 0)
                return status;
        }
        if(before < spans[i].bytes &&
           pvr_prim((const uint8_t *)spans[i].packets + before, spans[i].bytes - before) < 0)
            return world_device_error();
        if(draw_fade) {
            for(size_t f = 0; f < fade_count; ++f) {
                const dotr_fade_color_t *color = &fades[f];
                if(!color->opacity)
                    continue;
                const uint32_t alpha = (color->opacity * 255u + 64u) >> 7;
                const uint32_t argb = alpha << 24 | (uint32_t)color->red << 16 |
                                      (uint32_t)color->green << 8 | color->blue;
                if(dotr_submit_screen_quad(&world_fade, argb) < 0)
                    return world_device_error();
            }
        }
        if(draw_borders) {
            const int status = submit_world_borders();
            if(status < 0)
                return status;
        }
        if(pvr_list_finish() < 0)
            return world_device_error();
#ifdef DOTR_BOARD_SHADOWS
        if(i == DOTR_WORLD_OPAQUE && modifiers &&
           (pvr_list_begin(PVR_LIST_OP_MOD) < 0 ||
            pvr_prim((const uint8_t *)spans[i].packets + before, modifiers) < 0 ||
            pvr_list_finish() < 0))
            return world_device_error();
#endif
    }
    if(pvr_scene_finish_tracked(ticket) < 0) return world_device_error();
#ifdef DOTR_DC_PVR_TRACE
    trace_packets.id = ticket->id;
    trace_packets.scene_us = (unsigned)(timer_us_gettime64() - submission_start);
    trace_packets.prefix = trace_packets.dynamic = 0;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        trace_packets.prefix += prefix[i].bytes;
        trace_packets.dynamic += spans[i].bytes;
    }
#endif
    return 0;
}

int dotr_native_world_submit_base(const dotr_world_base_t *base,
                                  const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                  const dotr_fade_color_t *fades, size_t fade_count,
                                  unsigned blur_level, pvr_render_ticket_t *ticket) {
    return submit_world(base, spans, fades, fade_count, blur_level, false, ticket);
}

int dotr_native_world_submit_letterboxed(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                         const dotr_fade_color_t *fades, size_t fade_count,
                                         pvr_render_ticket_t *ticket) {
    return submit_world(NULL, spans, fades, fade_count, 0, true, ticket);
}

int dotr_native_world_submit_history(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                     const dotr_fade_color_t *fades, size_t fade_count,
                                     unsigned blur_level, pvr_render_ticket_t *ticket) {
    return dotr_native_world_submit_base(NULL, spans, fades, fade_count, blur_level, ticket);
}

int dotr_native_world_submit_spans(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                   const dotr_fade_color_t *fades, size_t fade_count,
                                   pvr_render_ticket_t *ticket) {
    return dotr_native_world_submit_history(spans, fades, fade_count, 0, ticket);
}

static int present_bank(unsigned bank, bool ahead) {
    if(!native_active || faulted || close_phase!=OPEN || bank>1) return reject(EINVAL);
    if(bank_kind[bank] == FRAME_RETIRED) return reject(ESTALE);
    if(waiting_bank >= 0) {
        if(pvr_render_ticket_wait(&last, PVR_RENDER_STAGE_DISPLAYED, 5000) < 0) return -1;
        int status;
        switch (bank_kind[waiting_bank]) {
            case FRAME_TITLE: status = dotr_title_room_retire(); break;
            case FRAME_LOADING: status = dotr_loading_room_retire(); break;
            case FRAME_WORLD: status = 0; break;
            default:
                if(bank_kind[waiting_bank] == FRAME_BOOT)
                    card_bank_displayed(waiting_bank);
                status = dotr_boot_card_retire();
                break;
        }
        if(status < 0) return reject(-status);
        int same = bank == (unsigned)waiting_bank;
        waiting_bank = -1;
        if(same) return 0;
    }
    if(pvr_wait_ready()<0) return -1;
    /* Invalidate before the other owner can touch the CLUT, even if it
     * fails before producing a ticket. Recording a future bank is harmless. */
    if(bank_kind[bank] != FRAME_WORLD) {
        world_palette_live = false;
        if(world_renderer && world_renderer->invalidate_palette)
            world_renderer->invalidate_palette();
    }
    if (bank_kind[bank] != FRAME_LOADING) {
        int status = dotr_loading_room_close();
        if (status < 0) return reject(-status);
        if(texture) {
            /* Loading's private RTT and sample claims have retired.
             * A movie claim may still carry its own DISPLAYED wait. */
            if(movie.opened) return reject(EBUSY);
            if(last.id && pvr_render_ticket_wait(&last,PVR_RENDER_STAGE_COMPLETE,5000)<0)
                return -1;
            pvr_mem_free(texture);
            texture=NULL;
        }
    }
    if(bank_kind[bank]==FRAME_TITLE) {
        int status=dotr_boot_card_close();
        if(status<0) return reject(-status);
        pvr_render_ticket_t ticket={0};
        status=dotr_title_room_present(&title_banks[bank],&ticket);
        if(ticket.id) last=ticket;
        if(status<0) {
            if(ticket.id && status==-ETIMEDOUT) waiting_bank=(int)bank;
            return reject(-status);
        }
        return 0;
    }
    int title_status=dotr_title_room_close();
    if(title_status<0) return reject(-title_status);
    if (bank_kind[bank] == FRAME_LOADING) {
        int status = dotr_boot_card_close();
        if (status < 0) return reject(-status);
        /* The legacy scanout writes 1024 pixels per row. Native loading
         * owns this allocation exclusively until its final reader retires. */
        if(!texture && dotr_loading_has_feedback(&loading_banks[bank])) {
            texture = pvr_mem_malloc(DOTR_LOADING_BYTES);
            if(!texture) return reject(ENOMEM);
        }
        pvr_render_ticket_t ticket = {0};
        status = dotr_loading_room_present(&loading_banks[bank], texture, &ticket);
        if (ticket.id) last = ticket;
        if (status < 0) {
            if (ticket.id && status == -ETIMEDOUT) waiting_bank = (int)bank;
            return reject(-status);
        }
        return 0;
    }
    if(bank_kind[bank] == FRAME_WORLD) {
        int status = dotr_boot_card_close();
        if(status < 0)
            return reject(-status);
        const world_frame_t *frame = &world_banks[bank];
        pvr_render_ticket_t ticket = {0};
#ifdef DOTR_DC_PVR_TRACE
        const uint64_t submit_start = timer_us_gettime64();
#endif
        status = world_renderer->submit(frame->frame, frame->fades, frame->fade_count, &ticket);
#ifdef DOTR_DC_PVR_TRACE
        world_banks[bank].submit_us = (unsigned)(timer_us_gettime64() - submit_start);
#endif
        if(ticket.id)
            last = ticket;
        if(status < 0 || !ticket.id) {
            /* Submission may have reached the TA. Keep every lease. */
            faulted = 1;
            return reject(status < 0 ? -status : EIO);
        }
        world_history_id = ticket.id;
        world_palette_live = true;
        if(ahead) {
            world_banks[bank].submitted = true;
            waiting_bank = (int)bank;
            return 0;
        }
        if(pvr_render_ticket_wait(&last, PVR_RENDER_STAGE_DISPLAYED, 5000) < 0) {
            waiting_bank = (int)bank;
            return -1;
        }
        return 0;
    }
    if(bank_kind[bank]==FRAME_BOOT &&
       (boot_banks[bank].layer.popups.count || boot_banks[bank].layer.pick)) {
        pvr_render_ticket_t ticket = {0};
        int status = dotr_boot_card_present(&boot_banks[bank], &ticket);
        if(ticket.id) last = ticket;
        if(status < 0) {
            if(ticket.id) waiting_bank = (int)bank;
            else if(dotr_boot_card_retire() < 0) faulted=1;
            return reject(-status);
        }
        card_bank_displayed(bank);
        return 0;
    }
#ifdef DOTR_DC_VMU_FILE_PICKER
    int status = dotr_boot_card_close();
    if(status < 0)
        return reject(-status);
#endif
    return draw_scanout(&solid_header,native_color[bank]);
}

/* Only the committed flip may consume the outstanding receipt. A direct
 * replay must not resubmit packets now being filled for the next frame. */
static bool ahead_pending(void) {
    return waiting_bank >= 0 && world_banks[waiting_bank].submitted;
}

int dotr_native_present(unsigned bank) {
    if(ahead_pending()) return reject(EBUSY);
    return present_bank(bank, false);
}

int dotr_native_world_submit_ahead(const void *frame) {
    if(!frame || !native_active || faulted || close_phase != OPEN)
        return -EINVAL;
    if(recording || pending_color || pending_world.frame || waiting_bank >= 0 || world_switching)
        return -EBUSY;
    if(!world_renderer || !world_renderer->retire_on_flip)
        return 0;
    /* After a normal world flip this is the only replayable bank. Never
     * infer parity from a game counter or cross a presentation owner. */
    for(unsigned bank = 0; bank < 2; ++bank) {
        if(bank_kind[bank] != FRAME_WORLD || world_banks[bank].frame != frame ||
           bank_kind[bank ^ 1] != FRAME_RETIRED)
            continue;
        if(present_bank(bank, true) < 0)
            return errno ? -errno : -EIO;
        dotr_game_present_queued();
        return 1;
    }
    return 0;
}

/* On a committed flip the displayed RGB565 page is stable until the next
 * submission. Use the linear scanout aperture, not a twiddled texture
 * pointer or the old emulated 64x64 pages. */
static uint16_t *shown_page(void) {
    pvr_render_stage_t stage;
    if(!native_active || movie.opened || faulted || !last.id || last.to_texture ||
       waiting_bank >= 0 || pvr_render_ticket_get_stage(&last, &stage) < 0 ||
       stage != PVR_RENDER_STAGE_DISPLAYED) return NULL;
    return (uint16_t *)(uintptr_t)(PVR_RAM_BASE + (PVR_GET(PVR_FB_ADDR) & (PVR_RAM_SIZE - 1)));
}

int dotr_native_copy_shown_frame(unsigned short *dst) {
    const uint16_t *src = shown_page();
    if(!src || !dst) return 0;
    src += HISTORY_TOP * W;
    /* The host BMP writer expects red in the low five bits. */
    for(unsigned i = 0; i < W * H; ++i) {
        unsigned c = src[i];
        dst[i] = (c >> 11) | ((c >> 1) & 0x3e0) | ((c & 31) << 10);
    }
    return 1;
}

enum { DEBUG_COLS = 30, DEBUG_WIDTH = DEBUG_COLS * BFONT_THIN_WIDTH,
       DEBUG_HEIGHT = 4 * BFONT_HEIGHT };
static uint16_t *debug_pixels, *debug_backup;

int dotr_debug_panel(int mode, int frame, int step, int row, int value) {
    if(!debug_backup) {
        uint16_t *front = shown_page();
        if(!front) return 0;
        debug_backup = malloc(DEBUG_WIDTH * DEBUG_HEIGHT * sizeof(uint16_t));
        if(!debug_backup) return 0;
        debug_pixels = front + 48 * W + 48;
        for(int y = 0; y < DEBUG_HEIGHT; ++y)
            memcpy(debug_backup + y * DEBUG_WIDTH, debug_pixels + y * W, DEBUG_WIDTH * 2);
    }
    char lines[4][DEBUG_COLS + 1];
    snprintf(lines[0], sizeof(lines[0]), " DEBUG  mode:%d  frame:%d", mode, frame);
    snprintf(lines[1], sizeof(lines[1]), " Step:%d   VRAM free:%uK", step, (unsigned)pvr_mem_available()/1024);
    static const char *const labels[] = {"BGM", "System SE", "Leader powers", "Hand rules", "Conceal cards"};
    static const char *const sides[] = {"off", "P1", "P2", "both"};
    if(row < 2)
        snprintf(lines[2], sizeof(lines[2]), " %d/5 %s  < %04d >", row+1, labels[row], value);
    else
        snprintf(lines[2], sizeof(lines[2]), " %d/5 %s < %s >", row+1, labels[row],
                 row == 4 ? (value ? "on" : "off") : sides[value & 3]);
    snprintf(lines[3], sizeof(lines[3]), "%s", row < 2 ?
             " A:play Y:stop X:step B:back" : " <>:edit  X:step  B:back");
    for(int i = 0; i < 4; ++i) {
        const size_t n = strlen(lines[i]);
        memset(lines[i] + n, ' ', DEBUG_COLS - n);
        lines[i][DEBUG_COLS] = 0;
        bfont_draw_str_ex(debug_pixels + i * BFONT_HEIGHT * W, W,
                          i == 2 ? 0xffe0 : 0xffff, 0x100a, 16, true, lines[i]);
    }
    return 1;
}

void dotr_debug_panel_close(void) {
    if(!debug_backup) return;
    /* History can sample the previous display after resume. */
    for(int y = 0; y < DEBUG_HEIGHT; ++y)
        memcpy(debug_pixels + y * W, debug_backup + y * DEBUG_WIDTH, DEBUG_WIDTH * 2);
    free(debug_backup);
    debug_backup = debug_pixels = NULL;
}

int dotr_native_flip(unsigned visible_bank) {
    if((!pending_color && !recording) || visible_bank>1) return reject(EINVAL);
    if(ahead_pending() && (int)visible_bank != waiting_bank) return reject(ESTALE);
#ifdef DOTR_DC_PVR_TRACE
    const uint64_t start = timer_us_gettime64();
#endif
    if(present_bank(visible_bank, false)<0) {
        /* Allow one late DISPLAYED receipt for this submitted bank. A second
         * timeout returns to the game owner with its ticket still pending. */
        if(waiting_bank != (int)visible_bank || errno != ETIMEDOUT) return -1;
        if(present_bank(visible_bank, false)<0) return -1;
    }
#ifdef DOTR_DC_PVR_TRACE
    trace_flip(visible_bank, (unsigned)(timer_us_gettime64() - start));
#endif
    unsigned next=visible_bank^1;
    /* Only a committed game flip ends replay. The successful present (or
     * its late wait) has already observed DISPLAYED for this exact frame.
     * History samples the front buffer, not these packets or texture loans. */
    if(bank_kind[visible_bank] == FRAME_WORLD && world_renderer->retire_on_flip) {
        release_world(&world_banks[visible_bank]);
        bank_kind[visible_bank] = FRAME_RETIRED;
    }
    release_world(&world_banks[next]);
    bank_kind[next]=recording;
    if(recording != FRAME_BOOT) boot_save_active = false;
    if(recording == FRAME_WORLD) {
        world_banks[next] = pending_world;
        pending_world = (world_frame_t){0};
    }
    if (recording == FRAME_LOADING) loading_banks[next] = pending_loading;
    if(recording==FRAME_TITLE) title_banks[next]=pending_title;
    if(recording==FRAME_BOOT) boot_banks[next]=pending_boot;
    native_color[visible_bank^1]=pending_color ? pending_color : 0xff000000;
    pending_color=0;
    recording=0;
    return 0;
}

/* A display flip swaps the SOURCE game buffers first, clears the opposite
 * color/depth target using its DBuff record, then admits the frame commands.
 * Until geometry translation lands we accept only an empty list or the
 * original random-dither state list. Reject before a visible side effect. */
int dotr_display_flip(const void *db,int frame,int focus,const void *list,unsigned bytes) {
    if(native_active) return reject(ENOTSUP);
    if(!texture || faulted || close_phase!=OPEN) return reject(ENODEV);
    if(!db || !list || ((uintptr_t)list&15) || ((uintptr_t)db&7) ||
       (bytes!=16 && bytes!=80)) return reject(ENOTSUP);
    const uint64_t *v=list, *end=(const void *)((const uint8_t *)list+bytes-16);
    if(end[0]!=0x70000000 || end[1]) return reject(ENOTSUP);
    if(bytes==80 && (v[0]!=0x10000003 || v[1]!=UINT64_C(0x5100000300000000) ||
       v[2]!=UINT64_C(0x1000000000008002) || v[3]!=14 ||
       v[4]!=1 || v[5]!=0x45 || v[7]!=0x44)) return reject(ENOTSUP);
    unsigned visible=(frame&1)?70:0, draw=70-visible;
    const uint64_t *d=(const void *)((const uint8_t *)db+((frame&1)?0x28:0));
    const uint64_t *q=(const void *)((const uint8_t *)db+((frame&1)?0x150:0x60));
    if((d[2]&511)!=visible || (q[-2]&0xffff)!=0x800e || q[-1]!=14 ||
       q[0]!=(UINT64_C(0xa0a0000)|draw) || q[1]!=0x4c || q[2]!=0x0100008c || q[3]!=0x4e ||
       q[4]!=UINT64_C(0x720000006c00) || q[5]!=0x18 || q[6]!=UINT64_C(0x01bf0000027f0000) ||
       q[7]!=0x40 || q[8]!=1 || q[9]!=0x1a || q[10]!=1 || q[11]!=0x46 || q[12]!=1 || q[13]!=0x45 ||
       q[14]!=0x70000 || q[15]!=0x47 || q[16]!=0x30000 || q[17]!=0x47 || q[18]!=6 || q[19]!=0 ||
       q[21]!=1 || (uint32_t)q[22]!=0x72006c00 || q[23]!=5 || (uint32_t)q[24]!=0x8e009400 ||
       q[25]!=5 || q[22]>>32!=q[24]>>32 || q[26]!=0x70000 || q[27]!=0x47)
        return reject(ENOTSUP);
    if(dotr_display_present(W,H,visible*32,10,focus?127:255)<0) return -1;
    fill_pages(draw,70,(uint32_t)q[20]);
    /* The 24-bit Z clear is not a 16-bit color clear. Do not expose these
     * pages through the color view until they are defined as color again. */
    for(unsigned i=140;i<280;i++) pages[i].valid=0;
    depth24=(q[24]>>32)&0xffffff;
    depth_known=1;
    if(bytes==80) dimx=v[6];
    return 0;
}

int dotr_display_get_depth(unsigned *z) {
    if(native_active) return reject(ENOTSUP);
    if(!texture || !depth_known || !z) return reject(ENODATA);
    *z=depth24;
    return 0;
}

void dotr_set_scanout(int w,int h,int base,int psm,int blend) {
    if(dotr_display_present(w,h,base,psm,blend)<0) arch_panic("DotR: scanout did not complete");
}

void dotr_frame_rejected(int frame,const void *list,unsigned bytes) {
    printf("DotR frame %d rejected: %u bytes, first tag %08lx, errno %d\n",
           frame,bytes,(unsigned long)*(const uint32_t *)list,errno);
    arch_panic("DotR: unhandled frame; packet arena retained");
    __builtin_unreachable();
}

int dotr_display_close(void) {
    if(faulted) return reject(EBUSY);
    if(close_phase==OPEN) {
        if(!native_active && !texture) return 0;
        close_phase=CLOSE_BOOT;
    }
    if(close_phase==CLOSE_BOOT) {
        int rc=dotr_boot_card_close();
        if(rc<0) return reject(-rc);
        close_phase=CLOSE_TITLE;
    }
    if(close_phase==CLOSE_TITLE) {
        int rc=dotr_title_room_close();
        if(rc<0) return reject(-rc);
        close_phase=CLOSE_LOADING;
    }
    if(close_phase==CLOSE_LOADING) {
        int rc=dotr_loading_room_close();
        if(rc<0) return reject(-rc);
        rc=dotr_loading_atlas_close();
        if(rc<0) return reject(-rc);
        close_phase=CLOSE_WORLD;
    }
    if(close_phase==CLOSE_WORLD) {
        if(waiting_bank >= 0 && bank_kind[waiting_bank] == FRAME_WORLD) {
            pvr_render_stage_t stage;
            if(pvr_render_ticket_get_stage(&last, &stage) < 0)
                return -1;
            if(stage < PVR_RENDER_STAGE_COMPLETE)
                return reject(EAGAIN);
        }
        release_world(&pending_world);
        release_world(&world_banks[0]);
        release_world(&world_banks[1]);
        close_phase=CLOSE_WORLD_OWNER;
    }
    if(close_phase==CLOSE_WORLD_OWNER) {
        if(world_close_error) return reject(world_close_error);
        if(world_renderer && world_renderer->close) {
            const int status = world_renderer->close();
            if(status == -EAGAIN) return reject(EAGAIN);
            if(status != 0) {
                world_close_error = status < 0 ? -status : EIO;
                return reject(world_close_error);
            }
        }
        close_phase=CLOSE_PVR;
    }
#ifdef DOTR_DC_PVR_TRACE
    trace_dump();
#endif
    /* The accepted SDK rejects a flush borrow before changing PVR state.
     * Successful shutdown invalidates the VRAM pool, including scanout. */
    if(pvr_shutdown()<0) {
        if(errno==EBUSY) return reject(EAGAIN);
        return -1;
    }
    texture=NULL;
    native_active=0;
    tile_major_active=false;
    close_phase=OPEN;
    return 0;
}

int dotr_display_close_status(void) {
    if(dotr_display_close()==0) return 1;
    if(errno==EAGAIN) return 0;
    return errno ? -errno : -EIO;
}
