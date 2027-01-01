/* The game requests a cue. ACX owns membership; ADX owns sample geometry. */
#include <kos/fs.h>
#include <kos/timer.h>
#include <kosdec/acx.h>
#include <kosdec/adx_player.h>
#include <kosdec/adx_stream.h>
#ifdef DOTR_DC_BGM_CHECKED_RESTART
#include <kosdec/adx_compat_service.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include "dreamcast/bgm.h"
#include "dreamcast/game_clock.h"
#include "dreamcast/sound_state.h"
#include "bgm_member.h"
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#ifndef DOTR_DC_BGM_CHECKED_RESTART
#error The borrowed BGM producer requires checked ordinary restart
#endif
#include "dreamcast/bgm_workers.h"
#include "adx_buffered_input.h"
#include <kos/thread.h>
#include <arch/arch.h>
#include <kosdec/adx_borrowed_producer.h>
#endif

/* A half-buffer must cover a cold field actor read and bind. At 24 kHz
 * stereo, give the output worker 8192 frames between callbacks while
 * keeping the compressed cache and decoded ring unchanged. */
enum { CAP=32768, SOUND=32768, CACHE=32768 };
static struct {
    file_t fd;
    unsigned bytes, base, valid;
    struct kosdec_acx archive;
    struct kosdec_acx_member member;
    struct kosdec_adx_stream stream;
    struct kosdec_adx_player player;
    struct dotr_bgm_status status;
    int bound, requested, target, slew, step, suspended;
    uint64_t cue_deadline;
    uint32_t fade_ms;
    int fade_gain;
    bool stop_pending, retained_output;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    struct kosdec_adx_compat_service service;
    struct kosdec_adx_compat_title title;
    bool service_bound, checked_started, checked_faulted;
    uint64_t copied_base, callback_base, shortage_base;
    int past_error;
#endif
    _Alignas(32) unsigned char cache[CACHE], stack[16384];
    _Alignas(32) int16_t pcm[2*CAP], scratch[SOUND/2+1];
} music; /* The PCM/cache/stack storage belongs in BSS, not on disc. */

#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#include <dc/fs_iso9660.h>
#include <dc/gdrom_direct.h>
#include "bgm_disc.inc"
static struct {
    struct dotr_media_executor *executor;
    struct dotr_adx_input input;
    uint32_t generation;
    bool in_flight;
} borrowed;

struct dotr_media_stack dotr_bgm_media_stack(void) {
    return (struct dotr_media_stack){music.stack,sizeof music.stack};
}

int dotr_bgm_set_media_executor(struct dotr_media_executor *executor) {
    if(music.bound || disc.opening || borrowed.generation) {
        errno=EBUSY;
        return -1;
    }
    if(executor && !borrowed.executor && disc_mount()<0) return -1;
    borrowed.executor=executor;
    return 0;
}

static int produce_bgm(fiber_service_t *self, void *context) {
    (void)self;
    /* Refill and decode on the same producer. The game thread neither
     * reads the archive nor waits for individual slice receipts here. */
    for(unsigned slice=0;slice<6;++slice) {
        if(dotr_adx_input_refill(&borrowed.input,borrowed.generation)<0)
            return -(errno ? errno : EIO);
        if(borrowed.input.pending)
            break;
        int status=kosdec_adx_compat_player_produce_borrowed(context);
        if(status==KOSDEC_ADX_BAD_ARGUMENT)
            return -EPROTO;
        if(status!=KOSDEC_ADX_MORE &&
           (status!=KOSDEC_ADX_NEED_INPUT || !borrowed.input.pending))
            break;
    }
    return 0;
}

static int retire_bgm_worker(void) {
    if(!borrowed.generation)
        return 0;
    if(dotr_media_cancel(borrowed.executor,DOTR_MEDIA_ADX,borrowed.generation)<0)
        return -1;
    const uint64_t deadline=timer_ms_gettime64()+2000;
    for(;;) {
        int idle=dotr_media_idle(borrowed.executor,DOTR_MEDIA_ADX,borrowed.generation);
        if(idle<0)
            return -1;
        if(idle)
            break;
        if(timer_ms_gettime64()>=deadline) {
            errno=ETIMEDOUT;
            return -1;
        }
        thd_pass();
    }
    borrowed.generation=0;
    borrowed.in_flight=false;
    borrowed.input=(struct dotr_adx_input){0};
    return 0;
}

