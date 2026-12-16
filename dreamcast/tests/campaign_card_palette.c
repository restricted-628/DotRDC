/* Exercise the real display bank switch and palette writers. Only the
 * presentation endpoints and device are controlled; no disc art required. */
#include "../platform/kos_display.c"
#include "../graphics/campaign_stone_textures.c"
#include "card_text.h"

volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)

static stone_state_t stones;
static dotr_campaign_stone_textures_t owner = { &stones };
static dotr_card_text_scene_t modal;
static uint32_t clut[256], font[16];
static unsigned writes, serial, submissions, displayed;
static bool card_open, block_close, fail_card, fail_write, timeout;

int pvr_set_pal_entries(uint32_t start, const uint32_t *values, size_t count) {
    CHECK(!start && (count == 16 || count == 256));
    if(start || count > 256) return -1;
    if(fail_write) { errno = EIO; return -1; }
    if(count == 256) ++writes;
    memcpy(clut, values, count * sizeof(*values));
    return 0;
}
void pvr_set_pal_format(pvr_palfmt_t format) { CHECK(format == PVR_PAL_ARGB8888); }
int pvr_wait_ready(void) { return 0; }
int pvr_render_ticket_wait(const pvr_render_ticket_t *t, pvr_render_stage_t stage, unsigned ms) {
    CHECK(t->id && ms && (stage == PVR_RENDER_STAGE_DISPLAYED || stage == PVR_RENDER_STAGE_COMPLETE));
    if(timeout) { errno = ETIMEDOUT; return -1; }
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *surface) { CHECK(!surface->vram); }

/* Other branches of dotr_native_present are deliberately unreachable. */
int dotr_title_room_close(void) { return 0; }
int dotr_loading_room_close(void) { return 0; }
int dotr_title_room_retire(void) { CHECK(0); return -EIO; }
int dotr_loading_room_retire(void) { CHECK(0); return -EIO; }
int dotr_title_room_present(const dotr_title_layer_t *layer, pvr_render_ticket_t *ticket) {
    (void)layer; (void)ticket; CHECK(0); return -EIO;
}
bool dotr_loading_has_feedback(const dotr_loading_frame_t *f) { (void)f; CHECK(0); return false; }
int dotr_loading_room_present(const dotr_loading_frame_t *frame, pvr_ptr_t dst,
                              pvr_render_ticket_t *ticket) {
    (void)frame; (void)dst; (void)ticket; CHECK(0); return -EIO;
}
void pvr_scene_begin(void) { CHECK(0); }
int pvr_scene_next_pass(void) { CHECK(0); return -1; }
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) { (void)t; CHECK(0); return -1; }
int pvr_list_begin(pvr_list_t l) { (void)l; CHECK(0); return -1; }
int pvr_list_finish(void) { CHECK(0); return -1; }
int pvr_prim(const void *p, size_t n) { (void)p; (void)n; CHECK(0); return -1; }
pvr_ptr_t pvr_mem_malloc(size_t n) { (void)n; CHECK(0); return NULL; }
void pvr_mem_free(pvr_ptr_t p) { (void)p; CHECK(0); }
void pvr_poly_compile(pvr_poly_hdr_t *d, const pvr_poly_cxt_t *s) { (void)d; (void)s; CHECK(0); }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c, pvr_list_t l, int f, int w, int h,
                      pvr_ptr_t p, pvr_filter_mode_t m) {
    (void)c; (void)l; (void)f; (void)w; (void)h; (void)p; (void)m; CHECK(0);
}

static int draw(const void *frame, const dotr_fade_color_t *fades, size_t count,
                pvr_render_ticket_t *ticket) {
    (void)frame; (void)fades; (void)count;
    CHECK(!card_open);
    int rc = dotr_campaign_stone_textures_activate(&owner, 7, dotr_native_world_palette_retained());
    if(rc) return rc;
    CHECK(!memcmp(clut, stones.palette, 174 * sizeof(*clut)));
    ++submissions;
    ticket->id = ++serial;
    return 0;
}

static unsigned invalidations, attempts;
static void invalidate(void) { ++invalidations; }

int dotr_boot_card_present(const dotr_boot_layer_t *layer, pvr_render_ticket_t *ticket) {
    ++attempts;
    CHECK(invalidations == attempts);
    CHECK(layer->layer.pick && !dotr_native_world_palette_retained());
    if(!card_open) {
        CHECK(!dotr_card_text_open(&modal, 0, font));
        card_open = true;
    }
    if(fail_card) return -EIO;
    ticket->id = ++serial;
    return timeout ? -ETIMEDOUT : 0;
}
void dotr_game_vmu_presented(unsigned sequence) { CHECK(sequence == 12); ++displayed; }
int dotr_boot_card_retire(void) { return block_close ? -EBUSY : 0; }
int dotr_boot_card_close(void) {
    if(block_close) return -EBUSY;
    if(card_open) CHECK(!dotr_card_text_close(&modal));
    card_open = false;
    return 0;
}

__attribute__((noinline)) void palette_result(void) { __asm__ volatile(""); }
int main(void) {
    static const dotr_native_world_renderer_t renderer = {.submit = draw, .invalidate_palette = invalidate};
    world_renderer = &renderer;
    native_active = 1;
    waiting_bank = -1;
    bank_kind[0] = FRAME_WORLD;
    bank_kind[1] = FRAME_BOOT;
    boot_banks[1].layer.pick = true;
    boot_banks[1].layer.progress = true;
    boot_banks[1].layer.sequence = 12;
    stones.medium = 7;
    stones.read = COUNT(reads);
    for(unsigned i = 0; i < 256; ++i) stones.palette[i] = i + 100;
    for(unsigned i = 0; i < 16; ++i) font[i] = i + 400;

    CHECK(!dotr_native_present(0) && writes == 1);
    clut[174] = 42; /* Spark range may change without changing the stone indices. */
    for(unsigned i = 0; i < 60; ++i) CHECK(!dotr_native_present(0));
    CHECK(writes == 1 && clut[174] == 42);
    CHECK(!invalidations);
    CHECK(dotr_campaign_stone_textures_activate(&owner, 8, true) == -ESTALE);
    stones.closing = true;
    CHECK(dotr_campaign_stone_textures_activate(&owner, 7, true) == -ENOENT);
    stones.closing = false;
    timeout = true;
    CHECK(dotr_native_present(1) < 0 && waiting_bank == 1 && !displayed);
    CHECK(!memcmp(clut, font, sizeof(font)));
    CHECK(!memcmp(clut + 16, stones.palette + 16, 158 * sizeof(*clut)));
    timeout = false;
    CHECK(!dotr_native_present(1) && displayed == 1);
    block_close = true;
    CHECK(dotr_native_present(0) < 0 && writes == 1 && submissions == 61);
    block_close = false;
    CHECK(!dotr_native_present(0) && writes == 2);
    CHECK(!dotr_native_present(0) && writes == 2);
    fail_card = true;
    CHECK(dotr_native_present(1) < 0 && !dotr_native_world_palette_retained());
    CHECK(!dotr_native_present(0) && writes == 3);
    fail_card = false;
    CHECK(!dotr_native_present(1) && displayed == 2);
    fail_write = true;
    CHECK(dotr_native_present(0) < 0 && faulted && !stones.palette_live);
    CHECK(writes == 3 && submissions == 64);
    palette_result();
    return failures != 0;
}
