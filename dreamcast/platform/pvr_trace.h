/* Private to kos_display.c. Separate unpresented errors from flip timings. */
#ifndef DOTR_TRACE_LOG
#define DOTR_TRACE_LOG printf
#endif

enum { TRACE_WINDOW = 60, TRACE_ROWS = 96 };
/* Record physical presentation, not when the CPU noticed DISPLAYED.
 * The IRQ writes only a small ticket-indexed ring. Copy under an IRQ mask. */
#include <arch/irq.h>
typedef struct {
    pvr_render_id_t id;
    uint32_t vbl, gap, buffer;
} display_edge_t;
static volatile display_edge_t display_edges[16];
static uint32_t prior_vbl;
static bool prior_display;

static void display_edge(pvr_event_t event, uint32_t detail, void *context) {
    (void)event;
    (void)context;
    pvr_pipeline_status_t state;
    if(pvr_get_pipeline_status(&state)<0) return;
    uint32_t now=pvr_get_vbl_count();
    display_edges[state.displayed_render_id & 15] = (display_edge_t){
        state.displayed_render_id,now,prior_display ? now-prior_vbl : 0,detail
    };
    prior_display=true;
    prior_vbl=now;
}

static unsigned trace_duel_flips;
static const char *trace_phase;
static unsigned trace_revealing;

void dotr_trace_world_phase(const char *phase, int revealing) {
    trace_phase = phase;
    trace_revealing = revealing;
}

static void trace_failure(int mode, int status, unsigned retries, uint64_t start) {
    pvr_mem_pressure_t pressure = {0};
    int ok = !pvr_mem_get_pressure(&pressure);
    DOTR_TRACE_LOG("DotR unpresented mode=%d stage=%s reveal=%u status=%d duel_flips=%u "
            "retries=%u us=%u vram_ok=%d free=%u largest=%u\n",
            mode, trace_phase, trace_revealing, status, trace_duel_flips, retries,
            (unsigned)(timer_us_gettime64() - start), ok,
            (unsigned)pressure.available, (unsigned)pressure.largest_payload);
}
typedef struct {
    unsigned kind, count, matched, ahead, retries, revealing;
    int mode;
    unsigned prepare, capture, flip, reg, render, vertex, overflow, faults;
    unsigned pressure_ok, available, largest;
    unsigned gaps[4], max_gap, vbl, buffer, track, shortages;
    unsigned owner50, owner95, flip50, flip95, submit, prefix, dynamic;
    unsigned replay_bytes, replay_us, scene_us;
    unsigned files, file_bytes, file_us, gap_us, file_errors;
    unsigned hand_id, field_id, picture_waits;
    uint64_t ticket;
} display_trace_t;

static display_trace_t display_trace, trace_rows[TRACE_ROWS];
static unsigned trace_count, trace_next, owner_us[TRACE_WINDOW], flip_samples[TRACE_WINDOW];
static struct { pvr_render_id_t id; unsigned prefix, dynamic, scene_us; } trace_packets;
static unsigned replay_bytes, replay_us;

void dotr_trace_replay_copy(void *dst, const void *src, size_t bytes) {
    if(!bytes) return;
    const uint64_t start = timer_us_gettime64();
    dotr_replay_copy_raw(dst, src, bytes);
    replay_us += (unsigned)(timer_us_gettime64() - start);
    replay_bytes += bytes;
}

static void trace_peak(unsigned *peak, unsigned value) {
    if(value > *peak) *peak = value;
}

/* Sorted, bounded samples; nearest-rank percentiles even for short scenes. */
/* Cumulative surface reservations per room, sampled before each media
 * step. A stationary ID distinguishes a warm retry from another upload. */
void dotr_trace_card_cache(unsigned hand_id, unsigned field_id, int pending) {
    display_trace.hand_id = hand_id;
    display_trace.field_id = field_id;
    display_trace.picture_waits += pending != 0;
}

/* Owner-observed SzFile time, not device busy time. Inter-request gaps
 * include game work and intentional inactivity; exclude other G1 clients. */
static unsigned file_start, file_end;
static bool have_end;
void dotr_trace_file_submit(unsigned bytes) {
    file_start = (unsigned)timer_us_gettime64();
    if(have_end) trace_peak(&display_trace.gap_us, file_start - file_end);
    ++display_trace.files;
    display_trace.file_bytes += bytes;
}
void dotr_trace_file_retire(int result) {
    file_end = (unsigned)timer_us_gettime64();
    have_end = true;
    trace_peak(&display_trace.file_us, file_end - file_start);
    if(result < 0) ++display_trace.file_errors;
}

static void trace_insert(unsigned *samples, unsigned count, unsigned value) {
    while(count && samples[count-1] > value) {
        samples[count] = samples[count-1];
        --count;
    }
    samples[count] = value;
}

static void trace_flush(void) {
    display_trace_t *t = &display_trace;
    if(!t->count) return;
    const unsigned median = (t->count - 1) / 2;
    const unsigned p95 = (95 * t->count - 1) / 100;
    t->owner50 = owner_us[median];
    t->owner95 = owner_us[p95];
    t->flip50 = flip_samples[median];
    t->flip95 = flip_samples[p95];
    trace_rows[trace_next] = *t;
    trace_next = (trace_next + 1) % TRACE_ROWS;
    if(trace_count < TRACE_ROWS) ++trace_count;
    display_trace = (display_trace_t){0};
}

