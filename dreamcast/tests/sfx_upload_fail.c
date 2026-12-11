/* Exact production publisher with controlled disc and G2 ownership edges. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <dc/spu.h>
#include "dreamcast/sfx_bank.h"
#include "dreamcast/sfx_device.h"
enum { WAVE=65536+32, SECTOR=2048, FILE_CAP=WAVE+4096 };
static _Alignas(32) uint8_t image[FILE_CAP], aram[FILE_CAP];
static unsigned used,freed,drops,active,hold_destroy,unknown,refuse,io,step,cold,cold_error;
static unsigned length,start,submitted,largest,requested,short_read,wait_read,refuse_at;
static const unsigned addr=0x20000;
static spu_transfer_status_t status;
struct spu_transfer_request {int i;}; static struct spu_transfer_request req;
unsigned snd_mem_malloc(size_t n) {assert(n==WAVE && !cold); ++used;return addr;}
void snd_mem_free(unsigned a) {assert(!active && a==addr); ++freed;}
int dotr_disc_open(const char *name) { assert(!strcmp(name,"SFX/SYSTEM0.SFB")); return 9; }
int dotr_disc_size(int fd) {assert(fd==9); return length;}
void dotr_disc_close(int fd) {assert(fd==9 && !active && !io); ++drops;}
void *dotr_disc_submit(int fd,unsigned off,void *p,unsigned n) {
    assert(fd==9 && !io && !active && off<=length && n<=length-off && !((uintptr_t)p&31));
    if(off>=start) {assert(!cold && n<=32768); if(n>largest) largest=n;}
    else assert(off==0 && (n==32 || n==80));
    memcpy(p,image+off,n); requested=n; io=1; return &io;
}
int dotr_disc_retire(void *r,unsigned n) {
    assert(r==&io && io && n==requested);
    if(wait_read) return 0;
    io=0; return short_read ? -1 : 1;
}
int dotr_disc_load_wave(int fd,unsigned file,unsigned off,unsigned n,unsigned *dest) {
    assert(cold && fd==9 && file==length && off==SECTOR && n==length-start && !io && !active);
    if(cold_error) return 0;
    memcpy(aram,image+off,n); *dest=addr; ++used; return 1;
}
int spu_memload_async(uintptr_t to,const void *p,size_t n,spu_transfer_method_t m,uint32_t timeout,
                      void (*cb)(spu_transfer_request_t*,const spu_transfer_status_t*,void*),
                      void *ctx,spu_transfer_request_t **out) {
    assert(!cold && to==addr+submitted && !active && !io && m==SPU_TRANSFER_DMA && timeout && !cb && !ctx);
    assert(!((to|(uintptr_t)p|n)&31) && n<=32768 && n==requested);
    ++step; if(refuse && step==refuse_at) return -1;
    memcpy(aram+submitted,p,n); submitted+=n; *out=&req; active=1; return 0;
}
int spu_transfer_get_status(const spu_transfer_request_t *r,spu_transfer_status_t *s) {
    assert(active && r==&req);*s=status;return unknown?-1:0;
}
int spu_transfer_destroy(spu_transfer_request_t *r) {
    assert(active && r==&req);if(hold_destroy)return -1;active=0;return 0;
}
static void word(unsigned off,unsigned value) {
    for(unsigned i=0;i<4;++i) image[off+i]=value>>(8*i);
}
static void make_bank(unsigned version) {
    start=version==2 ? SECTOR : 96;
    length=version==2 ? SECTOR+((WAVE+2047)&~2047u) : start+WAVE;
    memset(image,0,length); memcpy(image,version==2 ? "SFB2" : "SFB1",4);
    word(4,length); word(8,2); word(12,2); image[46]=1;
    word(48,start); word(52,32774); word(56,65548); word(60,~0u);
    word(64,start+32800); word(68,32760); word(72,65520); word(76,0);
    for(unsigned i=0;i<WAVE;++i) image[start+i]=(i*13+i/13)&255;
    submitted=step=largest=0;
}
static int poll(void) {
    if(active) {
        status.requested_bytes=requested;
        status.completed_bytes=requested;
    }
    return dotr_sfx_device_poll();
}
static int finish(void) {
    for(unsigned i=0;i<40;i++) {int s=poll();if(s) return s;}
    assert(0); return 0;
}
int main(void) {
    struct dotr_device_sample sample;
    for(unsigned version=1;version<=2;version++) {
        for(unsigned fail=0;fail<7;fail++) {
            make_bank(version);
            unsigned before=drops;
            cold=0; refuse=0; short_read=0;
            status=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE};
            assert(dotr_sfx_device_begin(0,0,0));
            wait_read=1; assert(!poll() && !dotr_sfx_device_clear()); wait_read=0;
            if(fail==0) {short_read=1; assert(finish()<0); short_read=0;}
            else if(fail==1) {refuse=1; refuse_at=2;assert(finish()<0 && step==2);}
            else {
                while(!active) assert(!poll());
                unknown=1; assert(!poll() && !dotr_sfx_device_clear()); unknown=0;
                status.state=SPU_TRANSFER_RUNNING; assert(!poll());
                status.state=fail==2 ? SPU_TRANSFER_TIMED_OUT : SPU_TRANSFER_COMPLETE;
                status.result=fail==3 ? 5 : 0;
                status.callback_pending=1; assert(!poll() && active);
                status.callback_pending=0; hold_destroy=1; assert(!poll() && active && drops==before);
                hold_destroy=0;
                if(fail==4) {
                    status.completed_bytes=requested-32; status.requested_bytes=requested;
                    assert(dotr_sfx_device_poll()<0);
                } else if(fail==5) {
                    wait_read=1; assert(!poll() && !active && io); wait_read=0;
                    short_read=1; assert(finish()<0); short_read=0;
                } else if(fail==6) {
                    assert(finish()==1 && step==3 && largest==32768 && !memcmp(aram,image+start,WAVE));
                } else assert(finish()<0);
            }
            assert(drops==before+1 && !active && !io);
            assert(dotr_sfx_device_ready(0,0)==(fail==6));
            assert(dotr_sfx_device_clear());
        }
    }
    cold=1; make_bank(2); cold_error=1; assert(dotr_sfx_device_begin_boot() && finish()<0);
    assert(!dotr_sfx_device_ready(0,0) && !step && !largest);
    cold_error=0; assert(dotr_sfx_device_begin_boot() && finish()==1);
    assert(!step && !largest && !memcmp(aram,image+start,WAVE));
    assert(dotr_sfx_device_sample(0,0,1,&sample) && sample.address==addr+32800 &&
           sample.frames==65520 && sample.loop_start==0);
    assert(!dotr_sfx_device_clear() && !dotr_sfx_device_begin_boot() && used==freed+1);
    puts("SFB1/SFB2 bounded live G2, cold G1, refusal, retirement and cue addressing PASS");
}
