/* Scheduler and device controls, not a Dreamcast performance test. */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>
#include <kos.h>
#include <kos/fiber.h>
#include <kosdec/sfd_system.h>
#include <kosdec/sfd_audio_stream.h>
#include <kosdec/sfd_mpeg.h>
#ifdef DOTR_SFD_CHECKED_PULL
#include "mpeg_internal.h"
static int checkpoints, checked, yields;
extern __typeof__(sfd_mpeg_pull_checked) __wrap_sfd_mpeg_pull_checked;
#define __real_kosdec_sfd_mpeg_stream_pull kosdec_sfd_mpeg_stream_pull
#endif
#include "dreamcast/media_executor.h"
#include "dreamcast/movie_workers.h"

struct fiber { ucontext_t ctx; };
static struct fiber main_fiber, turn, *current = &main_fiber;
static void (*entry)(void *);
static void trampoline(void) { entry(NULL); abort(); }
kfiber_t *fiber_attach(void) { return &main_fiber; }
kfiber_t *fiber_current(void) { return current; }
kfiber_t *fiber_create(void *stack, size_t n, void (*fn)(void *), void *arg) {
    assert(!arg);
    entry = fn;
    assert(getcontext(&turn.ctx) == 0);
    turn.ctx.uc_stack.ss_sp = stack;
    turn.ctx.uc_stack.ss_size = n;
    turn.ctx.uc_link = NULL;
    makecontext(&turn.ctx, trampoline, 0);
    return &turn;
}
int fiber_switch(kfiber_t *next) {
    kfiber_t *from = current; current = next;
    return swapcontext(&from->ctx, &next->ctx);
}
int fiber_destroy(kfiber_t *f) { assert(f == &turn && current == &main_fiber); return 0; }
void arch_panic(const char *msg) { fprintf(stderr, "%s\n", msg); abort(); }
uint64_t timer_ms_gettime64(void) { static unsigned ms; return ++ms; }

