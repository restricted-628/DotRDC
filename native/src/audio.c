/* One KOS worker owns stream, file, prefetch and SFX lifetimes. */
#include <kos.h>
#include <errno.h>
#include <dc/sound/stream.h>
#include <dc/sound/sfxmgr.h>
#include <dc/vblank.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include "audio.h"
#include "audio_assets.h"
#ifndef DOTR_AUDIO_ROOT
#define DOTR_AUDIO_ROOT "/cd/audio"
#endif
#define PREFIX_BYTES 65536u
static mutex_t lock=MUTEX_INITIALIZER;
static struct command {int type,a,b;} queue[128];
static unsigned head,tail,frame_clock,pending_music;
/* Resident IRQ owner: only the aligned counter is touched in interrupt
 * context. File I/O, volume commands and stream retirement stay on worker.
 * Native output VBlank replaces the retail IOP VBlank, independently of
 * how many game frames or PVR scenes finish in that interval. */
static volatile uint32_t sound_clock;
static void audio_vblank(uint32_t event,void *data) {
    (void)event;(void)data;++sound_clock;
}
static struct track {
    FILE *file;
    unsigned char *prefix;
    uint32_t position,frames,loop_start,loop_end;
    size_t prefix_size,prefix_used;
    int id;
} playing,prepared;
static unsigned char *buffer;
static snd_stream_hnd_t stream=SND_STREAM_INVALID;
static sfxhnd_t effects[sizeof(audio_assets)/sizeof(*audio_assets)];
static int current=-1;
static bool failed,ready,fading;
static unsigned fade_frame,volume=255;
static uint64_t refill_us_max,poll_gap_us_max,last_poll,last_report;
static uint32_t le32(const unsigned char *p) {return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void enqueue(int type,int a,int b) {
    if(!ready)return;
    mutex_lock(&lock);
    if(head-tail<128) {
        queue[head++%128]=(struct command){type,a,b};
        if(type==0)++pending_music;
    }
    else printf("DOTR AUDIO queue overflow\n");
    mutex_unlock(&lock);
}
/* Pending includes the in-flight command until file preparation, stream
 * startup (and its initial refill) or retirement has returned on the owner. */
bool audio_music_busy(void) {
    mutex_lock(&lock);bool busy=pending_music!=0;mutex_unlock(&lock);return busy;
}
void audio_music(int id,int play) {enqueue(0,id,play);}
void audio_effect(int bank,int id) {enqueue(1,bank,id);}
void audio_frame(void) {mutex_lock(&lock);++frame_clock;mutex_unlock(&lock);}
static uint32_t audio_clock(void) {return sound_clock;}
static void close_track(struct track *t) {
    if(t->file)fclose(t->file);
    unsigned char *prefix=t->prefix;memset(t,0,sizeof(*t));t->prefix=prefix;t->id=-1;
}
static bool prepare_track(int id) {
    if(prepared.file&&prepared.id==id)return true;
    close_track(&prepared);
    char path[96];snprintf(path,sizeof(path),DOTR_AUDIO_ROOT "/%04d.pcm",id);
    FILE *f=fopen(path,"rb");if(!f){perror(path);return false;}
    prepared.file=f;unsigned char header[16];
    if(fread(header,1,16,f)!=16)goto invalid;
    prepared.frames=le32(header+4);prepared.loop_start=le32(header+8);prepared.loop_end=le32(header+12);
    if(prepared.frames>0x1fffffff||le32(header)!=prepared.frames*4||prepared.loop_start>prepared.loop_end||prepared.loop_end>prepared.frames)goto invalid;
    if(fseek(f,0,SEEK_END)||ftell(f)<0x800L+4L*(long)prepared.frames||fseek(f,0x800,SEEK_SET))goto invalid;
    size_t bytes=prepared.frames*4;if(bytes>PREFIX_BYTES)bytes=PREFIX_BYTES;
    if(fread(prepared.prefix,1,bytes,f)!=bytes)goto invalid;
    prepared.prefix_size=bytes;prepared.id=id;return true;
invalid:
    printf("DOTR AUDIO invalid PCM %d\n",id);close_track(&prepared);return false;
}
static void *refill(snd_stream_hnd_t h,int requested,int *received) {
    (void)h;unsigned done=0;uint64_t start=timer_us_gettime64();
    unsigned wanted=requested>0?(unsigned)requested:0;if(wanted>131072)wanted=131072;wanted&=~3u;
    struct track *t=&playing;
    while(t->file&&done<wanted) {
        uint32_t end=t->loop_end>t->loop_start?t->loop_end:t->frames;
        if(t->position==end) {
            if(t->loop_end<=t->loop_start)break;
            if(fseek(t->file,0x800L+4L*t->loop_start,SEEK_SET))break;
            t->position=t->loop_start;t->prefix_used=t->prefix_size;
        }
        unsigned count=(wanted-done)/4;if(count>end-t->position)count=end-t->position;
        if(t->prefix_used<t->prefix_size) {
            size_t available=(t->prefix_size-t->prefix_used)/4;if(count>available)count=available;
            memcpy(buffer+done,t->prefix+t->prefix_used,count*4);t->prefix_used+=count*4;
            t->position+=count;done+=count*4;
        } else {
            size_t got=fread(buffer+done,4,count,t->file);t->position+=got;done+=got*4;
            if(got!=count)break;
        }
    }
    uint64_t elapsed=timer_us_gettime64()-start;if(elapsed>refill_us_max)refill_us_max=elapsed;
    *received=done;return done?buffer:NULL;
}
static void set_volume(unsigned value) {
    if(value==volume)return;
    snd_stream_config_t config;snd_stream_config_init(&config);
    config.channels=2;config.sample_rate=24000;
    config.channel[0].volume=config.channel[1].volume=value;
    if(snd_stream_update(stream,&config,SND_CHANNEL_UPDATE_VOLUME)<0) {perror("DOTR AUDIO volume");return;}
    volume=value;
}
static bool stop_music(void) {
    /* AICA's queue and coherent status reads can ask the owner to retry.
     * Keep the current callbacks and track until stop proves retirement. */
    for(unsigned attempt=0;attempt<6;++attempt) {
        if(snd_stream_stop_ex(stream,1000)==0) {
            close_track(&playing);current=-1;fading=false;return true;
        }
        if(errno!=EAGAIN||attempt==5)break;
        thd_sleep(10);
    }
    perror("DOTR AUDIO stop retained");failed=true;return false;
}
static void music(int id,int play) {
    if(failed)return;
    if(id<0) {if(stop_music())close_track(&prepared);return;}
    if(!play) {
        /* KCEJEAST SD_vFadeOutAutoDMA stores -0x100 as a gain step;
         * SD_vAutoDMAVolumeHandler applies it once per IOP VBlank.
         * Full 0x7fff gain reaches silence after 128 updates, not 256
         * rendered frames. Preserve the preloaded next track at silence. */
        if(current>=0&&!fading) {fade_frame=audio_clock();fading=true;}
        if(prepare_track(id))printf("DOTR AUDIO PREPARED %d prefix_bytes=%lu fade_step=256 fade_updates=128\n",id,(unsigned long)prepared.prefix_size);
        return;
    }
    if(id==current) {fading=false;set_volume(255);return;}
    if(!prepare_track(id))return;
    if(!stop_music())return;
    struct track spare=playing;playing=prepared;prepared=spare;
    snd_stream_config_t config;snd_stream_config_init(&config);
    config.sample_rate=24000;config.channels=2;
    config.channel[0].pan=0;config.channel[1].pan=255;
    if(snd_stream_start_ex(stream,&config)<0){perror("DOTR AUDIO start retained");failed=true;return;}
    current=id;volume=255;last_poll=0;last_report=timer_us_gettime64();poll_gap_us_max=refill_us_max=0;
    printf("DOTR AUDIO BGM %d 24000 Hz stereo\n",id);
}
static void service_audio(void) {
    if(current<0||failed)return;
    uint64_t now=timer_us_gettime64();
    if(last_poll&&now-last_poll>poll_gap_us_max)poll_gap_us_max=now-last_poll;
    last_poll=now;
    if(snd_stream_poll_ex(stream)<0&&errno!=ENODATA){perror("DOTR AUDIO poll retained");failed=true;return;}
    if(fading) {
        unsigned elapsed=audio_clock()-fade_frame;
        if(elapsed>=128) {stop_music();return;}
        set_volume((0x7fffu-0x100u*elapsed)*255u/0x7fffu);
    }
    if(now-last_report>=10000000) {
        snd_stream_status_t status;
        if(snd_stream_get_status(stream,&status)==0)
            printf("DOTR AUDIO SERVICE bgm=%d polls=%lu underruns=%lu max_poll_gap_us=%llu max_refill_us=%llu\n",current,(unsigned long)status.polls,(unsigned long)status.underruns,(unsigned long long)poll_gap_us_max,(unsigned long long)refill_us_max);
        last_report=now;poll_gap_us_max=refill_us_max=0;
    }
}
static void worker_step(void) {
    service_audio();
    struct command c;bool have=false;
    mutex_lock(&lock);if(tail!=head){c=queue[tail++%128];have=true;}mutex_unlock(&lock);
    if(have) {
        if(c.type==0) {
            music(c.a,c.b);
            mutex_lock(&lock);--pending_music;mutex_unlock(&lock);
        } else {
            for(unsigned i=0;i<sizeof(effects)/sizeof(*effects);++i) {
                if(audio_assets[i].bank!=c.a||audio_assets[i].id!=c.b||!effects[i])continue;
                for(unsigned attempt=0;attempt<3;++attempt) {
                    int channel=snd_sfx_play(effects[i],audio_assets[i].volume,128);
                    if(channel>=0)break;
                    if(errno!=EAGAIN||attempt==2) {
                        printf("DOTR AUDIO SFX submit failed bank=%d id=%d errno=%d\n",c.a,c.b,errno);
                        break;
                    }
                    /* EAGAIN means no command was published to the AICA queue. */
                    thd_sleep(1);
                }
                break;
            }
        }
    }
}
static void *worker(void *unused) {
    (void)unused;
    for(;;) {worker_step();thd_sleep(10);}
    return NULL;
}
void audio_init(void) {
    buffer=memalign(32,131072);playing.prefix=memalign(32,PREFIX_BYTES);prepared.prefix=memalign(32,PREFIX_BYTES);
    if(!buffer||!playing.prefix||!prepared.prefix)return;
    if(snd_stream_init_ex(2,65536)<0){perror("DOTR AUDIO init");return;}
    stream=snd_stream_alloc(refill,65536);if(stream==SND_STREAM_INVALID)return;
    unsigned loaded=0;
    for(unsigned i=0;i<sizeof(effects)/sizeof(*effects);++i) {
        effects[i]=snd_sfx_load(audio_assets[i].path);
        if(!effects[i])printf("DOTR AUDIO missing %s\n",audio_assets[i].path);
        else ++loaded;
    }
    printf("DOTR AUDIO SFX resident=%u/%u\n",loaded,(unsigned)(sizeof(effects)/sizeof(*effects)));
    const kthread_attr_t attr={.prio=PRIO_DEFAULT-2,.label="dotr-audio"};
    int vblank=vblank_handler_add(audio_vblank,NULL);
    if(vblank<0){perror("DOTR AUDIO clock");return;}
    ready=thd_create_ex(&attr,worker,NULL)!=NULL;
    if(!ready)vblank_handler_remove(vblank);
}
