/* Use the actual game clock snapshot, retained panel loader and packet writer.
 * Only the drive, surface allocator and header compiler are controlled. */
#include "campaign_narration.h"
#include "dreamcast/campaign_window.h"
#include "dreamcast/campaign_continue_prompt.h"
#include <errno.h>
#include <string.h>

/* Use the game's structure without importing its legacy libc declarations. */
typedef int8_t s8;
typedef uint8_t u8;
typedef int16_t s16;
typedef uint16_t u16;
typedef int32_t s32;
typedef uint32_t u32;
typedef float f32;
#define CAMPAIGN_WORK_ADDR dotr_campaign_work
#include "campaign.h"

_Alignas(32) u8 dotr_campaign_work[0x10000];
_Alignas(32) u8 record[332] __asm__("_campaignState");
extern const uint8_t panels[];
__asm__(".section .rodata\n.balign 32\n_panels:\n.incbin \"UI/CAMDEPT.PVR\"\n.text");
static _Alignas(32) uint8_t vram[393216], packets[160];
static dotr_campaign_narration_t owner;
static unsigned allocations, reads, releases;
static bool wait_dma, corrupt, busy_once;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)

int *__errno(void) { static int error; return &error; }
int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h, pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout, bool mip) {
    unsigned right = s == &owner.surfaces[1];
    CHECK(!s->vram && s == &owner.surfaces[right] && w == (256u << right) && h == 256);
    CHECK(fmt == PVR_TXR_SURFACE_ARGB1555 && layout == PVR_TXR_SURFACE_TWIDDLED && !mip);
    s->vram = (pvr_ptr_t)(vram + right * 131072);
    s->byte_size = s->capacity = w*h*2;
    ++allocations;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(!owner.reader.request);
    if(s->vram) ++releases;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    CHECK(s->vram);
    return PVR_TXRFMT_ARGB1555;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c, pvr_list_t list, int fmt, int w, int h,
                      pvr_ptr_t address, pvr_filter_mode_t filter) {
    CHECK(list == PVR_LIST_TR_POLY && fmt == PVR_TXRFMT_ARGB1555 && filter == PVR_FILTER_NONE);
    CHECK(h == 256 && (w == 256 || w == 512));
    CHECK(address == (pvr_ptr_t)(vram + (w == 256 ? 0 : 131072)));
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *dst, const pvr_poly_cxt_t *c) {
    CHECK(c->txr.env == PVR_TXRENV_MODULATEALPHA && c->depth.write == PVR_DEPTHWRITE_DISABLE);
    memset(dst,0,sizeof(*dst));
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t bytes, size_t at,
                               void *dest, size_t n, size_t cap) {
    CHECK(!strcmp(path,"/cd/UI/CAMDEPT.PVR") && bytes == sizeof(vram));
    CHECK((at == owner.next_read*32768 || at == (owner.next_read+1)*32768) &&
          n == 32768 && cap >= n && dest == vram+at && !r->request);
    if(busy_once) {
        busy_once=false;
        return -EBUSY;
    }
    *r = (dotr_vram_read_t){.request=(void *)(panels+at), .bytes=n, .destination=dest};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(r->request && !verify);
    if(wait_dma) return -EAGAIN;
    memcpy(r->destination,r->request,r->bytes);
    if(corrupt) ((uint8_t *)r->destination)[0] ^= 1;
    int rc = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return rc;
}

static void capture(dotr_campaign_opening_after_t *frame, int event, int zoom) {
    *(u16 *)(record+0xc2) = event;
    campaignWork.eventPictureZoom = zoom;
    campaignWork.unk5436 = 1;
    memset(frame,0,sizeof(*frame));
    dotr_campaign_departure_panels_capture(frame);
}
/* The crest and both reflected frame pieces are one texel per pixel.
   Sample the emitted UVs at pixel centres, including the last column. */
s16 trim_uv[10] __asm__("_campaignSprites");
static int save_trim(void *user, const dotr_campaign_ui_quad_t *quad) {
    *(dotr_campaign_ui_quad_t *)user = *quad;
    return 0;
}
static void trim(unsigned width, unsigned height, int u, int v, int du, int dv) {
    s16 sprite[19] = {0};
    for(unsigned i = 0; i < 4; ++i) {
        sprite[2*i] = (i & 1) ? width : 0;
        sprite[2*i+1] = ((i >> 1) ^ (dv < 0)) ? height : 0;
        trim_uv[2*i] = u + (i & 1 ? du * (int)width : 0);
        trim_uv[2*i+1] = v + (i & 2 ? height : 0);
    }
    dotr_campaign_ui_quad_t quad;
    dotr_campaign_ui_sink_t sink = {save_trim, &quad};
    CHECK(!dotr_campaign_ui_ft4(&sink, sprite, 48, 301, dv < 0));
    CHECK(quad.corners[0].x == 48 && quad.corners[0].y == 301);
    CHECK(quad.corners[3].x == 48 + (int)width && quad.corners[3].y == 301 + (int)height);
    for(int i = 0; i < (int)width; ++i) {
        int start = quad.corners[0].u, delta = quad.corners[1].u - start;
        CHECK((start + (2*i+1)*delta/(2*(int)width))/16 == u + i*du);
    }
    for(int i = 0; i < (int)height; ++i) {
        int start = quad.corners[0].v, delta = quad.corners[2].v - start;
        CHECK((start + (2*i+1)*delta/(2*(int)height))/16 == v + (dv > 0 ? i : (int)height-1-i));
    }
}
__attribute__((noinline)) void panel_result(void) { for(;;) {} }
uint16_t D_0029ABC0[19] = {2, 4};