struct dotr_media_executor { int id; };
static struct dotr_media_executor ex;
static struct {
    dotr_media_slice_t fn;
    void *ctx;
    uint32_t gen;
    int state, result;
} slots[2];
static int worker = -1, calls[2], turns, use_audio, audio_error;
#ifdef DOTR_SFD_CHECKED_PULL
int fiber_service_yield(fiber_service_t *self) {
    assert(!self && worker==DOTR_MEDIA_SFD && slots[1].state==2);
    ++yields;
    worker=DOTR_MEDIA_ADX;
    slots[1].result=slots[1].fn(NULL,slots[1].ctx);
    slots[1].state=3;
    worker=DOTR_MEDIA_SFD;
    return 0;
}
enum kosdec_sfd_mpeg_stream_result __real_sfd_mpeg_pull_checked(struct kosdec_sfd_mpeg_stream *s,
        struct kosdec_sfd_mpeg_frame *f, const struct sfd_checkpoint *check) {
    assert(worker==DOTR_MEDIA_SFD);
    check->run(check->context);
    check->run(check->context);
    return kosdec_sfd_mpeg_stream_pull(s,f);
}
#endif
int dotr_media_bind(struct dotr_media_executor *e, enum dotr_media_service i,
                    dotr_media_slice_t fn, void *ctx, uint32_t *gen) {
    assert(e == &ex && worker == -1);
    if(slots[i].state) { errno=EBUSY; return -1; }
    slots[i].fn=fn; slots[i].ctx=ctx; *gen=++slots[i].gen; slots[i].state=1; return 0;
}
int dotr_media_request(struct dotr_media_executor *e, enum dotr_media_service i, uint32_t gen) {
    assert(e == &ex && slots[i].state==1 && slots[i].gen==gen);
    slots[i].state=2; return 0;
}
void thd_pass(void) {
    for(int i=0;i<2;++i) if(slots[i].state==2) {
        worker=i; slots[i].result=slots[i].fn(NULL,slots[i].ctx); worker=-1; slots[i].state=3;
    }
}
int dotr_media_take(struct dotr_media_executor *e, enum dotr_media_service i, uint32_t gen, int *res) {
    assert(e==&ex && gen==slots[i].gen);
    if(slots[i].state!=3) { errno=EAGAIN; return -1; }
    *res=slots[i].result; slots[i].state=1; return 0;
}
int dotr_media_cancel(struct dotr_media_executor *e, enum dotr_media_service i, uint32_t gen) {
    assert(e==&ex && gen==slots[i].gen && slots[i].state==1);
    slots[i].state=0; return 0;
}
int dotr_media_idle(struct dotr_media_executor *e, enum dotr_media_service i, uint32_t gen) {
    assert(e==&ex && gen==slots[i].gen); return !slots[i].state;
}
enum kosdec_sfd_mpeg_stream_result __wrap_kosdec_sfd_mpeg_stream_pull(struct kosdec_sfd_mpeg_stream *, struct kosdec_sfd_mpeg_frame *);
int __wrap_kosdec_sfd_audio_stream_decode(struct kosdec_sfd_audio_stream *);
enum kosdec_sfd_mpeg_stream_result __real_kosdec_sfd_mpeg_stream_pull(struct kosdec_sfd_mpeg_stream *s, struct kosdec_sfd_mpeg_frame *f) {
    assert(!s && worker==DOTR_MEDIA_SFD); f->id=++calls[0]; return FRAME;
}
int __real_kosdec_sfd_audio_stream_decode(struct kosdec_sfd_audio_stream *s) {
    assert(!s && worker==DOTR_MEDIA_ADX); ++calls[1]; return audio_error;
}
#ifdef DOTR_SFD_CHECKED_PULL
static void refill(void *arg) {
    assert(current == &turn && worker == -1 && arg == &turns);
    if(++checkpoints == 1) return; /* timer not due */
    assert(__wrap_kosdec_sfd_audio_stream_decode(NULL) == audio_error);
    assert(current == &turn && worker == -1);
}
#endif
int kosdec_sfd_system_service_playback(struct kosdec_sfd_system *s, struct kosdec_sfd_playback *p) {
    assert(!p && !s && current==&turn);
    ++turns;
    struct kosdec_sfd_mpeg_frame f={0};
#ifdef DOTR_SFD_CHECKED_PULL
    const struct sfd_checkpoint watch = {refill, &turns};
    assert(__wrap_sfd_mpeg_pull_checked(NULL,&f,checked ? &watch : NULL)==FRAME && f.id==calls[0]);
    if(checked) return audio_error;
#else
    assert(__wrap_kosdec_sfd_mpeg_stream_pull(NULL,&f)==FRAME && f.id==calls[0]);
#endif
    return use_audio ? __wrap_kosdec_sfd_audio_stream_decode(NULL) : 0;
}
static int cue(fiber_service_t *self, void *ctx) {
    (void)self; assert(worker==DOTR_MEDIA_ADX); return *(int *)ctx;
}
int main(void) {
    bool done;
    assert(dotr_movie_workers_begin(NULL,NULL,true)==ENODEV);
    assert(!dotr_movie_set_media_executor(&ex));
    use_audio=1;
    assert(!dotr_movie_workers_begin(NULL,NULL,true));
    assert(dotr_movie_set_media_executor(NULL)<0 && errno==EBUSY);
    assert(!dotr_movie_workers_service(&done) && !done && !calls[0]);
    assert(!dotr_movie_workers_service(&done) && !done && !calls[0]);
    thd_pass();
    assert(!dotr_movie_workers_service(&done) && !done && !calls[1]);
    dotr_movie_workers_finish(); /* Start-skip with pending audio. */
    assert(turns==1 && calls[0]==1 && calls[1]==1 && !slots[0].state && !slots[1].state);
    uint32_t g; int id=2, result=0;
    assert(!dotr_media_bind(&ex,DOTR_MEDIA_ADX,cue,&id,&g) && g==2);
    assert(dotr_movie_workers_begin(NULL,NULL,true)==EBUSY && !slots[0].state && slots[1].state==1);
    assert(!dotr_media_request(&ex,DOTR_MEDIA_ADX,g)); thd_pass();
    assert(!dotr_media_take(&ex,DOTR_MEDIA_ADX,g,&result) && result==2);
    assert(!dotr_media_cancel(&ex,DOTR_MEDIA_ADX,g));
    for(int i=0;i<2;++i) {
        use_audio=i; audio_error=i?EIO:0;
        assert(!dotr_movie_workers_begin(NULL,NULL,use_audio));
        do { result=dotr_movie_workers_service(&done); if(!done) thd_pass(); } while(!done);
        assert(result==audio_error); dotr_movie_workers_finish();
    }
#ifdef DOTR_SFD_CHECKED_PULL
    checked=1;
    for(int skip=0;skip<=1;skip++) {
        int video=calls[0], audio=calls[1];
        checkpoints=0;
        audio_error=skip ? 0 : EIO;
        assert(!dotr_movie_workers_begin(NULL,NULL,true));
        for(int i=0;i<3;i++) assert(!dotr_movie_workers_service(&done) && !done);
        assert(checkpoints==2 && slots[0].state==2 && slots[1].state==2);
        if(!skip) {
            thd_pass();
            assert(!dotr_movie_workers_service(&done) && !done);
            assert(dotr_movie_workers_service(&done)==EIO && done);
        }
        dotr_movie_workers_finish();
        assert(calls[0]==video+1 && calls[1]==audio+1 && !slots[0].state && !slots[1].state);
    }
    assert(yields==2);
    puts("PASS checked SFD polling, sibling ADX yield, separate receipts and simultaneous skip");
#endif
    assert(!dotr_movie_set_media_executor(NULL));
    puts("PASS pending decode, skip drain, ADX rebind, bind rollback, silent movie, decode error");
}
