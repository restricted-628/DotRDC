/* Optional linker wrappers for diagnosing transport versus admission. */
#include <dc/sound/playback.h>
#include <errno.h>
#include <stdio.h>
int __real_dotr_sfx_stop(int,int);
int __wrap_dotr_sfx_stop(int b,int c) {
    int r=__real_dotr_sfx_stop(b,c);
    printf("voice STOP bank=%d cue=%d ret=%d errno=%d\n",b,c,r,errno); return r;
}
int __real_snd_port_playback_stop(snd_port_t,snd_port_operation_t *);
int __wrap_snd_port_playback_stop(snd_port_t p,snd_port_operation_t *o) {
    int r=__real_snd_port_playback_stop(p,o);
    printf("voice submit STOP port=%lu ret=%d errno=%d\n",(unsigned long)p,r,errno);return r;
}
int __real_snd_port_playback_poll(const snd_port_operation_t *,uint32_t,snd_channel_observation_t *);
int __wrap_snd_port_playback_poll(const snd_port_operation_t *op,uint32_t t,snd_channel_observation_t *o) {
    int r=__real_snd_port_playback_poll(op,t,o);
    if(!r) printf("voice poll op=%lu result=%lu token=%lu attr=%lu key=%lu\n",
        (unsigned long)o->operation,(unsigned long)o->result,(unsigned long)op->token,
        (unsigned long)o->attribution_token,(unsigned long)o->key_on);
    else printf("voice poll failed %d\n",errno);
    return r;
}
int __real_snd_port_playback_consume(const snd_port_operation_t *,uint32_t);
int __wrap_snd_port_playback_consume(const snd_port_operation_t *op,uint32_t t) {
    int r=__real_snd_port_playback_consume(op,t);printf("voice consume %d errno=%d\n",r,errno);return r;
}
