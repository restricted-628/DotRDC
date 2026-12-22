#ifdef DOTR_DREAMCAST
#include "dreamcast/save.h"
#include <string.h>

enum {
    SAVE_HEADER_BYTES = 4,
    TRUNK_CARDS = 854,
    COPIES_PER_CARD = 9,
    COPY_BYTES = 8,
    CARD_DATA_BYTES = 4,
    CARD_BYTES = COPIES_PER_CARD * COPY_BYTES + CARD_DATA_BYTES,
    TRUNK_END = SAVE_HEADER_BYTES + TRUNK_CARDS * CARD_BYTES,
    PROFILE_OWNER = SAVE_HEADER_BYTES + 0xff98,
    PACKED_PREFIX = 4 + SAVE_HEADER_BYTES + DOTR_SAVE_BYTES - TRUNK_END,
    PACKED_OWNER = 4 + SAVE_HEADER_BYTES + PROFILE_OWNER - TRUNK_END,
    PACKED_ROW = 3 + CARD_DATA_BYTES,
    PACKED_ENTRIES = PACKED_PREFIX + TRUNK_CARDS * PACKED_ROW,
    OWNER_CACHE_SIZE = 32,
    OWNER_LITERAL = 255,
};

#define OWNER_FLAG UINT32_C(0x80000000)
#define EMPTY_SERIAL UINT32_C(0xc0000000)

/* Version 1. Compare whole words, including bits in supposedly empty slots.
 * Only exact initializer values are implicit. Literal words stay byte-exact.
 * Fixed little-endian wire format; do not cast an unaligned VMU payload. */
