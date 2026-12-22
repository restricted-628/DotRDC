/* Private to kos_display.c. Observe committed native flips only. */
#ifndef DOTR_TRACE_LOG
#define DOTR_TRACE_LOG printf
#endif

enum { TRACE_WINDOW = 60, TRACE_ROWS = 96 };
static unsigned trace_duel_flips;
typedef struct {
    unsigned kind, count, matched, ahead, retries;
    int mode;
    unsigned prepare, capture, flip, reg, render, vertex, overflow, faults;
    unsigned pressure_ok, available, largest;
    unsigned owner50, owner95, flip50, flip95, submit, prefix, dynamic;
    unsigned replay_bytes, replay_us, scene_us;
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
                   "replay_us=%u replay_bytes=%u scene_us=%u "
                   "end_id=%08x:%08x prefix=%u dynamic=%u "
                   "max_bytes vtx=%u overflow=%u faults=%x vram_ok=%u free=%u largest=%u\n",
                   t->kind, t->mode, t->count, t->matched, t->ahead, t->retries,
                   t->owner50, t->owner95, t->flip50, t->flip95,
                   t->prepare, t->capture, t->flip, t->submit, t->reg, t->render,
                   t->replay_us, t->replay_bytes, t->scene_us,
                   (unsigned)(t->ticket >> 32), (unsigned)t->ticket, t->prefix, t->dynamic,
                   t->vertex, t->overflow, t->faults, t->pressure_ok, t->available, t->largest);
    }
    errno = saved;
}

static void trace_flip(unsigned bank, unsigned flip_us) {
    /* The game loops indefinitely. End this capture after three windows
     * on the board, so emulator shutdown cannot discard the whole trace. */
    if(trace_duel_flips == 3 * TRACE_WINDOW) return;
    const int saved = errno;
    display_trace_t *t = &display_trace;
    const unsigned kind = bank_kind[bank];
    const world_frame_t *frame = kind == FRAME_WORLD ? &world_banks[bank] : NULL;
    const int mode = frame ? frame->mode : -1;
    if(t->kind != kind || t->mode != mode) trace_flush();
    if(!t->count) {
        t->kind = kind;
        t->mode = mode;
        /* Walk the allocator once per window, before releasing replay banks. */
        pvr_mem_pressure_t pressure;
        if(!pvr_mem_get_pressure(&pressure)) {
            t->pressure_ok = 1;
            t->available = pressure.available;
            t->largest = pressure.largest_payload;
        }
    }
    t->ticket = last.id;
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