static void prompt_clock(void) {
    dotr_duel_window_icon_t icon;
    campaignWork.talkSpeaker = 1;
    campaignWork.talkStep = 4;
    for(unsigned i = 0; i < 288; ++i) {
        CHECK(!dotr_campaign_continue_capture(&icon));
        if(i & 16)
            CHECK(!icon.width);
        else
            CHECK(icon.width == 16 && icon.x == 602 && icon.y == 412);
    }
    record[0xc2] = 0x64;
    CHECK(!dotr_campaign_continue_capture(&icon) && !icon.width && campaignWork.unk53B2 == 32);
    memset(record, 0, sizeof(record));
    memset(dotr_campaign_work, 0, sizeof(dotr_campaign_work));
}

int main(void) {
    prompt_clock();
    trim(64,23,0,0,1,1);
    trim(64,21,0,23,1,1);
    for(int dy = -1; dy <= 1; dy += 2) {
        trim(56,12,69,116,1,dy);
        trim(56,12,124,116,-1,dy);
    }
    dotr_campaign_opening_after_t frame;
    dotr_field_packet_buffer_t ui = {packets,sizeof(packets),0};
    capture(&frame,0x2724,100);
    CHECK(!frame.draw_portraits);
    capture(&frame,0x2738,0);
    CHECK(!dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) && !ui.bytes);
    capture(&frame,0x2738,10);
    CHECK(dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) == -ENODATA);
    for(unsigned i = 0; i < 5; ++i)
        CHECK(dotr_campaign_departure_panels_poll(&owner,1,false) == (i == 4 ? 0 : -EAGAIN));
    CHECK(reads == 4 && allocations == 1 && !memcmp(panels,vram,131072));
    const unsigned events[] = {0x2738,0x2739,0x2742,0x274c,0x2756,0x2757,0x2760,0x276a,0x2af8,0x2ee0};
    const pvr_vertex_t *v = (const void *)(packets+32);
    for(unsigned i = 0; i < sizeof(events)/sizeof(*events); ++i) {
        for(int zoom = 10; zoom <= 100; zoom += 10) {
            capture(&frame,events[i],zoom);
            CHECK(frame.draw_portraits && frame.portrait_zoom == zoom);
            CHECK(!dotr_campaign_departure_panels_poll(&owner,1,false));
            ui.bytes = 0;
            CHECK(!dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) && ui.bytes == 160);
            CHECK(v[0].x == -256+448*zoom/100 && v[3].x == v[0].x+256);
            CHECK(v[0].y == 116 && v[3].y == 372 && v[0].argb == 0xffffffffu);
        }
    }
    CHECK(reads == 4 && allocations == 1);
    capture(&frame,0x2760,-100);
    ui.bytes = 0;
    CHECK(dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) == -ENODATA);
    for(unsigned i = 0; i < 9; ++i)
        CHECK(dotr_campaign_departure_panels_poll(&owner,1,true) == (i == 8 ? 0 : -EAGAIN));
    CHECK(!dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) && v[0].x == 64 && v[3].x == 576);
    /* The signed pan passes through an empty midpoint in both directions. */
    for(int step = 0; step <= 40; ++step) {
        const int zoom = step <= 20 ? 100 - 10*step : -100 + 10*(step-20);
        capture(&frame,0x2760,zoom);
        ui.bytes = 0;
        CHECK(!dotr_campaign_departure_panels_poll(&owner,1,zoom < 0));
        CHECK(!dotr_campaign_departure_panels_append(&owner,1,&frame,&ui));
        if(!zoom)
            CHECK(!ui.bytes);
        else {
            CHECK(ui.bytes == sizeof(packets));
            CHECK(v[0].x == (zoom > 0 ? -256+448*zoom/100 : 640+576*zoom/100));
            CHECK(v[3].x - v[0].x == (zoom > 0 ? 256 : 512));
        }
    }
    CHECK(!dotr_campaign_departure_panels_poll(&owner,1,false) && reads == 12 && allocations == 2);
    campaignWork.unk546E = 1;
    campaignWork.unk5470 = 98;
    capture(&frame,0x2ee0,100);
    CHECK(frame.left_portrait_alpha == 3 && campaignWork.unk546E == 5);
    CHECK(!dotr_campaign_narration_close(&owner) && releases == 2);
    CHECK(dotr_campaign_departure_panels_poll(&owner,2,false) == -EAGAIN);
    wait_dma = true;
    CHECK(dotr_campaign_narration_close(&owner) == -EAGAIN && releases == 2);
    wait_dma = false;
    CHECK(!dotr_campaign_narration_close(&owner) && releases == 3);
    corrupt = true;
    CHECK(dotr_campaign_departure_panels_poll(&owner,3,false) == -EAGAIN);
    CHECK(dotr_campaign_departure_panels_poll(&owner,3,false) == -EBADMSG);
    CHECK(owner.reader.request && owner.reader.cancelled && !owner.next_read);
    wait_dma = true;
    CHECK(dotr_campaign_narration_close(&owner) == -EAGAIN && releases == 3);
    wait_dma = false;
    CHECK(!dotr_campaign_narration_close(&owner) && releases == 4);
    corrupt=false;
    reads=0;
    CHECK(dotr_campaign_departure_panels_poll(&owner,4,false) == -EAGAIN);
    busy_once=true;
    CHECK(dotr_campaign_departure_panels_poll(&owner,4,false) == -EAGAIN);
    CHECK(!owner.reader.request && owner.next_read==1 && reads==1);
    for(unsigned i=0; i<3; ++i)
        CHECK(dotr_campaign_departure_panels_poll(&owner,4,false)==-EAGAIN);
    CHECK(!dotr_campaign_departure_panels_poll(&owner,4,false) && reads==4);
    CHECK(!memcmp(panels,vram,131072));
    CHECK(!dotr_campaign_narration_close(&owner) && releases==5);
    panel_result();
    return 0;
}
