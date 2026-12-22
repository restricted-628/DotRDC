/* Copyright (C) 2026 Joseph Black */
#include <kos.h>
#include <kos/fiber.h>
#include <kosdec/sfd_mpeg.h>
#include <kosdec/sfd_audio_stream.h>
#include <kosdec/sfd_system.h>
#ifdef DOTR_SFD_CHECKED_PULL
#include <kos/fiber_service.h>
#include <stdatomic.h>
#include "mpeg_internal.h"
#endif
#include <malloc.h>
#include <errno.h>
#include <string.h>
#include "dreamcast/media_executor.h"
#include "dreamcast/movie_workers.h"

/* Only the two decode leaves leave the game thread. Park the serialized
 * libSFD caller, including its out-arguments, until the worker publishes
 * a receipt. No disc, sound device or PVR call is moved to this executor. */
static struct dotr_media_executor *executor;
static struct {
    kfiber_t *owner, *turn;
    void *stack;
    uint32_t generation[DOTR_MEDIA_SERVICES];
    struct kosdec_sfd_system *fields;
    struct kosdec_sfd_playback *playback;
    struct kosdec_sfd_mpeg_stream *video;
    struct kosdec_sfd_mpeg_frame *frame;
    struct kosdec_sfd_audio_stream *audio;
#ifdef DOTR_SFD_CHECKED_PULL
    const struct sfd_checkpoint *checkpoint;
#endif
    enum dotr_media_service pending;
    bool waiting, complete;
    int receipt, service_error;
} movie;

typedef enum kosdec_sfd_mpeg_stream_result video_fn(struct kosdec_sfd_mpeg_stream *,
                                                    struct kosdec_sfd_mpeg_frame *);
typedef int audio_fn(struct kosdec_sfd_audio_stream *);
#ifdef DOTR_SFD_CHECKED_PULL
extern __typeof__(sfd_mpeg_pull_checked) __real_sfd_mpeg_pull_checked;
/* A hint only. The executor still owns publication and retirement. */
static atomic_bool adx_requested;
static void yield_to_audio(void *self) {
    if(atomic_load_explicit(&adx_requested, memory_order_relaxed)) {
        int saved = errno;
        if(fiber_service_yield(self) < 0)
            arch_panic("DotR: movie service stopped during decode");
        errno = saved;
    }
}
#else
extern video_fn __real_kosdec_sfd_mpeg_stream_pull;
#endif
extern audio_fn __real_kosdec_sfd_audio_stream_decode;

