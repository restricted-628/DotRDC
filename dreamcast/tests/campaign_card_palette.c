/* Exercise the real display bank switch and palette writers. Only the
 * presentation endpoints and device are controlled; no disc art required. */
#ifdef DOTR_DC_PVR_TRACE
#include <arch/timer.h>
static uint64_t trace_clock;
static unsigned trace_logs;
#define timer_us_gettime64() (trace_clock += 100)
static void trace_log(const char *format, ...) { (void)format; ++trace_logs; }
#define DOTR_TRACE_LOG trace_log
#endif
#include "../platform/kos_display.c"
#include "../graphics/campaign_stone_textures.c"
#include "card_text.h"

volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)

#ifdef DOTR_DC_PVR_TRACE
static unsigned pressure_reads;
static int vblank;
int pvr_get_vbl_count(void) { return vblank; }
static bool mismatched;
int pvr_get_stats(pvr_stats_t *stat) {
    *stat = (pvr_stats_t){.reg_last_time = 11000, .rnd_last_time = 23000,
                          .vtx_buffer_used = 2048, .opb_overflow_used = 128};
    return 0;
}
int pvr_get_pipeline_status(pvr_pipeline_status_t *s) {
    *s = (pvr_pipeline_status_t){.registered_render_id = last.id + mismatched,
        .completed_render_id = last.id, .displayed_render_id = last.id};
    s->faults.mask = 4;
    return 0;
}
int pvr_mem_get_pressure(pvr_mem_pressure_t *p) {
    if(++pressure_reads > 1) { errno = EBUSY; return -1; }
    *p = (pvr_mem_pressure_t){.available = 4000, .largest_payload = 2000};
    return 0;
}
#endif

static stone_state_t stones;
static dotr_campaign_stone_textures_t owner = { &stones };
static dotr_card_text_scene_t modal;
static uint32_t clut[256], font[16];
static unsigned writes, serial, submissions, displayed, last_displayed;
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
    if(stage == PVR_RENDER_STAGE_DISPLAYED) {
        last_displayed = t->id;
#ifdef DOTR_DC_PVR_TRACE
        vblank += 2;
        display_edge(PVR_EVENT_DISPLAY, t->id & 1u, NULL);
#endif
    }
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

static unsigned releases, queued;
void dotr_game_present_queued(void) { ++queued; }
static int frames[DOTR_FLIP_WORLD_BANKS];
static unsigned steps, pumps, yields, captures;
int32_t SzFile_DoRequestS(void) { return ++pumps == 1; }
void thd_pass(void) { ++yields; }
static bool accepts_mode(int mode) { return mode == 1; }
static int delayed_prepare(int mode) {
    CHECK(mode == 1);
#ifdef DOTR_DC_PVR_TRACE
    if(steps == 3) {
        dotr_trace_world_phase("actor-motion", 0);
        return -ENODATA;
    }
#endif
    return ++steps < 3 ? -EAGAIN : 0;
}
static int delayed_capture(int mode, const void **out) {
    CHECK(mode == 1 && steps == 3);
    ++captures;
    *out = frames;
    return 0;
}
static void test_resume(void) {
    static const dotr_native_world_renderer_t delayed = {
        .accepts = accepts_mode, .prepare = delayed_prepare, .capture = delayed_capture,
    };
    world_renderer = &delayed;
    CHECK(dotr_native_world_record(1) == 1 && steps == 1 && !recording && !captures);
    CHECK(dotr_native_world_record(1) == 1 && steps == 2 && !pending_world.frame);
    CHECK(!dotr_native_world_record(1) && captures == 1 && recording == FRAME_WORLD);
    CHECK(pumps == 2 && yields == 1 && pending_world.frame == frames);
#ifdef DOTR_DC_PVR_TRACE
    CHECK(pending_world.retries == 2 && pending_world.prepare_us);
#endif
    pending_world = (world_frame_t){0};
    recording = 0;
#ifdef DOTR_DC_PVR_TRACE
    CHECK(dotr_native_world_record(1) == -1 && errno == ENODATA && !recording);
    CHECK(trace_logs == 1 && !strcmp(trace_phase,"actor-motion") && !display_trace.count);
    trace_logs = pressure_reads = 0;
    /* The owner clock wraps at 32 bits. Requests can span a trace window. */
    trace_clock = UINT32_MAX - 150;
    dotr_trace_file_submit(4096);
    dotr_trace_file_retire(1);
    dotr_trace_file_submit(2048);
    dotr_trace_file_retire(-1);
    dotr_trace_card_cache(3,5,1);
    dotr_trace_card_cache(3,6,0);
    CHECK(display_trace.files==2 && display_trace.file_bytes==6144);
    CHECK(display_trace.file_us==100 && display_trace.gap_us==100 && display_trace.file_errors==1);
    CHECK(display_trace.hand_id==3 && display_trace.field_id==6 && display_trace.picture_waits==1);
    display_trace=(display_trace_t){0};
    have_end=false;
#endif
}
static void release(const void *frame) {
    CHECK(frame == &frames[releases & 1]);
    CHECK(last_displayed == last.id && last.id == world_history_id);
    ++releases;
}

