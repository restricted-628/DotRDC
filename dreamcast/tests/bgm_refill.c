/* Run the game owner on SH-4 with a controlled clock, producer and output.
 * Start from an admitted stream; no disc, device or audible output. */
#include <kos/fs.h>
#include <stdio.h>
#include <errno.h>
#include <arch/timer.h>
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures+=!ok; }
static unsigned full, outputs, jobs, gains, stops, closes;
static int pending, output_error, fault, stop_error;
static uint64_t ms;
timer_val_t __dreamcast_get_ticks(void) {
    return (timer_val_t){.secs=ms/1000, .ticks=(ms%1000)*12500};
}
int *__errno(void) { static int e; return &e; }
void thd_pass(void) { check(0); }
#define fprintf(...) ((void)0)
#define snprintf(...) ((void)0)
#define fs_open(...) (check(0), FILEHND_INVALID)
#include "../platform/kos_bgm.c"

void *memset(void *p, int byte, size_t n) {
    unsigned char *q=p;
    while(n--) *q++=(unsigned char)byte;
    return p;
}
int fs_close(file_t fd) { ++closes; return 0; }
int dotr_media_take(struct dotr_media_executor *e, enum dotr_media_service s,
                    uint32_t generation, int *result) {
    if(pending) { errno=EAGAIN; return -1; }
    *result=0;
    return 0;
}
int dotr_media_request(struct dotr_media_executor *e, enum dotr_media_service s,
                       uint32_t generation) {
    ++jobs;
    return 0;
}
int dotr_media_cancel(struct dotr_media_executor *e, enum dotr_media_service s,
                      uint32_t generation) { return 0; }
int dotr_media_idle(struct dotr_media_executor *e, enum dotr_media_service s,
                    uint32_t generation) { return 1; }
int kosdec_adx_player_service_output(struct kosdec_adx_player *p) {
    check(p==&music.player && !borrowed.in_flight);
    ++outputs;
    if(output_error) { errno=output_error; return -1; }
    return 0;
}
int kosdec_adx_compat_exec_server(struct kosdec_adx_compat_service *s,
                                 struct kosdec_adx_compat_result *r) {
    check(s==&music.service && !borrowed.in_flight);
    ++full;
    r->failed_titles=r->failed_phases=0;
    return 0;
}
int kosdec_adx_player_get_info(struct kosdec_adx_player *p,
                              struct kosdec_adx_player_info *i) {
    i->state=fault ? KOSDEC_ADX_PLAYER_FAILED : KOSDEC_ADX_PLAYER_PLAYING;
    i->first_error=fault;
    i->copied_frames=i->callbacks=i->starvations=0;
    i->ready_start=false;
    i->sample_rate=24000;
    i->channels=2;
    return 0;
}
int kosdec_adx_compat_player_set_linear_volume(struct kosdec_adx_player *p,
                                               unsigned left, unsigned right) {
    check(full==3 && left==right && left<255);
    ++gains;
    return 0;
}
int kosdec_adx_player_set_wait_start(struct kosdec_adx_player *p, bool wait) {
    check(0); return -1;
}
int kosdec_adx_player_stop(struct kosdec_adx_player *p, uint32_t timeout) {
    ++stops;
    if(stop_error) { errno=stop_error; return -1; }
    return 0;
}
int kosdec_adx_compat_unbind(struct kosdec_adx_compat_service *s, unsigned slot) {
    check(0); return -1;
}
static int work[0x896];
__attribute__((noinline)) int refill_result(void) { return failures!=0; }
int main(void) {
    work[0]=1; work[1]=2;
    music.bound=music.requested=music.checked_started=1;
    music.target=music.status.source_gain=128;
    music.status.output_volume=255;
    music.status.raw_gain=32767;
    borrowed.generation=1;
    /* A held stream is not a refill candidate. */
    ms=UINT32_MAX-25u;
    dotr_bgm_refill_due(work);
    check(!outputs && !full && !jobs);
    music.status.playing=1;
    dotr_bgm_watch(work);
    check(full==1 && jobs==1 && !outputs);
    ms+=49;
    dotr_bgm_refill_due(work);
    check(!outputs);
    ++ms;
    pending=1;
    dotr_bgm_refill_due(work);
    check(!outputs && borrowed.in_flight);
    pending=0;
    music.suspended=1;
    dotr_bgm_refill_due(work);
    check(!outputs);
    music.suspended=0;
    output_error=EAGAIN;
    dotr_bgm_refill_due(work);
    check(outputs==1 && jobs==1 && !stops && !music.status.error);
    output_error=0;
    dotr_bgm_refill_due(work);
    check(outputs==2 && jobs==2 && borrowed.in_flight);
    dotr_bgm_refill_due(work);
    check(outputs==2);
    ms+=50;
    dotr_bgm_refill_due(work);
    check(outputs==3 && jobs==3 && full==1);
    /* Recent output service must not defer the full pass or tick a fade. */
    ++ms;
    dotr_bgm_watch(work);
    check(full==2 && outputs==3 && jobs==4);
    ++ms;
    dotr_bgm_watch(work);
    check(full==2 && jobs==5);
    dotr_bgm_fade(256,0);
    ms+=50;
    dotr_bgm_refill_due(work);
    check(full==2 && outputs==4 && !gains && music.status.raw_gain==32767);
    dotr_bgm_watch(work);
    check(full==3 && gains==1 && music.status.raw_gain==32767-3*256);

    /* Terminal error with an EAGAIN return is not a retryable deferral.
     * A failed STOP retains the file until checked shutdown succeeds. */
    ms+=50;
    output_error=EAGAIN; fault=EIO; stop_error=ETIMEDOUT;
    dotr_bgm_refill_due(work);
    check(stops==1 && !closes && music.status.error==EIO && music.stop_pending);
    stop_error=0;
    check(!dotr_bgm_stop() && stops==2 && closes==1 && !music.bound);
    return refill_result();
}
