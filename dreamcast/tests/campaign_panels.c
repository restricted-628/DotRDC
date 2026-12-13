/* Use the actual game clock snapshot, retained panel loader and packet writer.
 * Only the drive, surface allocator and header compiler are controlled. */
#include "campaign_narration.h"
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
static bool wait_dma, corrupt;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)

int *__errno(void) { static int error; return &error; }
int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h, pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout, bool mip) {
    unsigned right = s == &owner.surfaces[1];
    CHECK(!s->vram && s == &owner.surfaces[right] && w == (256u << right) && h == 256);
    CHECK(fmt == PVR_TXR_SURFACE_ARGB1555 && layout == PVR_TXR_SURFACE_TWIDDLED && !mip);
    s->vram = (pvr_ptr_t)(vram + right * 131072);
    s->capacity = w*h*2;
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
    CHECK(at == owner.next_read*32768 && n == 32768 && cap >= n && dest == vram+at);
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
__attribute__((noinline)) void panel_result(void) { for(;;) {} }
int main(void) {
    dotr_campaign_opening_after_t frame;
    dotr_field_packet_buffer_t ui = {packets,sizeof(packets),0};
    capture(&frame,0x2724,100);
    CHECK(!frame.draw_portraits);
    capture(&frame,0x2738,0);
    CHECK(!dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) && !ui.bytes);
    capture(&frame,0x2738,10);
    CHECK(dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) == -ENODATA);
    for(unsigned i = 0; i < 8; ++i)
        CHECK(dotr_campaign_departure_panels_poll(&owner,1,false) == (i == 7 ? 0 : -EAGAIN));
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
    for(unsigned i = 0; i < 16; ++i)
        CHECK(dotr_campaign_departure_panels_poll(&owner,1,true) == (i == 15 ? 0 : -EAGAIN));
    CHECK(!dotr_campaign_departure_panels_append(&owner,1,&frame,&ui) && v[0].x == 64 && v[3].x == 576);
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
    CHECK(!dotr_campaign_narration_close(&owner) && releases == 4);
    panel_result();
    return 0;
}
