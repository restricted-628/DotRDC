#ifndef DOTR_SFX_VOICE_H
#define DOTR_SFX_VOICE_H
#include <stdint.h>

#define DOTR_SFX_PORTS 28
struct dotr_voice {
    uint8_t used, bank, cue, priority, group;
    uint16_t age;
};
/* Read-only selection. The caller commits ownership after device admission,
 * never on a failed or deferred START. stop_others excludes the target. */
struct dotr_voice_plan { int target; uint32_t stop_others; };
struct dotr_voice_plan dotr_voice_choose(const struct dotr_voice *ports,
    unsigned bank,unsigned cue,const uint8_t policy[6],int once);
uint32_t dotr_voice_stop_mask(const struct dotr_voice *ports,int bank,int cue);
void dotr_voice_tick(struct dotr_voice *ports);
void dotr_voice_started(struct dotr_voice *p,unsigned bank,unsigned cue,const uint8_t policy[6]);
/* Resolve a bank's authored note directly to the KOS playback rate. */
unsigned dotr_voice_hz(unsigned note,unsigned fine);
#endif