static uint8_t default_byte(unsigned pos) {
    unsigned off=pos-SAVE_HEADER_BYTES; /* Header positions underflow. */
    if(off<TRUNK_CARDS*CARD_BYTES) {
        unsigned lane=off%CARD_BYTES;
        return lane<COPIES_PER_CARD*COPY_BYTES && (lane&7)==7 ? 0xc0 : 0;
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

static uint32_t load_word(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void store_word(uint8_t *p,uint32_t word) {
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(word>>(8*i));
}

struct owner_cache {
    uint32_t words[OWNER_CACHE_SIZE];
    uint32_t present;
};

static unsigned owner_index(uint32_t word) {
    return (word*UINT32_C(0x9e3779b1)) >> 27;
}

static void remember_owner(struct owner_cache *cache,unsigned index,uint32_t word) {
    cache->words[index]=word;
    cache->present|=UINT32_C(1)<<index;
}

/* DRS3 groups the DRS2 row descriptors before the variable entries.
 * LZ4 can match repeated metadata without random serials breaking every
 * run. Two-bit slot codes and all literal bytes are unchanged. */
static size_t packed_trunk(const uint8_t *record,uint8_t *out) {
    uint32_t self=load_word(record+PROFILE_OWNER) & ~OWNER_FLAG;
    struct owner_cache cache={0};
    size_t n=PACKED_ENTRIES;
    if(out) {
        memcpy(out,"DRS3",4);
        memcpy(out+4,record,SAVE_HEADER_BYTES);
        memcpy(out+4+SAVE_HEADER_BYTES,record+TRUNK_END,DOTR_SAVE_BYTES-TRUNK_END);
    }
    const uint8_t *card=record+SAVE_HEADER_BYTES;
    for(unsigned row=0;row<TRUNK_CARDS;row++,card+=CARD_BYTES) {
        size_t row_start=PACKED_PREFIX+row*PACKED_ROW;
        unsigned codes=0;
        for(unsigned i=0;i<COPIES_PER_CARD;i++) {
            const uint8_t *copy=card+i*COPY_BYTES;
            uint32_t owner=load_word(copy);
            uint32_t serial=load_word(copy+4);
            if(owner==0 && serial==EMPTY_SERIAL) continue;
            unsigned code=3;
            if((owner & ~OWNER_FLAG)==self)
                code=owner & OWNER_FLAG ? 2 : 1;
            codes|=code<<(2*i);
            if(code==3) {
                unsigned index=owner_index(owner);
                if((cache.present & (UINT32_C(1)<<index)) && cache.words[index]==owner) {
                    if(out) out[n]=(uint8_t)index;
                    n++;
                } else {
                    if(out) {
                        out[n]=OWNER_LITERAL;
                        memcpy(out+n+1,copy,4);
                    }
                    n+=5;
                    remember_owner(&cache,index,owner);
                }
            }
            if(out) memcpy(out+n,copy+4,4);
            n+=4;
        }
        if(out) {
            for(unsigned i=0;i<3;i++) out[row_start+i]=(uint8_t)(codes>>(8*i));
            memcpy(out+row_start+3,card+COPIES_PER_CARD*COPY_BYTES,CARD_DATA_BYTES);
        }
    }
    return n;
}

size_t dotr_save_encode(const uint8_t *record,uint8_t *out,size_t cap) {
    if(!record) return 0;
    size_t n=runs(record,NULL);
    int raw=n>=DOTR_SAVE_BYTES;
    size_t need=5+(raw?DOTR_SAVE_BYTES:n);
    if(need>PACKED_ENTRIES) {
        size_t packed=packed_trunk(record,NULL);
        if(packed<need) {
            if(!out) return packed;
            return cap>=packed ? packed_trunk(record,out) : 0;
        }
    }
    if(!out) return need;
    if(cap<need) return 0;
    memcpy(out,"DRS1",4); out[4]=(uint8_t)raw;
    if(raw) memcpy(out+5,record,DOTR_SAVE_BYTES);
    else runs(record,out+5);
    return need;
}

static int record_bytes(const uint8_t *p,unsigned pos,size_t size,
                        uint8_t *dst,const uint8_t *expected) {
    if(expected) return memcmp(p,expected+pos,size)==0;
    memcpy(dst+pos,p,size);
    return 1;
}

static int read_trunk(const uint8_t *p,size_t n,uint8_t *dst,const uint8_t *expected) {
    if(n<PACKED_ENTRIES ||
       !record_bytes(p+4,0,SAVE_HEADER_BYTES,dst,expected) ||
       !record_bytes(p+4+SAVE_HEADER_BYTES,TRUNK_END,DOTR_SAVE_BYTES-TRUNK_END,dst,expected))
        return 0;
    uint32_t self=load_word(p+PACKED_OWNER) & ~OWNER_FLAG;
    struct owner_cache cache={0};
    int split=p[3]=='3';
    p+=PACKED_PREFIX; n-=PACKED_PREFIX;
    const uint8_t *rows=p;
    if(split) {
        p+=TRUNK_CARDS*PACKED_ROW;
        n-=TRUNK_CARDS*PACKED_ROW;
    }
    for(unsigned row=0;row<TRUNK_CARDS;row++) {
        const uint8_t *meta=split ? rows+row*PACKED_ROW : p;
        if(!split) {
            if(n<PACKED_ROW) return 0;
            p+=PACKED_ROW; n-=PACKED_ROW;
        }
        unsigned codes=meta[0]|(unsigned)meta[1]<<8|(unsigned)meta[2]<<16;
        if(codes>>(2*COPIES_PER_CARD)) return 0;
        unsigned card=SAVE_HEADER_BYTES+row*CARD_BYTES;
        if(!record_bytes(meta+3,card+COPIES_PER_CARD*COPY_BYTES,CARD_DATA_BYTES,dst,expected))
            return 0;
        for(unsigned i=0;i<COPIES_PER_CARD;i++,codes>>=2) {
            unsigned code=codes&3;
            uint32_t owner=0, serial=EMPTY_SERIAL;
            if(code) {
                owner=code==2 ? self|OWNER_FLAG : self;
                if(code==3) {
                    if(!n) return 0;
                    unsigned tag=*p++;
                    n--;
                    if(tag==OWNER_LITERAL) {
                        if(n<4) return 0;
                        owner=load_word(p);
                        p+=4; n-=4;
                        remember_owner(&cache,owner_index(owner),owner);
                    } else {
                        if(tag>=OWNER_CACHE_SIZE || !(cache.present & (UINT32_C(1)<<tag)))
                            return 0;
                        owner=cache.words[tag];
                    }
                }
                if(n<4) return 0;
                serial=load_word(p);
                p+=4; n-=4;
            }
            uint8_t copy[COPY_BYTES];
            store_word(copy,owner);
            store_word(copy+4,serial);
            if(!record_bytes(copy,card+i*COPY_BYTES,sizeof(copy),dst,expected))
                return 0;
        }
    }
    return !n;
}

static int read_payload(const uint8_t *p,size_t n,uint8_t *dst,const uint8_t *expected) {
    if(!p || n<4 || n>DOTR_SAVE_MAX) return 0;
    if(!memcmp(p,"DRS2",4) || !memcmp(p,"DRS3",4)) return read_trunk(p,n,dst,expected);
    if(n<5 || memcmp(p,"DRS1",4)) return 0;
    unsigned raw=p[4]; p+=5; n-=5;
    if(raw) {
        if(raw!=1 || n!=DOTR_SAVE_BYTES) return 0;
        if(expected) return memcmp(expected,p,n)==0;
        memcpy(dst,p,n);
        return 1;
    }
    unsigned i=0;
    while(n>=2 && i<WORDS) {
        unsigned tag=p[0]|((unsigned)p[1]<<8), count=tag&0x7fff;
        p+=2; n-=2;
        if(!count || count>WORDS-i) return 0;
        if(tag&0x8000) {
            if(4*count>n) return 0;
            if(expected) {
                if(memcmp(expected+i*4,p,4*count)) return 0;
            } else {
                memcpy(dst+i*4,p,4*count);
            }
            p+=4*count; n-=4*count;
        } else if(expected) {
            for(unsigned j=i*4;j<(i+count)*4;j++)
                if(expected[j]!=default_byte(j)) return 0;
        } else {
            for(unsigned j=i*4;j<(i+count)*4;j++) dst[j]=default_byte(j);
        }
        i+=count;
    }
    return i==WORDS && !n;
}

int dotr_save_decode(const uint8_t *src,size_t length,uint8_t *record) {
    return record && read_payload(src,length,record,NULL);
}

int dotr_save_matches(const uint8_t *src,size_t length,const uint8_t *record) {
    return record && read_payload(src,length,NULL,record);
}
#endif
