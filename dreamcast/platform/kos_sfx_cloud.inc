/* The two SYSTEM0 cloud cues exceed the AICA one-shot loop-end field.
 * Keep their authored Yamaha ADPCM and stream the two centered voices
 * through one checked reservation. The game service thread owns the pair. */
#include <errno.h>
#include "dreamcast/sound_transition.h"
#include "dreamcast/sfx_voice.h"
#include "snd_flycast_pcm16_restart.h"

enum {
    CLOUD_FIRST_CUE=0x22, CLOUD_FRAMES=87920, CLOUD_BYTES=CLOUD_FRAMES/2,
    CLOUD_RATE=11016, CLOUD_RING=8192, CLOUD_DRAIN=512, CLOUD_STOP_MS=100
};

static struct {
    snd_ordinary_pcm16_t *stream;
    enum { CLOUD_IDLE, CLOUD_PLAYING, CLOUD_STOPPING } state;
    int ready, error;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    const uint8_t *encoded[2];
#else
    uint8_t encoded[2][CLOUD_BYTES];
#endif
    uint8_t volume[2];
    uint32_t cursor;
    int predictor[2], step[2];
} cloud;

static void cloud_publish(const struct dotr_sfx_bank *bank,int group) {
    struct dotr_sfx_cue cues[2];
    cloud.ready=0;
    if(group!=0 || !dotr_sfx_bank_cue(bank,CLOUD_FIRST_CUE,&cues[0]) ||
       !dotr_sfx_bank_cue(bank,CLOUD_FIRST_CUE+1,&cues[1]) ||
       cues[0].sample==cues[1].sample) return;

    for(unsigned i=0;i<2;i++) {
        const struct dotr_sfx_cue *cue=&cues[i];
        unsigned pitch=dotr_voice_pitch(cue->policy[5],cue->policy[4]&127);
        if(cue->frames!=CLOUD_FRAMES || cue->bytes!=CLOUD_BYTES ||
           cue->loop_start!=UINT32_MAX || (pitch*48000u+2048u)/4096u!=CLOUD_RATE)
            return;
        unsigned level=((unsigned)cue->policy[0]<<7)|255u;
        if(level>16383) level=16383;
        cloud.volume[i]=(level*255+8191)/16383;
    }
    /* In the pooled build SYSTEM0 already owns both immutable waves.
     * Slot 0 cannot be replaced or shut down until cloud_quiesce succeeds.
     * Never borrow the transfer buffers: poll frees them after publication. */
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    const struct long_source_side *system=&long_sources[LONG_SOURCE_SYSTEM_SIDE];
    if(!system->accepting || system->bank.count<2) return;
    for(unsigned i=0;i<2;i++) {
        const struct long_source_entry *wave=&system->bank.entry[i];
        if(wave->sample!=cues[i].sample || wave->frames!=CLOUD_FRAMES) return;
        cloud.encoded[i]=wave->adpcm;
    }
#else
    for(unsigned i=0;i<2;i++)
        memcpy(cloud.encoded[i],cues[i].adpcm,CLOUD_BYTES);
#endif
    cloud.ready=1;
}

static int cloud_clamp(int value,int low,int high) {
    if(value<low) return low;
    if(value>high) return high;
    return value;
}

static int16_t cloud_decode(unsigned side,uint32_t frame) {
    /* Public-domain YMZ arithmetic credited by KOS utils/wav2adpcm. */
    static const uint16_t steps[]={230,230,230,230,307,409,512,614};
    unsigned code=(cloud.encoded[side][frame/2]>>((frame&1)*4))&15;
    unsigned level=code&7;
    int delta=((1+(int)(2*level))*cloud.step[side])>>3;
    if(delta>INT16_MAX) delta=INT16_MAX;
    cloud.predictor[side]=cloud_clamp(cloud.predictor[side]+(code&8 ? -delta : delta),
                                     INT16_MIN,INT16_MAX);
    cloud.step[side]=cloud_clamp((cloud.step[side]*steps[level])>>8,127,24576);
    return (int16_t)cloud.predictor[side];
}

