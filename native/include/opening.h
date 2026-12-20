#ifndef DOTR_OPENING_H
#define DOTR_OPENING_H
#include "resident.h"
/* Only scene 10020's covered 2D narration is admitted. This is local native
 * storage, not a replacement for the complete CampaignWork ABI. */
typedef struct {
    s16 talkStep, talkPage, talkMessage, talkMessageCount;
    s16 unk53A0, unk5380[1][4], unk542C[5];
    s16 cinemaCut[3], cinemaState;
    bool complete;
} opening_state_t;
static inline unsigned opening_bar_height(const opening_state_t *s) {
    return (unsigned)(s->cinemaCut[0]+s->cinemaCut[1]+s->cinemaCut[2]);
}
void opening_init(void);
void opening_resume_map(unsigned faction,unsigned deck,unsigned completed_factions);
void opening_resume_allegiance(unsigned deck,unsigned completed_factions);
void opening_act(unsigned pressed,unsigned held);
const opening_state_t *opening_state(void);
int opening_selftest(void);
#endif
