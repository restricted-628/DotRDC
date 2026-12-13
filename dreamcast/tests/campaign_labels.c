/* Production choice reader, captions, label binder and KOS texture layout.
 * Only the medium, VRAM addresses and PVR submission are controlled. */
#include "campaign_choice_media.h"
#include <errno.h>
#include <string.h>

extern const uint8_t captions[];
extern uint8_t labels[];
static dotr_campaign_choice_media_t owner;
static unsigned allocs, frees, reads, compiled, start, dialogue;
static bool waiting, busy;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t bytes) {
    const unsigned sizes[] = {2048, 4096, 8192, 6144};
    CHECK(allocs < 4 && bytes == sizes[allocs]);
    return (pvr_ptr_t)(0xa4010000u + 0x4000u * allocs++);
}
void pvr_mem_free(pvr_ptr_t p) {
    CHECK(p && !owner.direct.request && !owner.leases[0] && !owner.leases[1] && !owner.leases[2]);
    ++frees;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t file, size_t off,
                               void *dest, size_t n, size_t cap) {
    CHECK(!r->request && reads < 4 && cap == n && off+n <= file);
    CHECK((uintptr_t)dest == 0xa4010000u + 0x4000u * reads);
    if(reads < 3) {
        CHECK(!strcmp(path, "/cd/UI/POSTDIAL.AFS") && off+n <= 32768);
    } else {
        CHECK(!strcmp(path, "/cd/UI/CAMLABEL.PVR") && !off && n == 6144 && file == n);
        if(busy) return -EBUSY;
    }
    *r = (dotr_vram_read_t){.request=dest, .bytes=n,
        .destination=(void *)(reads == 3 ? labels : captions+off)};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(r->request && !verify);
    if(waiting) return -EAGAIN;
    int status = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return status;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx, pvr_list_t list, int format, int w, int h,
                      pvr_ptr_t addr, pvr_filter_mode_t filter) {
    CHECK(list == PVR_LIST_TR_POLY && filter == PVR_FILTER_NONE);
    CHECK((unsigned)format == (PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(compiled == 5 ? 61 : 63)));
    if(compiled < 2 || compiled == 5) {
        unsigned off = compiled == 0 ? 0 : compiled == 1 ? 4096 : 5120;
        CHECK((uintptr_t)addr == (uintptr_t)owner.labels + off);
        CHECK(h == 32 && w == (compiled == 0 ? 256 : compiled == 1 ? 64 : 32));
    }
    memset(ctx, 0, sizeof(*ctx));
}
void pvr_poly_compile(pvr_poly_hdr_t *dst, const pvr_poly_cxt_t *ctx) {
    CHECK(ctx->txr.env == PVR_TXRENV_MODULATEALPHA && ctx->txr.uv_clamp == PVR_UVCLAMP_UV);
    memset(dst, 0, sizeof(*dst));
    ++compiled;
}
int pvr_set_pal_entries(uint32_t pos, const uint32_t *colors, size_t n) {
    CHECK(n == 16 && colors[0] == 0);
    if(pos == 61*16) ++start;
    else { CHECK(pos == 63*16); ++dialogue; }
    return 0;
}

__attribute__((noinline)) void label_result(void) { for(;;) {} }

int main(void) {
    uint32_t previous = 0;
    for(unsigned mode = 0; mode < 6; ++mode) {
        const dotr_campaign_choice_materials_t *view;
        uint32_t lease[4];
        reads = compiled = start = dialogue = allocs = frees = 0;
        CHECK(!dotr_campaign_choice_media_begin(&owner, mode == 1 ? 0x276a : 0x2742, 1, 63, 61));
        for(unsigned i = 0; i < 6; ++i)
            CHECK(dotr_campaign_choice_media_poll(&owner, 1) == -EAGAIN);
        busy = true;
        CHECK(dotr_campaign_choice_media_poll(&owner, 1) == -EAGAIN && allocs == 4 && reads == 3);
        busy = false;
        CHECK(dotr_campaign_choice_media_poll(&owner, 1) == -EAGAIN && reads == 4);
        waiting = true;
        CHECK(dotr_campaign_choice_media_poll(&owner, 1) == -EAGAIN && !compiled);
        CHECK(dotr_campaign_choice_media_acquire(&owner, 1, &view, lease) == -EAGAIN);
        if(mode >= 4) {
            if(mode == 5) CHECK(dotr_campaign_choice_media_poll(&owner, 2) == -ESTALE);
            CHECK(dotr_campaign_choice_media_close(&owner) == -EAGAIN && !frees && owner.direct.cancelled);
            waiting = false;
        } else if(mode >= 2) {
            waiting = false;
            unsigned bad = mode == 2 ? 5631 : 6143;
            labels[bad] ^= 1;
            CHECK(dotr_campaign_choice_media_poll(&owner, 1) == -EBADMSG && !compiled);
            labels[bad] ^= 1;
            CHECK(dotr_campaign_choice_media_acquire(&owner, 1, &view, lease) == -EBADMSG);
        } else {
            waiting = false;
            CHECK(!dotr_campaign_choice_media_poll(&owner, 1) && compiled == 6);
            CHECK(owner.speakers[0].text_width == 168 && owner.speakers[1].text_width == 48);
            for(unsigned i = 0; i < 3; ++i)
                CHECK(!dotr_campaign_choice_media_acquire(&owner, 1, &view, lease+i) && lease[i] > previous);
            CHECK(dotr_campaign_choice_media_acquire(&owner, 1, &view, lease+3) == -EBUSY);
            CHECK(!dotr_campaign_choice_media_activate(&owner, lease[0], false) && !start && dialogue == 1);
            CHECK(!dotr_campaign_choice_media_activate(&owner, lease[1], true) && start == 1);
            CHECK(!dotr_campaign_choice_media_activate(&owner, lease[1], true) && start == 1);
            owner.start_active = false;
            CHECK(!dotr_campaign_choice_media_activate(&owner, lease[2], true) && start == 2);
            for(unsigned i = 0; i < 3; ++i) {
                CHECK(dotr_campaign_choice_media_close(&owner) == -EBUSY && !frees);
                CHECK(!dotr_campaign_choice_media_release(&owner, lease[i]));
            }
            previous = lease[2];
            CHECK(dotr_campaign_choice_media_activate(&owner, previous, false) == -ESTALE);
        }
        CHECK(!dotr_campaign_choice_media_close(&owner) && frees == 4);
    }
    label_result();
}
