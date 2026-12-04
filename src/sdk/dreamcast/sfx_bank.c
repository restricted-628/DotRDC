/* Game-native SFB1: one cue policy per original ID and one Yamaha stream
 * per distinct source start. Validate once, not in the voice hot path. */
#include "dreamcast/sfx_bank.h"
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static unsigned index16(const uint8_t *p) { return p[0] | (unsigned)p[1]<<8; }

int dotr_sfx_bank_open(struct dotr_sfx_bank *out, const void *data, uint32_t bytes) {
    const uint8_t *p=data;
    if(!out || !p || bytes<32 || (bytes&31) || memcmp(p,"SFB1",4) || word(p+4)!=bytes)
        return 0;
    for(unsigned i=16;i<32;i++) if(p[i]) return 0;
    unsigned cues=word(p+8),samples=word(p+12);
    if(!cues || cues>255 || !samples || samples>cues) return 0;
    uint32_t at=32+8*cues+16*samples;
    if(at>bytes) return 0;
    for(unsigned i=0;i<cues;i++) if(index16(p+32+8*i+6)>=samples) return 0;
    for(unsigned i=0;i<samples;i++) {
        const uint8_t *s=p+32+8*cues+16*i;
        uint32_t offset=word(s), n=word(s+4), frames=word(s+8), loop=word(s+12);
        /* bytes is itself aligned; rounding any at <= bytes cannot wrap. */
        if(offset!=((at+31)&~31u) || offset>bytes || n>bytes-offset ||
           !frames || frames%28 || n!=frames/2 ||
           (loop!=UINT32_MAX && (loop>=frames || loop%28))) return 0;
        at=offset+n;
    }
    if(((at+31)&~31u)!=bytes) return 0;
    *out=(struct dotr_sfx_bank){p,cues,samples};
    return 1;
}

int dotr_sfx_bank_cue(const struct dotr_sfx_bank *bank,unsigned cue,struct dotr_sfx_cue *out) {
    if(!bank || !bank->image || !out || cue>=bank->cues) return 0;
    const uint8_t *p=bank->image, *c=p+32+8*cue;
    unsigned ix=index16(c+6);
    const uint8_t *s=p+32+8*bank->cues+16*ix;
    *out=(struct dotr_sfx_cue){c,p+word(s),ix,word(s+4),word(s+8),word(s+12)};
    return 1;
}
