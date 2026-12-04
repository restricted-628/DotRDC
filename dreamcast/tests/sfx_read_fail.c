/* Host fault injection for the real disc owner and byte decoder. */
#include "dreamcast/sfx_bank.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static unsigned char image[128]; /* cue and sample descriptors end at 56; payload at 64 */
static int open_ok=1, length=96, submit_ok=1, result=1, opens, closes, active;
int dotr_disc_open(const char *name) {
    assert(strcmp(name,"SFX/M012.SFB")==0 && !active); ++opens; return open_ok?10:-1;
}
int dotr_disc_size(int fd) { assert(fd==10);return length; }
void dotr_disc_close(int fd) { assert(fd==10 && !active);++closes; }
void *dotr_disc_submit(int fd,unsigned off,void *dst,unsigned bytes) {
    assert(fd==10 && !off && bytes==(unsigned)length && !((uintptr_t)dst&31));
    if(!submit_ok) return NULL;
    memcpy(dst,image,bytes); active=1;return &active;
}
int dotr_disc_retire(void *p,unsigned n) {
    assert(p==&active && active && n==(unsigned)length);
    if(result) active=0;
    return result;
}
int main(void) {
    struct dotr_sfx_read r={0};
    memcpy(image,"SFB1",4);image[4]=96;image[8]=image[12]=1;
    image[40]=64;image[44]=14;image[48]=28;memset(image+52,255,4);
    assert(!dotr_sfx_read_begin(&r,0,12) && !opens);
    open_ok=0;assert(!dotr_sfx_read_begin(&r,2,12) && !closes);
    open_ok=1;length=95;assert(!dotr_sfx_read_begin(&r,3,12) && closes==1);
    length=96;submit_ok=0;assert(!dotr_sfx_read_begin(&r,2,12) && closes==2);
    submit_ok=1;result=0;assert(dotr_sfx_read_begin(&r,2,12));
    assert(!dotr_sfx_read_poll(&r) && !r.bank.image && !dotr_sfx_read_drop(&r));
    assert(!dotr_sfx_read_begin(&r,3,12) && active);
    result=-1;assert(dotr_sfx_read_poll(&r)<0 && !r.storage && closes==3);
    result=1;
    const unsigned offsets[]={0,4,8,12,16,38,40,44,48,52,55};
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++) {
        image[offsets[i]]^=1;
        assert(dotr_sfx_read_begin(&r,2,12) && dotr_sfx_read_poll(&r)<0 && !r.storage);
        image[offsets[i]]^=1;
    }
    assert(dotr_sfx_read_begin(&r,2,12) && dotr_sfx_read_poll(&r)==1);
    struct dotr_sfx_cue c={0};
    assert(dotr_sfx_bank_cue(&r.bank,0,&c) && c.frames==28 && c.bytes==14 &&
           c.loop_start==UINT32_MAX && c.adpcm==r.storage+64 && !c.sample);
    assert(dotr_sfx_read_drop(&r) && !r.storage && dotr_sfx_read_poll(&r)<0);
    puts("SFX read rejection, retained pending ownership and retry PASS");
}