/* Emit only at the end of the measurement, on close or on a fatal stop. */
static void trace_dump(void) {
    const int saved = errno;
    trace_flush();
    while(trace_count) {
        const display_trace_t *t = &trace_rows[(trace_next + TRACE_ROWS - trace_count) % TRACE_ROWS];
        --trace_count;
        DOTR_TRACE_LOG("DotR PVR kind=%u mode=%d flips=%u matched=%u ahead=%u retries=%u "
                   "p50/p95_us owner=%u/%u flip=%u/%u "
                   "max_us prep=%u capture=%u flip=%u submit=%u reg=%u render=%u "
                   "replay_us=%u replay_bytes=%u scene_us=%u reveal=%u "
                   "vbl=%u fb=%u gaps_1_2_3_4plus=%u/%u/%u/%u maxgap=%u bgm=%u shortages=%u "
                   "hand_id=%u field_id=%u picture_waits=%u "
                   "files=%u bytes=%u max_pending_us=%u max_gap_us=%u read_errors=%u "
                   "end_id=%08x:%08x prefix=%u dynamic=%u "
                   "max_bytes vtx=%u overflow=%u faults=%x vram_ok=%u free=%u largest=%u\n",
                   t->kind, t->mode, t->count, t->matched, t->ahead, t->retries,
                   t->owner50, t->owner95, t->flip50, t->flip95,
                   t->prepare, t->capture, t->flip, t->submit, t->reg, t->render,
                   t->replay_us, t->replay_bytes, t->scene_us, t->revealing,
                   t->vbl,t->buffer,t->gaps[0],t->gaps[1],t->gaps[2],t->gaps[3],
                   t->max_gap,t->track,t->shortages,
                   t->hand_id,t->field_id,t->picture_waits,
                   t->files,t->file_bytes,t->file_us,t->gap_us,t->file_errors,
                   (unsigned)(t->ticket >> 32), (unsigned)t->ticket, t->prefix, t->dynamic,
                   t->vertex, t->overflow, t->faults, t->pressure_ok, t->available, t->largest);
    }
    errno = saved;
}

static void trace_flip(unsigned bank, unsigned flip_us) {
    /* Keep the first-board checkpoint, then keep rolling until close or
     * failure. A late reveal must not lose the frames leading up to it. */
    const int saved = errno;
    display_trace_t *t = &display_trace;
    const unsigned kind = bank_kind[bank];
    const world_frame_t *frame = kind == FRAME_WORLD ? &world_banks[bank] : NULL;
    const int mode = frame ? frame->mode : -1;
    const unsigned revealing = frame && frame->revealing;
    if(t->kind != kind || t->mode != mode || t->revealing != revealing) trace_flush();
    if(!t->count) {
        t->kind = kind;
        t->mode = mode;
        t->revealing = revealing;
        /* Walk the allocator once per window, before releasing replay banks. */
        pvr_mem_pressure_t pressure;
        if(!pvr_mem_get_pressure(&pressure)) {
            t->pressure_ok = 1;
            t->available = pressure.available;
            t->largest = pressure.largest_payload;
        }
    }
    t->ticket = last.id;
    int mask=irq_disable();
    display_edge_t edge=display_edges[last.id & 15];
    irq_restore(mask);
    if(last.id && !last.to_texture && last.id==edge.id) {
        t->vbl=edge.vbl;
        t->buffer=edge.buffer;
        if(edge.gap) ++t->gaps[edge.gap>=4 ? 3 : edge.gap-1];
        trace_peak(&t->max_gap,edge.gap);
    }
#ifdef DOTR_DC_BGM_CHECKPOINT
    struct dotr_bgm_status bgm;
    dotr_bgm_status(&bgm);
    t->track=bgm.track;
    t->shortages=bgm.shortages;
#endif
    trace_insert(flip_samples, t->count, flip_us);
    trace_insert(owner_us, t->count, frame ? frame->prepare_us + frame->capture_us : 0);
    trace_peak(&t->flip, flip_us);
    if(frame) {
        t->ahead += frame->submitted;
        trace_peak(&t->submit, frame->submit_us);
        trace_peak(&t->replay_us, frame->replay_us);
        trace_peak(&t->replay_bytes, frame->replay_bytes);
        if(last.id && trace_packets.id == last.id) {
            trace_peak(&t->prefix, trace_packets.prefix);
            trace_peak(&t->dynamic, trace_packets.dynamic);
            trace_peak(&t->scene_us, trace_packets.scene_us);
        }
        t->retries += frame->retries;
        trace_peak(&t->prepare, frame->prepare_us);
        trace_peak(&t->capture, frame->capture_us);
    }
    /* The last registration may belong to an offscreen pass. Never wait,
     * consume a fault, or attribute unrelated device timings to this flip. */
    pvr_pipeline_status_t state;
    if(!pvr_get_pipeline_status(&state)) {
        t->faults |= state.faults.mask;
        pvr_stats_t stats;
        if(last.id && !last.to_texture && state.registered_render_id == last.id &&
           state.completed_render_id == last.id && state.displayed_render_id == last.id &&
           !pvr_get_stats(&stats)) {
            ++t->matched;
            trace_peak(&t->reg, (unsigned)(stats.reg_last_time / 1000));
            trace_peak(&t->render, (unsigned)(stats.rnd_last_time / 1000));
            trace_peak(&t->vertex, stats.vtx_buffer_used);
            trace_peak(&t->overflow, stats.opb_overflow_used);
        }
    }
    if(++t->count == TRACE_WINDOW) trace_flush();
    if(mode == 1 && ++trace_duel_flips == 3 * TRACE_WINDOW) trace_dump();
    errno = saved;
}