static int collect_bgm_worker(void) {
    if(!borrowed.in_flight)
        return 0;
    int result;
    if(dotr_media_take(borrowed.executor,DOTR_MEDIA_ADX,borrowed.generation,&result)<0)
        return errno==EAGAIN ? 1 : -1;
    borrowed.in_flight=false;
    if(result<0) {
        errno=-result;
        return -1;
    }
    return 0;
}

static int schedule_bgm_worker(void) {
    if(dotr_media_request(borrowed.executor,DOTR_MEDIA_ADX,borrowed.generation)<0)
        return -1;
    borrowed.in_flight=true;
    return 0;
}
#endif

static void remember_error(int error) {
    if(!music.status.error)
        music.status.error=error ? error : EIO;
}

void dotr_bgm_source_level(int target,int slew) {
    /* Original callers select 0..128. Do not amplify or wrap invalid
     * menu data into an unrelated level. */
    music.target=target<0 ? 0 : target>128 ? 128 : target;
    music.slew=slew>128 || slew< -128 ? 128 : slew<0 ? -slew : slew;
}
void dotr_bgm_fade(int step,int up) {
    int n=step>32767 || step< -32767 ? 32767 : step<0 ? -step : step;
    music.step=up ? n : -n;
    music.fade_gain=music.status.raw_gain;
    music.fade_ms=(uint32_t)timer_ms_gettime64();
}
void dotr_bgm_suspend(int suspend) {
    if(music.suspended && !suspend && music.step) {
        music.fade_gain=music.status.raw_gain;
        music.fade_ms=(uint32_t)timer_ms_gettime64();
    }
    music.suspended=!!suspend;
}
static int apply_volume(int raw) {
    int effective=raw*music.status.source_gain/128;
    int volume=(effective*255+16383)/32767;
    if(volume==music.status.output_volume) return 0;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(kosdec_adx_compat_player_set_linear_volume(&music.player,volume,volume)<0) {
        if(errno==EAGAIN) return 1;
#else
    if(kosdec_adx_player_set_output(&music.player,volume,volume,0,255)<0) {
#endif
        remember_error(errno); return -1;
    }
    music.status.output_volume=volume;
    return 0;
}
static void fail_cue(int *w, int track, int error);

void dotr_bgm_vblank(int *w) {
    dotr_cue_state_t *state=dotr_cue_state(w);
    if(!w || !(state->flags&1) || !(state->services&2) || music.status.error || music.stop_pending) return;
    state->gain=music.status.raw_gain;
    if(music.suspended) return;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    const int prior_gain=music.status.source_gain;
#endif
    int delta=music.target-music.status.source_gain;
    int slew=music.slew ? music.slew : 16;
    music.status.source_gain+=delta>slew ? slew : delta< -slew ? -slew : delta;
    if(!music.status.playing) {
        if(music.step<0) music.step=0;
        return;
    }
    int raw=music.status.raw_gain;
    if(music.step) {
        /* The sound envelope runs in NTSC fields, independently of draw
         * and decoder turns. Apply only the latest level after a stall,
         * never a burst of intermediate AICA writes. */
        uint32_t ms=(uint32_t)timer_ms_gettime64()-music.fade_ms;
        int fields=ms>=547000 ? 32767 : (int)((ms*60u+500u)/1001u);
        raw=music.fade_gain+music.step*fields;
    }
    if(raw>=32767) raw=32767;
    if(raw<=0) raw=0;
    int volume=apply_volume(raw);
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(volume>0) { music.status.source_gain=prior_gain;return; }
    if(volume<0) music.checked_faulted=true;
#endif
    if(volume<0) {
        const int error=errno;
        (void)dotr_bgm_stop();
        fail_cue(w,state->current,error);
        return;
    }
    if(!raw || (raw==32767 && music.step>0)) music.step=0;
    if(!raw && dotr_bgm_stop()<0) return;
    state->gain=music.status.raw_gain=raw;
    if(!raw) {
        state->flags&=~0x300; state->playing_id=-1;
    }
}

#ifndef DOTR_DC_SHARED_MEDIA_EXECUTOR
/* One reader, synchronous and bounded. Cache the disc bytes, not a
 * decoded loop: the ADX reader must carry both predictor histories. */
static ptrdiff_t archive_window(uint64_t pos,const uint8_t **view) {
    if(pos>=music.bytes) return 0;
    if(!music.valid || pos<music.base || pos-music.base>=music.valid) {
        unsigned base=(unsigned)pos & ~(CACHE-1u), n=music.bytes-base;
        if(n>CACHE) n=CACHE;
        music.valid=0;
        if(fs_seek(music.fd,base,SEEK_SET)!=(off_t)base) return -1;
        size_t got=0;
        while(got<n) {
            ssize_t r=fs_read(music.fd,music.cache+got,n-got);
            if(r<=0) return -1;
            got+=r;
        }
        music.base=base; music.valid=n;
    }
    unsigned offset=(unsigned)pos-music.base;
    *view=music.cache+offset;
    return music.valid-offset;
}
static ptrdiff_t read_archive(void *ctx,uint64_t pos,void *dst,size_t count) {
    (void)ctx;
    const uint8_t *view;
    ptrdiff_t n=archive_window(pos,&view);
    if(n<=0) return n;
    if((size_t)n>count) n=count;
    memcpy(dst,view,n);
    return n;
}
static struct kosdec_adx_input_result read_member(void *ctx,uint32_t off,uint8_t *dst,size_t n) {
    size_t got=0;
    enum kosdec_acx_status s=kosdec_acx_read(ctx,off,dst,n,&got);
    return (struct kosdec_adx_input_result){s==KOSDEC_ACX_OK ? KOSDEC_ADX_INPUT_DATA :
            s==KOSDEC_ACX_EOF ? KOSDEC_ADX_INPUT_END : KOSDEC_ADX_INPUT_ERROR,got};
}
#endif
#ifdef DOTR_DC_BGM_CHECKED_RESTART
static uint64_t music_clock_us(void *context) {
    (void)context;
    return timer_ms_gettime64()*UINT64_C(1000);
}

static int checked_prepare(const struct kosdec_adx_player_config *config) {
    if(music.checked_started) {
        struct kosdec_adx_player_info old;
        if(kosdec_adx_player_get_info(&music.player,&old)<0) return -1;
        music.copied_base=old.copied_frames;
        music.callback_base=old.callbacks;
        music.shortage_base=old.starvations;
        music.past_error=old.first_error;
        music.bound=1;
        if(kosdec_adx_compat_player_reprime(&music.player,&music.stream)<0) return -1;
        /* The collection hasn't dispatched yet, so output is still held
         * even when the previous title left wait_start clear. */
        return kosdec_adx_player_set_wait_start(&music.player,true);
    }
    music.past_error=0;
    if(kosdec_adx_player_init(&music.player,&music.stream,NULL,config)<0) return -1;
    music.bound=1;
    const struct kosdec_adx_compat_config pacing={.clock_us=music_clock_us};
    if(kosdec_adx_compat_service_init(&music.service,&music.title,1,&pacing)<0 ||
       kosdec_adx_compat_bind_player(&music.service,0,&music.player)<0) return -1;
    music.service_bound=true;
    if(kosdec_adx_compat_player_enable_stereo_transpose(&music.player)<0 ||
       kosdec_adx_player_set_wait_start(&music.player,true)<0) return -1;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(kosdec_adx_compat_player_use_borrowed_producer(&music.player)<0)
        return -1;
#endif
    return kosdec_adx_player_start(&music.player);
}
#endif
int dotr_bgm_has_cue(int id) {
    static const struct { uint16_t family, count; } volumes[] = {
#include "bgm_volumes.generated.h"
    };
    if(id < 0 || id == 0x23a7) return 0;
    for(size_t i=0;i<sizeof(volumes)/sizeof(*volumes);++i)
        if(volumes[i].family == id%1000) return id/1000 < volumes[i].count;
    return 0;
}

static int prepare(int id) {
    struct kosdec_adx_info info;
    if(music.bound) { errno=EBUSY; return -1; }
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(!borrowed.executor) { errno=ENXIO; return -1; }
#endif
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(music.checked_faulted) { errno=ENOTSUP; return -1; }
#else
    /* Checked STOP retires CPU ownership. Keep a stopped output reserved
     * until a qualified restart can use the same handle and ARAM. */
    if(music.retained_output) { errno=ENOTSUP; return -1; }
#endif
    if(!dotr_bgm_has_cue(id)) {
        errno=EINVAL;return -1;
    }
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(!disc.opening && disc_open_member(id)<0) return -1;
    const uint8_t *view;
    size_t available;
    int input=disc_window(music.member.offset,&view,&available);
    if(input>0) return 1;
    disc.opening=0;
    if(input<0) goto close_fd;
#else
    char path[32];
    snprintf(path,sizeof path,"/cd/BGM/F%04d.ACX",id%1000);
    music.fd=fs_open(path,O_RDONLY);
    if(music.fd==FILEHND_INVALID) return -1;
    ssize_t bytes=fs_total(music.fd);
    if(bytes<0) goto close_fd;
    if(bytes==0 || (uint64_t)bytes>UINT32_MAX) goto invalid;
    music.bytes=bytes; music.valid=0;
    if(kosdec_acx_open(&music.archive,read_archive,NULL,bytes)!=KOSDEC_ACX_OK ||
       kosdec_acx_get(&music.archive,id/1000,&music.member)!=KOSDEC_ACX_OK) goto invalid;
#endif
    int meta=dotr_bgm_member_info(&music.member,&info);
    if(meta<0) { errno=-meta; goto close_fd; }
    const unsigned prefix=info.inserted_frames;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    /* This profile retains a stereo AICA output across cue changes. */
    if(info.channels!=2) { errno=ENOTSUP; goto close_fd; }
#endif
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(dotr_media_bind(borrowed.executor,DOTR_MEDIA_ADX,produce_bgm,&music.player,
                       &borrowed.generation)<0)
        goto close_fd;
    if(dotr_adx_input_init(&borrowed.input,borrowed.generation,music.member.bytes,
                           member_window,&music.member)<0)
        goto close_fd;
    kosdec_adx_stream_init(&music.stream,dotr_adx_input_read,&borrowed.input,
                           music.member.bytes,info.loop.present);
#else
    kosdec_adx_stream_init(&music.stream,read_member,&music.member,music.member.bytes,info.loop.present);
#endif
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(kosdec_adx_stream_set_initial_trim(&music.stream,prefix)!=KOSDEC_ADX_DONE) goto invalid;
#else
    /* The insertion field describes actual encoded samples. Consume the
     * prefix only once before publishing PCM, preserving its predictor state. */
    for(unsigned left=prefix;left;) {
        int16_t tmp[64];
        unsigned chunk=left<32?left:32;
        struct kosdec_adx_stream_result r=kosdec_adx_stream_read(&music.stream,tmp,chunk);
        if(r.status!=KOSDEC_ADX_MORE || r.frames>chunk) goto invalid;
        left-=r.frames;
    }
#endif
    const struct kosdec_adx_player_config config={
        .pcm=music.pcm,.pcm_samples=2*CAP,.capacity=CAP,.scratch=music.scratch,
        .scratch_samples=SOUND/2+1,.stack=music.stack,.stack_bytes=sizeof music.stack,
        .sound_bytes=SOUND,.transfer_timeout_ms=1000,.prefill_timeout_ms=5000};
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    int begin=checked_prepare(&config);
    if(begin<0 && !music.bound) goto close_fd;
#else
    if(kosdec_adx_player_init(&music.player,&music.stream,NULL,&config)<0) goto close_fd;
    music.bound=1;
#endif
    music.requested=0;
    music.status.stopped=0;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(begin<0) {
#else
    if(kosdec_adx_player_set_wait_start(&music.player,true)<0 ||
       kosdec_adx_player_start(&music.player)<0) {
#endif
        const int error=errno ? errno : EIO;
        remember_error(error);
        (void)dotr_bgm_stop();
        errno=error;
        return -1;
    }
    music.step=0;
    music.status=(struct dotr_bgm_status){
        .track=id,.source_gain=music.status.source_gain,.output_volume=-1
    };
    return 0;
invalid:
    errno=EINVAL;
close_fd: {
        int error=errno ? errno : EIO;
    #ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    /* A failed prepare has not requested work on the worker. */
    if(retire_bgm_worker()<0)
        arch_panic("DotR: failed cue admission still owns an ADX worker");
#endif
#ifndef DOTR_DC_SHARED_MEDIA_EXECUTOR
        fs_close(music.fd); music.fd=FILEHND_INVALID;
#endif
        music.valid=0; errno=error;
        return -1;
    }
}
static void fail_cue(int *w, int track, int error) {
    dotr_cue_state_t *state=dotr_cue_state(w);
    remember_error(error);
    fprintf(stderr,"DotR: BGM cue %d failed (%d)\n",track,music.status.error);
    /* Resolve the game's loading request even if the device still needs
     * retirement. dotr_bgm_stop retains that ownership on failure. */
    state->flags&=~0x2000;
    state->phase=state->action=0;
    if(!music.bound) {
        state->flags&=~0x300;
        state->playing_id=-1;
    }
}

#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
/* Output-only service must never postpone the next title/watchdog pass. */
static uint32_t last_output_field;
static uint64_t last_title_ms, last_checkpoint_ms, last_service_ms;

/* Half the per-channel PCM16 ring is one callback. A stable loop
 * checks the title twice per callback. Keep a quarter-period watchdog
 * on long draws, with at most one third of a callback of deferrals.
 * At 24 kHz the title is due at 170 ms and a draw crossing 198 ms
 * can already service output, even if its tick began at 169 ms. */
enum { LOOP_CHECKS = 2, DEFERRAL_LIMIT = 3, OUTPUT_CHECKS = 4 };
static unsigned poll_interval_ms(unsigned checks) {
    const unsigned rate=music.status.rate;
    return rate ? ((SOUND/4u)*1000u/checks)/rate : 0;
}

/* Called with the producer collected. Keep checking the worker and
 * advancing the envelope every tick, but avoid synchronous AICA cursor
 * reads on short ticks of an unchanged, healthy loop. */
static bool defer_loop_poll(const dotr_cue_state_t *state) {
    /* A full producer can sit still between callbacks. Return to every
     * visit on low input or a whole callback of stalled observations so
     * a sustained fault still advances the SDK's check-count watchdog. */
    if(music.title.low_checks || music.title.stalled_checks>=LOOP_CHECKS ||
       !music.requested || !music.stream.repeat || music.suspended ||
       music.status.shortages || music.step || music.target!=music.status.source_gain ||
       state->phase || state->action || (state->flags&0x2100)!=0x100 ||
       state->playing_id!=state->current || !last_title_ms)
        return false;
    const uint64_t now=timer_ms_gettime64();
    if(now-last_title_ms>=poll_interval_ms(LOOP_CHECKS)) return false;
    /* A deferred tick is not a refill. Never push the long-draw check
     * past its original deadline or roll back a real output service. */
    const uint64_t limit=last_title_ms+poll_interval_ms(DEFERRAL_LIMIT);
    if(last_checkpoint_ms<limit)
        last_checkpoint_ms=now<limit ? now : limit;
    return true;
}
#endif
#ifdef DOTR_DC_BGM_CHECKED_RESTART
static int poll_checked_player(void) {
    struct kosdec_adx_compat_result pass;
    /* Count only new fields observed on checked service passes. */
    static uint32_t last_field;
    uint32_t field=dotr_game_refresh_count();
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    const uint64_t started=timer_ms_gettime64();
#endif
    int rc=field==last_field ? kosdec_adx_compat_exec_server(&music.service,&pass)
                             : kosdec_adx_compat_exec_vsync(&music.service,&pass);
    if(rc<0) return -1;
    last_field=field;
    if(pass.failed_titles || pass.failed_phases) {
        errno=pass.first_error ? pass.first_error : EIO;
        return -1;
    }
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    last_output_field=field;
    last_checkpoint_ms=last_service_ms=last_title_ms=started;
#endif
    return 0;
}
#endif

#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
/* At 24 kHz one 8192-frame callback spans about 341 ms. A moving
 * camera or a pending page read can keep us inside one game tick.
 * Give a running stream a refill opportunity there, but never run the
 * sequencer twice, release a held START, or poll over the worker. */
static void refill_due(int *w, bool loading) {
    dotr_cue_state_t *state=dotr_cue_state(w);
    if(!w || !(state->flags&1) || !(state->services&2) || !music.bound || !music.status.playing ||
       music.stop_pending || music.status.error || music.suspended ||
       dotr_game_refresh_count()==last_output_field)
        return;
    /* A normal draw can defer one poll. A blocked world draw resumes
     * without the next sound tick, so measure from actual output service
     * across retries. Neither path advances the title watchdog. */
    const uint64_t now=timer_ms_gettime64();
    const unsigned interval=poll_interval_ms(OUTPUT_CHECKS);
    if(now-(loading ? last_service_ms : last_checkpoint_ms)<interval)
        return;
    int worker=collect_bgm_worker();
    if(worker>0) return;
    if(worker==0) {
        if(kosdec_adx_player_service_output(&music.player)==0) {
            last_output_field=dotr_game_refresh_count();
            last_checkpoint_ms=last_service_ms=now;
            if(schedule_bgm_worker()==0) return;
        } else if(errno==EAGAIN) {
            /* A deferred poll leaves the next attempt due. A backend fault can
             * also report EAGAIN, but a failed player needs checked STOP. */
            struct kosdec_adx_player_info info;
            if(kosdec_adx_player_get_info(&music.player,&info)==0) {
                if(info.state!=KOSDEC_ADX_PLAYER_FAILED) return;
                errno=info.first_error ? info.first_error : EAGAIN;
            }
        }
    }
    const int error=errno;
    music.checked_faulted=true;
    remember_error(error);
    (void)dotr_bgm_stop();
    fail_cue(w,state->current,error);
}

void dotr_bgm_refill_due(int *w) {
    refill_due(w,false);
}

void dotr_bgm_refill_loading(int *w) {
    refill_due(w,true);
}
#endif

void dotr_bgm_watch(int *w) {
    dotr_cue_state_t *state=dotr_cue_state(w);
    if(!w || !(state->services&2) || !(state->flags&1)) return;
    if(music.stop_pending) {
        if(state->flags&0x2000) fail_cue(w,state->next,music.status.error);
        return;
    }
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    int worker=collect_bgm_worker();
    if(worker<0)
        goto error;
    if(worker>0) {
        if((state->flags&0x2000) && !music.status.playing &&
           timer_ms_gettime64()>=music.cue_deadline) {
            /* Keep the borrowed state parked until the producer retires. */
            fail_cue(w,state->current,ETIMEDOUT);
        }
        return;
    }
#endif
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(disc.opening && (state->phase!=100 || state->next!=disc.opening-1)) {
        if(dotr_bgm_stop()<0) goto error;
    }
#endif
    if(music.status.error && state->phase!=100) {
        if(music.bound)
            (void)dotr_bgm_stop();
        return;
    }
#if defined(DOTR_DC_SHARED_MEDIA_EXECUTOR) && defined(DOTR_DC_BGM_CHECKED_RESTART)
    /* A live volume change samples both hardware cursors. Service the
     * outgoing track first, using this tick's poll, so the fade doesn't
     * depend on the previous frame's cursor after a long render. */
    bool continuing=music.bound && music.status.playing && !music.status.error;
    if(continuing && !defer_loop_poll(state) && poll_checked_player()<0) goto error;
#endif
    dotr_bgm_vblank(w);
    if(music.stop_pending || (music.status.error && state->phase!=100))
        return;
    if(state->phase==100 && !music.status.playing) {
        const int track=state->next;
        music.status.error=0;
        if(music.bound && dotr_bgm_stop()<0) {
            fail_cue(w,track,errno);
            return;
        }
        state->current=track;
        if(track==0x23a7) {
            state->flags&=~0x2300;
            state->phase=state->action=0;
            return;
        }
        int prepared=prepare(track);
        if(prepared>0) return;
        if(prepared<0) {
            fail_cue(w,track,errno);
            return;
        }
#if defined(DOTR_DC_SHARED_MEDIA_EXECUTOR) && defined(DOTR_DC_BGM_CHECKED_RESTART)
        continuing=false; /* The new held stream still needs its own first poll. */
#endif
        music.cue_deadline=timer_ms_gettime64()+5000;
        state->phase=2;
    }
    if(!music.bound || music.status.stopped) return;
    if((state->action&2) && !music.requested) {
        if(state->phase==0) {
            state->phase=2;
            music.cue_deadline=timer_ms_gettime64()+5000;
        }
        music.status.output_volume=-1; /* stage actual START config */
        int volume=apply_volume(32767);
        if(volume<0) goto error;
        if(volume>0) {
            if(timer_ms_gettime64()>=music.cue_deadline) {
                errno=ETIMEDOUT;
                goto error;
            }
            return;
        }
        if(kosdec_adx_player_set_wait_start(&music.player,false)<0) goto error;
        music.requested=1;
        music.cue_deadline=timer_ms_gettime64()+5000;
    }
#ifdef DOTR_DC_BGM_CHECKED_RESTART
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(!continuing && poll_checked_player()<0) goto error;
#else
    if(poll_checked_player()<0) goto error;
#endif
#else
    if(kosdec_adx_player_poll(&music.player)<0) goto error;
#endif
    struct kosdec_adx_player_info i;
    if(kosdec_adx_player_get_info(&music.player,&i)<0) goto error;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(i.state==KOSDEC_ADX_PLAYER_FAILED) { errno=i.first_error ? i.first_error : EIO;goto error; }
#else
    if(i.first_error) { errno=i.first_error;goto error; }
#endif
    music.status.ready=i.ready_start;
    int playing=i.state==KOSDEC_ADX_PLAYER_PLAYING || i.state==KOSDEC_ADX_PLAYER_SOURCE_END;
    if(playing && !music.status.playing) state->gain=music.status.raw_gain=32767;
    music.status.playing=playing;
    music.status.rate=i.sample_rate; music.status.channels=i.channels;
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(playing) music.checked_started=true;
    music.status.copied=i.copied_frames-music.copied_base;
    music.status.callbacks=i.callbacks-music.callback_base;
    music.status.shortages=i.starvations-music.shortage_base;
#else
    music.status.copied=i.copied_frames; music.status.callbacks=i.callbacks;
    music.status.shortages=i.starvations;
#endif
    if(!playing && (music.requested || !i.ready_start) &&
       timer_ms_gettime64()>=music.cue_deadline) {
        errno=ETIMEDOUT;
        goto error;
    }
    if(music.status.playing && state->phase!=100) {
        state->flags=(state->flags|0x100)&~0x2000; state->playing_id=state->current; state->action=0; state->phase=0;
    } else if(i.ready_start && !music.requested) {
        state->flags&=~0x2000; state->action=4; state->phase=0;
    }
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(schedule_bgm_worker()<0)
        goto error;
#endif
    return;
error:
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(music.requested) music.checked_faulted=true;
#endif
    const int error=errno;
    remember_error(error);
    (void)dotr_bgm_stop();
    fail_cue(w,state->current,error);
}
int dotr_bgm_stop(void) {
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(disc.opening) {
        if(disc_drain()<0) return -1;
        disc.opening=0;
    }
#endif
    if(!music.bound) return 0;
    music.stop_pending=true;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(retire_bgm_worker()<0 || disc_drain()<0) {
        remember_error(errno);
        return -1;
    }
#endif
    int stop_error=0;
    if(kosdec_adx_player_stop(&music.player,2000)<0)
        stop_error=errno ? errno : EIO;
    struct kosdec_adx_player_info info;
    int status_error=0;
    if(kosdec_adx_player_get_info(&music.player,&info)<0)
        status_error=errno ? errno : EIO;
    else if(info.first_error
#ifdef DOTR_DC_BGM_CHECKED_RESTART
            && info.first_error!=music.past_error
#endif
    )
        remember_error(info.first_error);
    if(stop_error || status_error) {
        errno=stop_error ? stop_error : status_error;
        remember_error(errno);
        return -1;
    }
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(music.service_bound && !music.checked_started && !music.checked_faulted) {
        if(kosdec_adx_compat_unbind(&music.service,0)<0) {
            remember_error(errno);
            return -1;
        }
        music.service_bound=false;
    }
#else
    music.retained_output=info.retained_sound!=SND_STREAM_INVALID;
#endif
#ifndef DOTR_DC_SHARED_MEDIA_EXECUTOR
    fs_close(music.fd); music.fd=FILEHND_INVALID;
#endif
    music.valid=0; music.requested=0; music.stop_pending=false;
    music.bound=0; music.status.ready=music.status.playing=0; music.status.stopped=1;
    music.status.raw_gain=0;
    return 0;
}
void dotr_bgm_status(struct dotr_bgm_status *out) {
    if(out) {
        *out=music.status;
        if(!music.bound && !out->stopped) out->track=-1;
    }
}
