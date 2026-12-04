#ifdef DOTR_DREAMCAST
#include "dreamcast/save.h"
#include <string.h>

/* Version 1. Compare whole words, including bits in supposedly empty slots.
 * Only exact initializer values are implicit. Literal words stay byte-exact.
 * Fixed little-endian wire format; do not cast an unaligned VMU payload. */
static uint8_t default_byte(unsigned pos) {
    unsigned off=pos-4u; /* unsigned underflow puts the header outside the profile */
    if(off<854u*76u) {
        unsigned lane=off%76;
        return lane<72 && (lane&7)==7 ? 0xc0 : 0;
    }
    /* Empty leader/deck fields are 999; the initialized grid is all 7. */
    if((off>=0xfd88 && off<0xfd92) ||
       (off>=0xfd94 && off<0xfe90 && (off-0xfd94)%0x54<82))
        return (off&1) ? 3 : 0xe7;
    if(off>=0xfea3 && off<0xfea3+245) return 7;
    return off==0xff9c ? 0x3c : 0;
}
static int implicit(const uint8_t *p,unsigned word) {
    for(unsigned k=0;k<4;k++) if(p[k]!=default_byte(word*4+k)) return 0;
    return 1;
}
#define WORDS (DOTR_SAVE_BYTES/4)
static size_t runs(const uint8_t *p,uint8_t *out) {
    size_t n=0;
    for(unsigned i=0;i<WORDS;) {
        unsigned start=i;
        int skip=implicit(p+4*i,i);
        do { ++i; } while(i<WORDS && implicit(p+4*i,i)==skip);
        unsigned count=i-start, tag=count|(skip?0:0x8000);
        if(out) { out[n]=tag; out[n+1]=tag>>8; }
        n+=2;
        if(!skip) {
            if(out) memcpy(out+n,p+4*start,4*count);
            n+=4*count;
        }
    }
    return n;
}
size_t dotr_save_encode(const uint8_t *record,uint8_t *out,size_t cap) {
    if(!record) return 0;
    size_t n=runs(record,NULL);
    int raw=n>=DOTR_SAVE_BYTES;
    size_t need=5+(raw?DOTR_SAVE_BYTES:n);
    if(!out) return need;
    if(cap<need) return 0;
    memcpy(out,"DRS1",4); out[4]=(uint8_t)raw;
    if(raw) memcpy(out+5,record,DOTR_SAVE_BYTES);
    else runs(record,out+5);
    return need;
}
int dotr_save_decode(const uint8_t *p,size_t n,uint8_t *dst) {
    if(!p || !dst || n<5 || n>DOTR_SAVE_MAX || memcmp(p,"DRS1",4)) return 0;
    unsigned raw=p[4]; p+=5; n-=5;
    if(raw==1 && n==DOTR_SAVE_BYTES) { memcpy(dst,p,n); return 1; }
    if(raw) return 0;
    unsigned i=0;
    while(n>=2 && i<WORDS) {
        unsigned tag=p[0]|((unsigned)p[1]<<8), count=tag&0x7fff;
        p+=2; n-=2;
        if(!count || count>WORDS-i) return 0;
        if(tag&0x8000) {
            if(4*count>n) return 0;
            memcpy(dst+i*4,p,4*count); p+=4*count; n-=4*count;
        } else {
            for(unsigned j=i*4;j<(i+count)*4;j++) dst[j]=default_byte(j);
        }
        i+=count;
    }
    return i==WORDS && !n;
}
#endif