static int cloud_fill(void *context,int16_t *out,uint32_t frames) {
    (void)context;
    uint32_t real=CLOUD_FRAMES-cloud.cursor;
    if(real>frames) real=frames;
    for(uint32_t i=0;i<real;i++,cloud.cursor++)
        for(unsigned side=0;side<2;side++)
            out[i*2+side]=cloud_decode(side,cloud.cursor);
    return (int)real; /* The checked PCM owner zero-pads the remainder. */
}

static int cloud_fail(void) {
    if(!cloud.error) cloud.error=errno ? errno : EIO;
    errno=cloud.error;
    return -1;
}

static int cloud_retry(void) {
    errno=EAGAIN;
    return 0;
}

int dotr_sfx_cloud_start(void) {
    if(cloud.error) return cloud_fail();
    if(cloud.state!=CLOUD_IDLE || !dotr_sfx_device_ready(0,0))
        return cloud_retry();
    if(!cloud.ready) {
        errno=ENODATA;
        return -1;
    }
    snd_stream_config_t config;
    if(snd_stream_config_init(&config)<0) return -1;
    config.sample_rate=CLOUD_RATE;
    config.channels=2;
    for(unsigned i=0;i<2;i++) {
        config.channel[i].volume=cloud.volume[i];
        config.channel[i].pan=128;
    }
    cloud.cursor=0;
    for(unsigned i=0;i<2;i++) {
        cloud.predictor[i]=0;
        cloud.step[i]=127;
    }
    if(!cloud.stream) {
        /* Use the same game-owned split capacity regardless of which
         * provider opens first. The cloud's own ring remains fixed. */
        if(dotr_sound_stream_init()<0) return -1;
        if(snd_ordinary_pcm16_open(&cloud.stream,&config,CLOUD_RING,cloud_fill,NULL)<0) {
            if(errno==EAGAIN || errno==ETIMEDOUT || errno==ENOSPC || errno==ENOMEM)
                return cloud_retry();
            return -1;
        }
        if(snd_ordinary_pcm16_start(cloud.stream)<0) {
            cloud.state=CLOUD_STOPPING;
            return cloud_fail();
        }
    } else {
        bool attempted;
        if(snd_flycast_pcm16_restart(cloud.stream,&config,cloud_fill,NULL,
                                    CLOUD_STOP_MS,&attempted)<0) {
            if(attempted) {
                cloud.state=CLOUD_STOPPING;
                return cloud_fail();
            }
            if(errno==EAGAIN || errno==ETIMEDOUT || errno==ENOMEM)
                return cloud_retry();
            return cloud_fail();
        }
    }
    cloud.state=CLOUD_PLAYING;
    return 1;
}

int dotr_sfx_cloud_quiesce(void) {
    if(cloud.state==CLOUD_IDLE) return 0;
    cloud.state=CLOUD_STOPPING;
    if(snd_ordinary_pcm16_stop(cloud.stream,CLOUD_STOP_MS)<0) return -1;
    cloud.state=CLOUD_IDLE;
    return 0;
}

void dotr_sfx_cloud_tick(void) {
    if(cloud.state==CLOUD_PLAYING) {
        snd_ordinary_pcm16_status_t status;
        if(snd_ordinary_pcm16_poll(cloud.stream)<0 ||
           snd_ordinary_pcm16_status(cloud.stream,&status)<0) {
            cloud_fail();
            cloud.state=CLOUD_STOPPING;
        } else if(cloud.cursor==CLOUD_FRAMES &&
                  status.frames[0]>=CLOUD_FRAMES+CLOUD_DRAIN &&
                  status.frames[1]>=CLOUD_FRAMES+CLOUD_DRAIN) {
            cloud.state=CLOUD_STOPPING;
        }
    }
    if(cloud.state==CLOUD_STOPPING) dotr_sfx_cloud_quiesce();
}

int dotr_sfx_cloud_error(void) {
    return cloud.error;
}
