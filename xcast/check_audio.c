/* Standalone Dreamcast regression for concurrent BGM, SYSTEM0 and a managed
 * effect. Use silent samples so no disc or original assets are needed. */
#include <kos.h>
#include "snd_pcm16_restart.h"
#include "../dreamcast/platform/kos_sfx_cloud_config.h"

KOS_INIT_FLAGS(INIT_IRQ | INIT_FS_PTY | INIT_FS_NULL | INIT_CONTROLLER |
               INIT_VMU | INIT_CDROM | INIT_NO_DCLOAD);

#define CHECK(expr) do { if(!(expr)) { \
    printf("AUDIO FAIL line=%d errno=%d %s\n", __LINE__, errno, #expr); \
    return 1; \
} } while(0)

enum { MUSIC, CLOUD, STREAMS, CYCLES=64 };

static int silence(void *context, int16_t *output, uint32_t frames) {
    (void)context;
    (void)output;
    (void)frames;
    return 0; /* KOS pads short reads with zeroes. */
}

int main(void) {
    CHECK(snd_stream_init_ex(2,40960)==0);
    snd_port_t port;
    CHECK(snd_port_reserve(1,&port)==0);
    CHECK(snd_port_playback_attach(port)==0);
    snd_channel_config_t c;
    CHECK(snd_channel_config_init(&c)==0);
    c.sample_address=snd_mem_malloc(8192);
    CHECK(c.sample_address);
    spu_memset(c.sample_address,0,8192);
    c.sample_count=c.loop_end=4096;
    c.sample_rate=22050;
    c.loop_enabled=true;

    snd_stream_config_t cfg[STREAMS];
    snd_ordinary_pcm16_t *pcm[STREAMS];
    uint32_t worst[STREAMS]={0};
    for(int j=0;j<STREAMS;j++) {
        CHECK(snd_stream_config_init(&cfg[j])==0);
        cfg[j].channels=2;
        cfg[j].sample_rate=j==CLOUD ? CLOUD_RATE : 24000;
        uint32_t frames=j==CLOUD ? CLOUD_RING : 16384;
        CHECK(snd_ordinary_pcm16_open(&pcm[j],&cfg[j],frames,silence,NULL)==0);
        CHECK(snd_ordinary_pcm16_start(pcm[j])==0);
    }
    for(int i=0;i<CYCLES;i++) {
        thd_sleep(12);
        CHECK(snd_ordinary_pcm16_poll(pcm[MUSIC])==0);
        CHECK(snd_ordinary_pcm16_poll(pcm[CLOUD])==0);
        snd_port_operation_t op;
        snd_channel_observation_t obs;
        snd_port_playback_state_t old,parked;
        c.format=i%2 ? SND_CHANNEL_SAMPLE_ADPCM : SND_CHANNEL_SAMPLE_PCM16;
        CHECK(snd_port_playback_start(port,&c,0,&op)==1);
        CHECK(snd_port_playback_poll(&op,100,&obs)==0);
        CHECK(snd_port_playback_consume(&op,100)==0);
        CHECK(snd_port_playback_get_state(port,100,&old)==0);
        CHECK(snd_pcm16_park_port(&old,100,&parked)<0 && errno==EINVAL);
        CHECK(snd_port_playback_stop(port,&op)==0);
        CHECK(snd_port_playback_poll(&op,100,&obs)==0);
        CHECK(snd_port_playback_consume(&op,100)==0);
        CHECK(snd_port_playback_get_state(port,100,&old)==0);
        CHECK(snd_pcm16_park_port(&old,100,&parked)==0);
        CHECK(parked.start_token>old.command_token && !parked.key_on);
        CHECK(parked.state==SND_PLAYBACK_STOPPED && parked.channel==old.channel);
        CHECK(snd_pcm16_park_port(&old,100,&parked)<0 && errno==ESTALE);

        /* Reverse the restart order each cycle. The peer stays live. */
        for(int k=0;k<STREAMS;k++) {
            int j=(i+k)%STREAMS;
            uint32_t timeout=j==CLOUD ? CLOUD_RESTART_MS : 1000;
            CHECK(snd_ordinary_pcm16_stop(pcm[j],j==CLOUD ? CLOUD_STOP_MS : 1000)==0);
            if(j==MUSIC) cfg[j].sample_rate=i%2 ? 24000 : 22050;
            bool attempted=false;
            uint64_t t=timer_ms_gettime64();
            int rc=snd_ordinary_pcm16_restart(pcm[j],&cfg[j],silence,NULL,timeout,&attempted);
            if(rc<0 || !attempted) {
                printf("AUDIO FAIL cycle=%d stream=%d attempted=%d errno=%d\n",i,j,attempted,errno);
                return 1;
            }
            uint32_t elapsed=timer_ms_gettime64()-t;
            if(elapsed>worst[j]) worst[j]=elapsed;
            CHECK(snd_ordinary_pcm16_poll(pcm[1-j])==0);
        }
    }
    CHECK(snd_ordinary_pcm16_stop(pcm[CLOUD],CLOUD_STOP_MS)==0);
    CHECK(snd_ordinary_pcm16_stop(pcm[MUSIC],1000)==0);
    printf("AUDIO PASS cycles=%d max restart ms music=%lu cloud=%lu\n",CYCLES,
           (unsigned long)worst[MUSIC],(unsigned long)worst[CLOUD]);
    thd_sleep(400);
    return 0;
}
