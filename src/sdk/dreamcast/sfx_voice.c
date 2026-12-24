#include "dreamcast/sfx_voice.h"

struct dotr_voice_plan dotr_voice_choose(const struct dotr_voice *p,
        unsigned bank,unsigned cue,const uint8_t policy[6],int once) {
    struct dotr_voice_plan r={-1,0};
    int idle=-1,group=-1,weak=-1,old=-1,old_match=-1;
    unsigned matches=0,limit=policy[3]>>4, exclusion=policy[3]&15;
    unsigned min_priority=policy[2],min_age=UINT16_MAX,match_age=UINT16_MAX;
    for(int i=0;i<DOTR_SFX_PORTS;i++) {
        if(!p[i].used) { if(idle<0) idle=i; continue; }
        if(p[i].bank==bank && p[i].cue==cue) {
            if(once) return (struct dotr_voice_plan){-1,0};
            ++matches;
            if(p[i].age<match_age) { old_match=i; match_age=p[i].age; }
        }
        if(exclusion && exclusion==p[i].group) {
            if(group<0) group=i;
            else r.stop_others|=1u<<i;
        }
        if(p[i].priority<min_priority) { weak=i; min_priority=p[i].priority; }
        if(p[i].age<min_age) { old=i; min_age=p[i].age; }
    }
    if(group>=0) r.target=group;
    else if(limit && matches>=limit) r.target=old_match;
    else r.target=idle>=0 ? idle : weak>=0 ? weak : old;
    return r;
}

uint32_t dotr_voice_stop_mask(const struct dotr_voice *p,int bank,int cue) {
    uint32_t mask=0;
    for(int i=0;i<DOTR_SFX_PORTS;i++) if(p[i].used) {
        if(bank<0 ? (p[i].bank || p[i].cue>3) :
           (p[i].bank==bank && (cue<0 || p[i].cue==cue))) mask|=1u<<i;
    }
    return mask;
}

void dotr_voice_tick(struct dotr_voice *p) {
    for(int i=0;i<DOTR_SFX_PORTS;i++) if(p[i].used && p[i].age) --p[i].age;
}
void dotr_voice_started(struct dotr_voice *p,unsigned bank,unsigned cue,const uint8_t policy[6]) {
    *p=(struct dotr_voice){1,bank,cue,policy[2],policy[3]&15,UINT16_MAX};
}

/* Generate floor(4096 * 2^(fraction/1536)) from rounded Q30 powers of
 * two. Avoid a proprietary table and floating-point rounding on SH-4. */
unsigned dotr_voice_hz(unsigned note,unsigned fine) {
    static const uint32_t powers[]={1074226478,1074711351,1075681754,1077625190,
        1081522600,1089359758,1105204861,1137589835,1205234447,1352829926,1704458901};
    if(note>127 || fine>127) return 0;
    int semis=(int)note-60, octave=(semis>=0?semis:semis-11)/12;
    unsigned frac=(semis-12*octave)*128+fine;
    uint64_t q=1u<<30;
    for(unsigned i=0;frac;i++,frac>>=1) if(frac&1) q=(q*powers[i]+(1u<<29))>>30;
    unsigned pitch=(unsigned)(q>>18);
    pitch=(uint16_t)(octave<0 ? pitch>>-octave : pitch<<octave);
    /* Preserve the bank's quantized tuning grid (including the 11016 Hz
     * loop boundary). KOS takes nearest Hz, never a sound register. */
    unsigned steps=pitch*147u/160u;
    return (steps*375u+16u)>>5;
}
