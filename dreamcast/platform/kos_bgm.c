/* Native backend for the game's prepare / staged START path. The retail
 * work area remains the authority on track ID, frame count and loop bounds. */
#include <kos/fs.h>
#include <kosdec/acx.h>
#include <kosdec/adx_player.h>
#include <kosdec/adx_stream.h>
#ifdef DOTR_DC_BGM_CHECKED_RESTART
#include <kos/timer.h>
#include <kosdec/adx_compat_service.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include "dreamcast/bgm.h"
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

enum { CAP=32768, SOUND=16384, CACHE=32768 };
static struct {
    file_t fd;
    unsigned bytes, base, valid;
    struct kosdec_acx archive;
    struct kosdec_acx_member member;
    struct kosdec_adx_stream stream;
    struct kosdec_adx_player player;
    struct dotr_bgm_status status;
    int bound, requested, target, slew, step, suspended;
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
static struct {
    struct dotr_media_executor *executor;
    struct dotr_adx_input input;
    uint32_t generation;
    uint8_t window[4096];
} borrowed;

struct dotr_media_stack dotr_bgm_media_stack(void) {
    return (struct dotr_media_stack){music.stack,sizeof music.stack};
}

int dotr_bgm_set_media_executor(struct dotr_media_executor *executor) {
    if(music.bound || borrowed.generation) {
        errno=EBUSY;
        return -1;
    }
    borrowed.executor=executor;
    return 0;
}

static int produce_bgm(fiber_service_t *self, void *context) {
    (void)self;
    return kosdec_adx_compat_player_produce_borrowed(context);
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
    borrowed.input=(struct dotr_adx_input){0};
    return 0;
}

static int step_bgm_worker(uint64_t deadline, int *status) {
    /* The reader runs only while the worker owns its slice. The old slice
       has been collected before this game-thread file-cache refill. */
    if(dotr_adx_input_refill(&borrowed.input,borrowed.generation)<0)
        return -1;
    if(borrowed.input.pending)
        return 1;
    if(dotr_media_request(borrowed.executor,DOTR_MEDIA_ADX,borrowed.generation)<0)
        return -1;
    while(dotr_media_take(borrowed.executor,DOTR_MEDIA_ADX,borrowed.generation,status)<0) {
        if(errno!=EAGAIN)
            return -1;
        if(timer_ms_gettime64()>=deadline) {
            errno=ETIMEDOUT;
            return -1;
        }
        thd_pass();
    }
    if(*status==KOSDEC_ADX_BAD_ARGUMENT) {
        errno=EPROTO;
        return -1;
    }
    return 0;
}

static int service_bgm_producer(void) {
    /* Four 1024-frame slices cover half the sound ring. Allow two
       additional slices for short input windows and loop boundaries. */
    const uint64_t deadline=timer_ms_gettime64()+2000;
    for(unsigned slice=0;slice<6;++slice) {
        int status;
        int step=step_bgm_worker(deadline,&status);
        if(step<0)
            return -1;
        if(step>0 || (status!=KOSDEC_ADX_MORE &&
                      (status!=KOSDEC_ADX_NEED_INPUT || !borrowed.input.pending)))
            break;
    }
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
}
void dotr_bgm_suspend(int suspend) { music.suspended=!!suspend; }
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
void dotr_bgm_vblank(int *w) {
    if(!w || !(w[0]&1) || !(w[1]&2) || music.status.error || music.stop_pending) return;
    w[0x7b]=music.status.raw_gain;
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
    int raw=music.status.raw_gain+music.step;
    if(raw>=32767) raw=32767;
    if(raw<=0) raw=0;
    int volume=apply_volume(raw);
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(volume>0) { music.status.source_gain=prior_gain;return; }
    if(volume<0) music.checked_faulted=true;
#endif
    if(volume<0) { (void)dotr_bgm_stop();return; }
    if(!raw || (raw==32767 && music.step>0)) music.step=0;
    if(!raw && dotr_bgm_stop()<0) return;
    w[0x7b]=music.status.raw_gain=raw;
    if(!raw) {
        w[0]&=~0x300; w[0x895]=-1;
        w[6]=w[0x70]=w[0x71]=w[0x75]=w[0x76]=0;
    }
}

/* One reader, synchronous and bounded. Cache the disc bytes, not a
 * decoded loop: the ADX reader must carry both predictor histories. */
static ptrdiff_t read_archive(void *ctx,uint64_t pos,void *dst,size_t count) {
    (void)ctx;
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
    unsigned offset=(unsigned)pos-music.base, n=music.valid-offset;
    if(n>count) n=count;
    memcpy(dst,music.cache+offset,n);
    return n;
}
static struct kosdec_adx_input_result read_member(void *ctx,uint32_t off,uint8_t *dst,size_t n) {
    size_t got=0;
    enum kosdec_acx_status s=kosdec_acx_read(ctx,off,dst,n,&got);
    return (struct kosdec_adx_input_result){s==KOSDEC_ACX_OK ? KOSDEC_ADX_INPUT_DATA :
            s==KOSDEC_ACX_EOF ? KOSDEC_ADX_INPUT_END : KOSDEC_ADX_INPUT_ERROR,got};
}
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
static int prepare(int id,const int *row) {
    char path[32]; uint8_t header[64]; size_t used;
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
    if(id<0 || !row || row[0]<=0 || row[0]%4 || row[2]<0 ||
       row[3]<row[2] || row[3]>row[0]/4) {
        errno=EINVAL;return -1;
    }
    snprintf(path,sizeof path,"/cd/BGM/F%04d.ACX",id%1000);
    music.fd=fs_open(path,O_RDONLY);
    if(music.fd==FILEHND_INVALID) return -1;
    ssize_t bytes=fs_total(music.fd);
    if(bytes<0) goto close_fd;
    if(bytes==0 || (uint64_t)bytes>UINT32_MAX) goto invalid;
    music.bytes=bytes; music.valid=0;
    if(kosdec_acx_open(&music.archive,read_archive,NULL,bytes)!=KOSDEC_ACX_OK ||
       kosdec_acx_get(&music.archive,id/1000,&music.member)!=KOSDEC_ACX_OK ||
       kosdec_acx_read(&music.member,0,header,sizeof header,&used)!=KOSDEC_ACX_OK ||
       kosdec_adx_probe_header(header,used,&info)!=KOSDEC_ADX_DONE) goto invalid;
    unsigned prefix=row[3] ? (-(unsigned)row[2])%32 : 0;
    if(info.channels!=2 || info.sample_rate!=24000 || info.inserted_frames!=prefix ||
       info.total_frames!=prefix+(unsigned)row[0]/4 || info.loop.present!=(row[3]!=0) ||
       (row[3] && (info.loop.start_frame!=prefix+row[2] || info.loop.end_frame!=prefix+row[3])))
        goto invalid;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(dotr_media_bind(borrowed.executor,DOTR_MEDIA_ADX,produce_bgm,&music.player,
                       &borrowed.generation)<0)
        goto close_fd;
    if(dotr_adx_input_init(&borrowed.input,borrowed.generation,music.member.bytes,
                           borrowed.window,sizeof borrowed.window,read_member,&music.member)<0)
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
        struct kosdec_adx_stream_result r=kosdec_adx_stream_read(&music.stream,tmp,left);
        if(r.status!=KOSDEC_ADX_MORE || r.frames>left) goto invalid;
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
    fs_close(music.fd); music.fd=FILEHND_INVALID; music.valid=0; errno=error;
        return -1;
    }
}
void dotr_bgm_watch(int *w) {
    if(!w || !(w[1]&2) || (w[0]&0x70)!=0x70 || music.stop_pending) return;
    /* Stage 100 is a new game request. A failed prepare at stage 1
     * remains parked until an explicit cue replaces it. */
    if(music.status.error) {
        if(w[0x79]!=100 || music.bound) return;
        music.status.error=0;
    }
    if(w[0x79]==100) {
        /* A live replacement also needs the game gain/stop handshake. Do
         * not key on another stream or overwrite the active allocation. */
        if(!music.status.playing) {
            /* A new cue may replace a held preparation. Join its producer
             * before touching the old file or admitting the replacement. */
            if(music.bound && (dotr_bgm_stop()<0 || music.status.error)) return;
            w[0x72]=w[0x73]=w[0x74]=0; w[0x79]++; return;
        }
        /* Keep refilling the old stream while its per-VBlank fade runs. */
    }
    if(w[0x79]>=101 && w[0x79]<=103) { w[0x79]++;return; }
    if(w[0x79]==104) {
        w[0x77]=w[0x892];
        if(w[0x77]==0x23a7) {w[0]&=~0x2300;w[0x79]=0;return;}
        w[0x79]=1;return;
    }
    if(w[0x79]==1) {
        int *row=NULL;
        for(unsigned i=0;i<256;i++) if(w[0x85+4*i]==w[0x77]) {row=w+0x84+4*i;break;}
        if(prepare(w[0x77],row)<0) { remember_error(errno);return; }
        w[0x79]=2;
    }
    if(!music.bound || music.status.stopped) return;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(service_bgm_producer()<0)
        goto error;
#endif
    if((w[0x7f]&2) && !music.requested) {
        music.status.output_volume=-1; /* stage actual START config */
        int volume=apply_volume(32767);
        if(volume<0) goto error;
        if(volume>0) return;
        if(kosdec_adx_player_set_wait_start(&music.player,false)<0) goto error;
        music.requested=1;
    }
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    struct kosdec_adx_compat_result pass;
    if(kosdec_adx_compat_exec_server(&music.service,&pass)<0) goto error;
    if(pass.failed_titles || pass.failed_phases) {
        errno=pass.first_error ? pass.first_error : EIO;
        goto error;
    }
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
    if(playing && !music.status.playing) w[0x7b]=music.status.raw_gain=32767;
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
    if(music.status.playing && w[0x79]!=100) {
        w[0]=(w[0]|0x100)&~0x2000; w[0x895]=w[0x77]; w[0x7f]=0; w[0x79]=0;
    } else if(i.ready_start && !music.requested) {
        w[0]&=~0x2000; w[0x7f]=4; w[0x79]=0;
    }
    return;
error:
#ifdef DOTR_DC_BGM_CHECKED_RESTART
    if(music.requested) music.checked_faulted=true;
#endif
    remember_error(errno);
    (void)dotr_bgm_stop(); /* Preserve a failed stop for the owner to retry. */
}
int dotr_bgm_stop(void) {
    if(!music.bound) return 0;
    music.stop_pending=true;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(retire_bgm_worker()<0) {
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
    fs_close(music.fd); music.fd=FILEHND_INVALID;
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