static int video_slice(fiber_service_t *self, void *unused) {
    (void)self; (void)unused;
#ifdef DOTR_SFD_CHECKED_PULL
    /* The checkpoint can touch the sound device. Never run it here. */
    const struct sfd_checkpoint yield = {yield_to_audio, self};
    return __real_sfd_mpeg_pull_checked(movie.video, movie.frame, &yield);
#else
    return __real_kosdec_sfd_mpeg_stream_pull(movie.video, movie.frame);
#endif
}
static int audio_slice(fiber_service_t *self, void *unused) {
    (void)self; (void)unused;
#ifdef DOTR_SFD_CHECKED_PULL
    atomic_store_explicit(&adx_requested, false, memory_order_relaxed);
#endif
    return __real_kosdec_sfd_audio_stream_decode(movie.audio);
}
static void transfer(kfiber_t *to) {
    int saved = errno;
    if(fiber_switch(to) < 0)
        arch_panic("DotR: unsafe movie fiber switch");
    errno = saved;
}
static int submit(enum dotr_media_service slot, int failure) {
    movie.pending = slot;
    if(dotr_media_request(executor, slot, movie.generation[slot]) < 0)
        return failure;
    movie.waiting = true;
    transfer(movie.owner);
    return movie.receipt;
}
#ifdef DOTR_SFD_CHECKED_PULL
enum kosdec_sfd_mpeg_stream_result __wrap_sfd_mpeg_pull_checked(struct kosdec_sfd_mpeg_stream *v,
        struct kosdec_sfd_mpeg_frame *f, const struct sfd_checkpoint *checkpoint) {
    if(!movie.turn || fiber_current() != movie.turn)
        return __real_sfd_mpeg_pull_checked(v, f, checkpoint);
    movie.video = v;
    movie.frame = f;
    movie.checkpoint = checkpoint;
    int result = submit(DOTR_MEDIA_SFD, KOSDEC_SFD_MPEG_STREAM_INVALID);
    /* Resume the serialized player on pending video polls. libSFD owns
     * the refill deadline; its callback can itself suspend for ADX.
     * Restore the video wait before returning to the outer pump. */
    while(movie.waiting) {
        checkpoint->run(checkpoint->context);
        movie.pending = DOTR_MEDIA_SFD;
        movie.waiting = true;
        transfer(movie.owner);
        result = movie.receipt;
    }
    movie.checkpoint = NULL;
    return result;
}
#else
enum kosdec_sfd_mpeg_stream_result __wrap_kosdec_sfd_mpeg_stream_pull(struct kosdec_sfd_mpeg_stream *v,
                                                struct kosdec_sfd_mpeg_frame *f) {
    if(!movie.turn || fiber_current() != movie.turn)
        return __real_kosdec_sfd_mpeg_stream_pull(v, f);
    movie.video = v;
    movie.frame = f;
    return submit(DOTR_MEDIA_SFD, KOSDEC_SFD_MPEG_STREAM_INVALID);
}
#endif
int __wrap_kosdec_sfd_audio_stream_decode(struct kosdec_sfd_audio_stream *s) {
    if(!movie.turn || fiber_current() != movie.turn)
        return __real_kosdec_sfd_audio_stream_decode(s);
    movie.audio = s;
#ifdef DOTR_SFD_CHECKED_PULL
    atomic_store_explicit(&adx_requested, true, memory_order_relaxed);
    int result = submit(DOTR_MEDIA_ADX, EIO);
    atomic_store_explicit(&adx_requested, false, memory_order_relaxed);
    return result;
#else
    return submit(DOTR_MEDIA_ADX, EIO);
#endif
}
static void service_loop(void *unused) {
    (void)unused;
    for(;;) {
        movie.service_error = kosdec_sfd_system_service_playback(movie.fields, movie.playback);
        movie.complete = true;
        transfer(movie.owner);
    }
}
int dotr_movie_set_media_executor(struct dotr_media_executor *next) {
    if(movie.stack) { errno = EBUSY; return -1; }
    executor = next;
    return 0;
}
int dotr_movie_workers_begin(struct kosdec_sfd_system *fields,
                             struct kosdec_sfd_playback *playback, bool audio) {
    if(!executor) return ENODEV;
    if(movie.stack) return EBUSY;
    movie.owner = fiber_attach();
    if(!movie.owner) return errno ? errno : EIO;
    if(movie.owner != fiber_current()) return EBUSY;
    movie.stack = memalign(32, 32768);
    if(!movie.stack) return ENOMEM;
    movie.fields = fields;
    movie.playback = playback;
    movie.turn = fiber_create(movie.stack, 32768, service_loop, NULL);
    if(!movie.turn || dotr_media_bind(executor, DOTR_MEDIA_SFD, video_slice, NULL,
                                     &movie.generation[DOTR_MEDIA_SFD]) < 0 ||
       (audio && dotr_media_bind(executor, DOTR_MEDIA_ADX, audio_slice, NULL,
                                 &movie.generation[DOTR_MEDIA_ADX]) < 0)) {
        int error = errno ? errno : EIO;
        dotr_movie_workers_finish();
        return error;
    }
    return 0;
}
int dotr_movie_workers_service(bool *complete) {
    *complete = false;
    if(movie.waiting) {
        if(dotr_media_take(executor, movie.pending, movie.generation[movie.pending],
                           &movie.receipt) < 0) {
            if(errno != EAGAIN) return errno ? errno : EIO;
#ifdef DOTR_SFD_CHECKED_PULL
            if(movie.pending == DOTR_MEDIA_SFD && movie.checkpoint)
                transfer(movie.turn);
#endif
            return 0;
        }
        movie.waiting = false;
    }
    movie.complete = false;
    transfer(movie.turn);
    *complete = movie.complete;
    return movie.complete ? movie.service_error : 0;
}
void dotr_movie_workers_finish(void) {
    /* Skip may arrive with out-arguments still borrowed. Finish that one
     * turn, never start another, then release the two generations. */
    uint64_t start = timer_ms_gettime64();
    while(movie.waiting) {
        bool done;
        if(dotr_movie_workers_service(&done) && !done)
            arch_panic("DotR: lost movie worker receipt");
        if(movie.waiting && timer_ms_gettime64() - start >= 2000)
            arch_panic("DotR: movie turn did not retire");
        if(movie.waiting) thd_pass();
    }
    for(unsigned i = 0; i < DOTR_MEDIA_SERVICES; ++i) {
        uint32_t g = movie.generation[i];
        if(!g) continue;
        if(dotr_media_cancel(executor, i, g) < 0)
            arch_panic("DotR: movie worker cancellation failed");
        int idle;
        while((idle = dotr_media_idle(executor, i, g)) == 0) {
            if(timer_ms_gettime64() - start >= 2000)
                arch_panic("DotR: movie worker still owns source");
            thd_pass();
        }
        if(idle < 0) arch_panic("DotR: lost movie worker generation");
    }
    if(movie.turn && fiber_destroy(movie.turn) < 0)
        arch_panic("DotR: movie caller is not parked");
    free(movie.stack);
    memset(&movie, 0, sizeof(movie));
}
