/* Game-native SFB1/SFB2: one cue policy per original ID and one Yamaha stream
 * per distinct source start. Validate once, not in the voice hot path. */
#include "dreamcast/sfx_bank.h"
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static unsigned index16(const uint8_t *p) { return p[0] | (unsigned)p[1]<<8; }

unsigned dotr_sfx_directory_size(const uint8_t *p,unsigned bytes) {
    if(!p || bytes<32 || bytes>2*1024*1024 || (bytes&31) ||
       (memcmp(p,"SFB1",4) && memcmp(p,"SFB2",4)) || word(p+4)!=bytes)
        return 0;
    if(p[3]=='2' && (bytes&2047)) return 0;
    for(unsigned i=16;i<32;i++) if(p[i]) return 0;
    unsigned cues=word(p+8),samples=word(p+12);
    if(!cues || cues>255 || !samples || samples>cues) return 0;
    uint32_t at=32+8*cues+16*samples;
    return at<=bytes ? at : 0;
}

static int directory(struct dotr_sfx_bank *out,const uint8_t *p,unsigned available,
                     unsigned bytes,const uint8_t *const *waves,unsigned pool_index) {
    if(!out || available<32 || available>bytes || (!waves && available!=bytes)) return 0;
    unsigned at;
    if(pool_index) {
        if(!p || !waves || bytes%DOTR_SFX_SECTOR || memcmp(p,"SFA1",4) ||
           word(p+4)!=bytes || word(p+16)!=pool_index-1) return 0;
        for(unsigned i=20;i<32;i++) if(p[i]) return 0;
        unsigned nc=word(p+8), ns=word(p+12);
        if(!ns || ns>nc || nc>255) return 0;
        at=32+8*nc+16*ns;
    } else at=dotr_sfx_directory_size(p,bytes);
    if(!at || at>available) return 0;
    unsigned cues=word(p+8),samples=word(p+12);
    unsigned alignment=pool_index || p[3]=='2' ? DOTR_SFX_SECTOR : 32;
    at=(at+alignment-1)&~(alignment-1);
    for(unsigned i=0;i<cues;i++) if(index16(p+32+8*i+6)>=samples) return 0;
    for(unsigned i=0;i<samples;i++) {
        const uint8_t *s=p+32+8*cues+16*i;
        uint32_t offset=word(s), n=word(s+4), frames=word(s+8), loop=word(s+12);
        at=(at+31)&~31u;
        if(offset>bytes || n>bytes-offset || !frames || frames%28 || n!=frames/2 ||
           (loop!=UINT32_MAX && (loop>=frames || loop%28))) return 0;
        if(pool_index) {
            /* Pool offsets can repeat and go backwards. Limit the *logical*
             * bank separately; never size a RAM allocation from the pool. */
            if(offset<DOTR_SFX_MONSTERS*DOTR_SFX_SECTOR || offset%DOTR_SFX_SECTOR ||
               n>2*1024*1024-at) return 0;
        } else if(offset!=at) return 0;
        at+=n;
    }
    if(!pool_index && ((at+alignment-1)&~(alignment-1))!=bytes) return 0;
    *out=(struct dotr_sfx_bank){p,cues,samples,waves};
    return 1;
}

int dotr_sfx_pool_directory(struct dotr_sfx_bank *out,const uint8_t *p,unsigned bytes,
                            unsigned member,const uint8_t *const *waves) {
    return member<DOTR_SFX_MONSTERS &&
           directory(out,p,DOTR_SFX_SECTOR,bytes,waves,member+1);
}

int dotr_sfx_bank_directory(struct dotr_sfx_bank *out,const uint8_t *p,unsigned available,
                            unsigned bytes,const uint8_t *const *waves) {
    return directory(out,p,available,bytes,waves,0);
}

int dotr_sfx_bank_open(struct dotr_sfx_bank *out,const void *p,uint32_t bytes) {
    return dotr_sfx_bank_directory(out,p,bytes,bytes,NULL);
}

int dotr_sfx_bank_cue(const struct dotr_sfx_bank *bank,unsigned cue,struct dotr_sfx_cue *out) {
    if(!bank || !bank->image || !out || cue>=bank->cues) return 0;
    const uint8_t *p=bank->image, *c=p+32+8*cue;
    unsigned ix=index16(c+6);
    const uint8_t *s=p+32+8*bank->cues+16*ix;
    *out=(struct dotr_sfx_cue){c,bank->waves ? bank->waves[ix] : p+word(s),
                              ix,word(s+4),word(s+8),word(s+12),word(s)};
    return 1;
}

int dotr_sfx_sample_span(const struct dotr_sfx_bank *bank,unsigned sample,unsigned *offset,unsigned *bytes) {
    if(!bank || !bank->image || sample>=bank->samples || !offset || !bytes) return 0;
    const uint8_t *s=bank->image+32+8*bank->cues+16*sample;
    *offset=word(s); *bytes=word(s+4); return 1;
}