static void test_flip_retirement(void) {
    static const dotr_native_world_renderer_t single = {
        .submit = draw, .release = release, .retire_on_flip = true,
    };
    world_renderer = &single;
    world_banks[0].frame = &frames[0];
    bank_kind[0] = FRAME_WORLD;
    bank_kind[1] = FRAME_EMPTY;
    CHECK(!dotr_native_present(0) && !dotr_native_present(0) && !releases);
    CHECK(!dotr_native_world_submit_ahead(&frames[0]) && !queued);
    for(unsigned i = 0; i < 32; ++i) {
        const unsigned bank = i & 1, next = bank ^ 1;
        const unsigned start = submissions;
        const bool overlap = i >= 8 && i < 28;
        if(overlap) {
            CHECK(!dotr_native_world_submit_ahead(&frames[next]));
            CHECK(dotr_native_world_submit_ahead(&frames[bank]) == 1);
            CHECK(submissions == start+1 && queued == i-7 && releases == i);
            CHECK(waiting_bank == (int)bank && last_displayed != last.id);
            CHECK(dotr_native_world_submit_ahead(&frames[bank]) == -EBUSY);
            CHECK(dotr_native_present(bank) < 0 && errno == EBUSY);
        }
        recording = FRAME_WORLD;
        pending_world.frame = &frames[next];
        if(overlap)
            CHECK(dotr_native_flip(next) < 0 && errno == ESTALE && releases == i);
        if(i == 2 || i == 12) {
            timeout = true;
            CHECK(dotr_native_flip(bank) < 0 && errno == ETIMEDOUT);
            CHECK(waiting_bank == (int)bank && releases == i);
            CHECK(world_banks[bank].frame == &frames[bank] && pending_world.frame == &frames[next]);
            timeout = false;
        }
        CHECK(!dotr_native_flip(bank) && waiting_bank < 0);
        CHECK(submissions == start + 1 && releases == i + 1);
        CHECK(!world_banks[bank].frame && !pending_world.frame && world_banks[next].frame == &frames[next]);
        CHECK(dotr_native_present(bank) < 0 && errno == ESTALE);
        CHECK(world_palette_live && world_history_id == last.id);
    }
    CHECK(queued == 20);
#ifdef DOTR_DC_PVR_TRACE
    CHECK(display_trace.count == 32 && display_trace.matched == 32);
    CHECK(display_trace.max_gap==2 && display_trace.gaps[1]>=31);
    CHECK(display_trace.vbl==(uint32_t)vblank && display_trace.buffer==(last.id&1u));
    CHECK(display_trace.ahead == 20 && display_trace.flip == 300 && display_trace.submit == 100);
    CHECK(display_trace.reg == 11 && display_trace.render == 23);
    CHECK(display_trace.vertex == 2048 && display_trace.overflow == 128);
    CHECK(display_trace.faults == 4 && display_trace.pressure_ok && pressure_reads == 1);
    CHECK(display_trace.available == 4000 && display_trace.largest == 2000);
    CHECK(!trace_logs);
    mismatched = true;
    world_banks[0].mode = 11;
    world_banks[0].prepare_us = 120;
    world_banks[0].capture_us = 40;
    world_banks[0].retries = 3;
    _Alignas(32) unsigned char src[32] = {7}, dst[32] = {0};
    dotr_trace_replay_copy(dst, src, 0);
    dotr_trace_replay_copy(dst, src, sizeof(src));
    CHECK(dst[0] == 7 && replay_bytes == 32 && replay_us == 100);
    world_banks[0].replay_us = replay_us;
    world_banks[0].replay_bytes = replay_bytes;
    trace_packets.id = last.id + 1;
    trace_packets.scene_us = 83;
    errno = ESTALE;
    trace_flip(0, 5);
    CHECK(errno == ESTALE && !trace_logs && trace_count == 1 && pressure_reads == 2);
    CHECK(!display_trace.pressure_ok && !display_trace.available && !display_trace.largest);
    CHECK(display_trace.mode == 11 && !display_trace.matched && !display_trace.render);
    CHECK(display_trace.prepare == 120 && display_trace.capture == 40 && display_trace.retries == 3);
    CHECK(display_trace.replay_us == 100 && display_trace.replay_bytes == 32 && !display_trace.scene_us);
    trace_packets.id = last.id;
    CHECK(owner_us[0] == 160 && trace_rows[0].flip50 == 100 && trace_rows[0].flip95 == 300);
    for(unsigned i = 59; i; --i) trace_flip(0, i + 5);
    CHECK(trace_rows[1].flip50 == 34 && trace_rows[1].flip95 == 61);
    CHECK(trace_rows[1].scene_us == 83);
    CHECK(!trace_logs && trace_count == 2 && !display_trace.count && pressure_reads == 2);
    for(unsigned i = 0; i < TRACE_ROWS; ++i) {
        trace_flip(0, i);
        trace_flush();
    }
    CHECK(!trace_logs && trace_count == TRACE_ROWS && trace_rows[trace_next].flip50 == 0);
    trace_dump();
    CHECK(trace_logs == TRACE_ROWS && !trace_count && errno == ESTALE);
#endif
    /* An uncertain submission retains both the submitted and pending frames. */
    recording = FRAME_WORLD;
    pending_world.frame = &frames[1];
    stones.palette_live = false;
    fail_write = true;
    CHECK(dotr_native_flip(0) < 0 && faulted && releases == 32);
#ifdef DOTR_DC_PVR_TRACE
    CHECK(!display_trace.count && trace_logs == TRACE_ROWS);
    world_banks[0].mode = 1;
    for(unsigned i = 0; i < 179; ++i) trace_flip(0, i);
    CHECK(trace_duel_flips == 179 && trace_logs == TRACE_ROWS && trace_count == 2);
    trace_flip(0, 179);
    CHECK(trace_duel_flips == 180 && trace_logs == TRACE_ROWS + 3 && !trace_count);
    trace_flip(0, 180);
    CHECK(display_trace.count == 1 && display_trace.flip == 180);
    world_banks[0].mode = 11;
    world_banks[0].revealing = 1;
    trace_flip(0, 181);
    world_banks[0].revealing = 0;
    trace_flip(0, 182);
    CHECK(trace_count == 2 && !display_trace.revealing && display_trace.count == 1);
    trace_dump();
    CHECK(trace_duel_flips == 181 && trace_logs == TRACE_ROWS + 6 && !display_trace.count);
#endif
    CHECK(world_banks[0].frame == &frames[0] && pending_world.frame == &frames[1]);
}

__attribute__((noinline)) void palette_result(void) { __asm__ volatile(""); }
int main(void) {
    static const dotr_native_world_renderer_t renderer = {.submit = draw, .invalidate_palette = invalidate};
    native_active = 1;
    waiting_bank = -1;
    test_resume();
    world_renderer = &renderer;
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
    faulted = fail_write = false;
    test_flip_retirement();
    faulted = false;
    recording = 0;
    pending_world = (world_frame_t){0};
    CHECK(dotr_native_world_submit_ahead(&frames[0]) < 0 && faulted);
    CHECK(queued == 20 && releases == 32 && world_banks[0].frame == &frames[0]);
    palette_result();
    return failures != 0;
}
