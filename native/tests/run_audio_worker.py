#!/usr/bin/env python3
"""Exercise the actual app worker with real PCM files and a controlled AICA shim."""
from math_provider import host_math_flags
import struct, subprocess, sys, tempfile
from pathlib import Path
native=Path(__file__).resolve().parents[1]
out=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='dotr-audio-',dir=out) as folder:
 p=Path(folder);(p/'dc/sound').mkdir(parents=True)
 (p/'kos.h').write_text(r'''
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
typedef int mutex_t;
#define MUTEX_INITIALIZER 0
#define PRIO_DEFAULT 10
static void mutex_lock(mutex_t *m) {(void)m;}
static void mutex_unlock(mutex_t *m) {(void)m;}
typedef struct {int prio;const char *label;} kthread_attr_t;
static void *thd_create_ex(const kthread_attr_t *a,void *(*f)(void *),void *v) {(void)f;(void)v;return a->prio==8?(void *)1:NULL;}
static void thd_sleep(int n) {(void)n;}
static uint64_t timer_us_gettime64(void) {static uint64_t t;return ++t;}
''')
 (p/'malloc.h').write_text('#include <stdlib.h>\nstatic void *memalign(size_t a,size_t n) {return aligned_alloc(a,n);}\n')
 (p/'dc/vblank.h').write_text(r'''
static void (*vblank_callback)(uint32_t,void *);
static int vblank_handler_add(void (*cb)(uint32_t,void *),void *data) {assert(!data);vblank_callback=cb;return 1;}
static int vblank_handler_remove(int h) {assert(h==1);vblank_callback=NULL;return 0;}
''')
 (p/'dc/sound/stream.h').write_text(r'''
#pragma once
#include <stdint.h>
#include <stddef.h>
typedef int snd_stream_hnd_t;
#define SND_STREAM_INVALID -1
#define SND_CHANNEL_UPDATE_VOLUME 1u
typedef struct {unsigned volume,pan;} channel_t;
typedef struct {unsigned sample_rate,channels;channel_t channel[2];} snd_stream_config_t;
typedef struct {unsigned polls,underruns;} snd_stream_status_t;
typedef void *(*cb_t)(snd_stream_hnd_t,int,int *);
static cb_t callback;
static int stopped,stop_failure,updated_volume=-1;
static unsigned char first[16];
static int snd_stream_init_ex(int n,int b) {(void)n;(void)b;return 0;}
static int snd_stream_alloc(cb_t cb,int b) {(void)b;callback=cb;return 0;}
static int snd_stream_config_init(snd_stream_config_t *c) {*c=(snd_stream_config_t){.channels=1,.channel={{255,128},{255,128}}};return 0;}
static int snd_stream_stop_ex(int h,int timeout) {(void)h;(void)timeout;if(stop_failure){errno=ETIMEDOUT;return -1;}++stopped;return 0;}
static int snd_stream_start_ex(int h,const snd_stream_config_t *c) {assert(c->channels==2&&c->sample_rate==24000);int n;void *b=callback(h,16,&n);assert(n==16);memcpy(first,b,16);return 0;}
static int snd_stream_update(int h,const snd_stream_config_t *c,unsigned f) {(void)h;assert(c->channels==2&&f==1&&c->channel[0].volume==c->channel[1].volume);updated_volume=c->channel[0].volume;return 0;}
static int snd_stream_poll_ex(int h) {(void)h;return 0;}
static int snd_stream_get_status(int h,snd_stream_status_t *s) {(void)h;*s=(snd_stream_status_t){1,0};return 0;}
''')
 (p/'dc/sound/sfxmgr.h').write_text('typedef unsigned sfxhnd_t;\nstatic unsigned snd_sfx_load(const char *p) {(void)p;return 1;}\nstatic int sfx_calls;\nstatic int snd_sfx_play(unsigned h,unsigned v,unsigned p) {(void)h;(void)v;(void)p;if(++sfx_calls==1){errno=EAGAIN;return -1;}return 2;}\n')
 (p/'audio_assets.h').write_text('static const struct {int bank,id;unsigned volume;const char *path;} audio_assets[]={{0,0,255,"sfx"}};\n')
 for id,frames,start,end in ((0,10,2,8),(1,20000,0,0)):
  data=struct.pack('<4I',frames*4,frames,start,end).ljust(2048,b'\0')+b''.join(struct.pack('<I',i) for i in range(frames))
  (p/f'{id:04d}.pcm').write_bytes(data)
 (p/'0002.pcm').write_bytes(b'bad')
 test=r'''
#include <assert.h>
#include <errno.h>
#include <string.h>
#define DOTR_AUDIO_ROOT "."
#include "SOURCE"
static unsigned sample(const unsigned char *p) {return le32(p);}
int main(void) {
 audio_init();assert(ready&&!audio_music_busy());
 audio_music(0,0);audio_effect(0,0);audio_music(1,0);
 assert(audio_music_busy()&&pending_music==2);
 worker_step();assert(audio_music_busy()&&pending_music==1&&prepared.id==0);
 worker_step();assert(audio_music_busy()&&pending_music==1&&sfx_calls==2);
 worker_step();assert(!audio_music_busy()&&prepared.id==1);
 /* Rejected queue entries must not leave the readiness gate permanently busy. */
 for(unsigned i=0;i<128;++i)audio_effect(0,0);
 audio_music(0,1);assert(!audio_music_busy());
 for(unsigned i=0;i<128;++i)worker_step();
 audio_music(2,1);assert(audio_music_busy());worker_step();assert(!audio_music_busy()&&current==-1);

 music(0,1);assert(current==0&&sample(first)==0&&sample(first+12)==3);
 int n;unsigned char *data=refill(stream,64,&n);assert(n==64);
 for(unsigned i=0;i<16;++i) {unsigned position=i+4;unsigned expected=position<8?position:2+(position-8)%6;assert(sample(data+4*i)==expected);}
 int before=stopped;music(1,0);assert(current==0&&prepared.id==1&&fading&&stopped==before);
 /* Arbitrary render progress cannot advance the sound fade. */
 for(unsigned i=0;i<1000;++i)audio_frame();service_audio();assert(current==0&&volume==255);
 for(unsigned i=1;i<=127;++i) {
  vblank_callback(0,NULL);service_audio();
  assert(current==0&&volume==(0x7fffu-i*256u)*255u/0x7fffu);
 }
 assert(updated_volume==1);vblank_callback(0,NULL);service_audio();
 assert(current==-1&&stopped==before+1&&prepared.file);
 music(1,1);assert(current==1&&sample(first)==0&&sample(first+12)==3);
 data=refill(stream,70000,&n);assert(n==70000);
 for(unsigned i=0;i<17500;++i)assert(sample(data+i*4)==i+4);
 data=refill(stream,131072,&n);assert(n==(20000-17504)*4);
 assert(sample(data)==17504);assert(!refill(stream,16,&n)&&n==0);
 music(2,1);assert(current==1&&!prepared.file);
 music(0,0);assert(fading&&prepared.id==0);music(1,1);assert(!fading&&current==1&&volume==255);
 /* Catch up a stalled worker, including unsigned VBlank counter wrap. */
 sound_clock=UINT32_MAX-20;music(0,0);before=stopped;
 for(unsigned i=0;i<64;++i)vblank_callback(0,NULL);
 service_audio();assert(current==1&&volume==127);
 for(unsigned i=0;i<96;++i)vblank_callback(0,NULL);
 service_audio();assert(current==-1&&stopped==before+1&&prepared.file);
 service_audio();assert(stopped==before+1);
 music(1,1);music(0,0);
 FILE *retained=playing.file;unsigned char *prefix=playing.prefix;stop_failure=1;
 music(-1,0);assert(failed&&playing.file==retained&&playing.prefix==prefix&&prepared.file&&current==1);
 close_track(&playing);close_track(&prepared);free(playing.prefix);free(prepared.prefix);free(buffer);
 puts("DOTR AUDIO HOST PASS queue_readiness=1 failed_load_releases_gate=1 full_queue_no_phantom_pending=1 preload_no_cut=1 fade_128_vblanks=1 render_independent=1 clock_wrap=1 service_catchup=1 loop_exact=1 prefix_file_boundary=1 malformed_retains_current=1 failed_stop_retains_resources=1 stereo_update=1");
}
'''.replace('SOURCE',str(native/'src/audio.c'))
 (p/'test.c').write_text(test)
 subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(p),'-I'+str(native/'include'),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],cwd=p,check=True)
