/* Exact production publisher with controlled disc and G2 ownership edges. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <dc/spu.h>
#include "dreamcast/sfx_bank.h"
#include "dreamcast/sfx_device.h"
static _Alignas(32) uint8_t image[96];
static unsigned used,freed,drops,active,hold_destroy,unknown,refuse;
static spu_transfer_status_t status;
struct spu_transfer_request {int i;}; static struct spu_transfer_request req;
unsigned snd_mem_malloc(size_t n) {assert(n==32);return 0x10000+32*++used;}
void snd_mem_free(unsigned a) {assert(!active && a>=0x10000);++freed;}
int dotr_sfx_read_begin(struct dotr_sfx_read *r,unsigned slot,unsigned member) {
    assert(!r->storage && slot==0 && !member);r->storage=image;r->bytes=sizeof image;return 1;
}
int dotr_sfx_read_poll(struct dotr_sfx_read *r) {return dotr_sfx_bank_open(&r->bank,image,sizeof image);}
int dotr_sfx_read_drop(struct dotr_sfx_read *r) {assert(!active);++drops;memset(r,0,sizeof *r);return 1;}
int spu_memload_async(uintptr_t to,const void *p,size_t n,spu_transfer_method_t m,uint32_t timeout,
                      void (*cb)(spu_transfer_request_t*,const spu_transfer_status_t*,void*),
                      void *ctx,spu_transfer_request_t **out) {
    assert(to==0x10000+32*used && p==image+64 && n==32 && m==SPU_TRANSFER_DMA && timeout && !cb && !ctx);
    assert(!((to | (uintptr_t)p | n) & 31u));
    if(refuse) return -1;
    *out=&req;active=1;return 0;
}
int spu_transfer_get_status(const spu_transfer_request_t *r,spu_transfer_status_t *s) {
    assert(active && r==&req);*s=status;return unknown?-1:0;
}
int spu_transfer_destroy(spu_transfer_request_t *r) {
    assert(active && r==&req);if(hold_destroy)return -1;active=0;return 0;
}
int main(void) {
    memcpy(image,"SFB1",4);image[4]=96;image[8]=image[12]=1;image[40]=64;image[44]=14;
    image[48]=28;memset(image+52,255,4);
    struct dotr_device_sample s;
    refuse=1;
    assert(dotr_sfx_device_begin(0,0,0) && dotr_sfx_device_poll()==-1);
    assert(!active && drops==1 && freed==1 && !dotr_sfx_device_sample(0,0,0,&s));
    refuse=0;
    for(unsigned i=0;i<4;i++) {
        assert(dotr_sfx_device_begin(0,0,0) && !dotr_sfx_device_poll() && active);
        unknown=1;assert(!dotr_sfx_device_poll() && !dotr_sfx_device_clear());unknown=0;
        status=(spu_transfer_status_t){.state=SPU_TRANSFER_RUNNING};
        assert(!dotr_sfx_device_poll() && !dotr_sfx_device_sample(0,0,0,&s));
        status=(spu_transfer_status_t){.state=i==0?SPU_TRANSFER_TIMED_OUT:SPU_TRANSFER_COMPLETE,
             .requested_bytes=32,.completed_bytes=i==1?16:32,.result=i==2?5:0,.callback_pending=1};
        assert(!dotr_sfx_device_poll());status.callback_pending=0;hold_destroy=1;
        assert(!dotr_sfx_device_poll() && active && drops==i+1 && freed==i+1);hold_destroy=0;
        assert(dotr_sfx_device_poll()==(i==3?1:-1) && !active);
        assert(drops==i+2 && freed==(i==3?4:i+2));
    }
    assert(dotr_sfx_device_sample(0,0,0,&s) && s.frames==28 && s.address==0x10000+32*used);
    assert(!dotr_sfx_device_begin(0,0,0) && !dotr_sfx_device_clear());
    puts("SFX upload retirement, failure/retry and generation pin PASS");
}
