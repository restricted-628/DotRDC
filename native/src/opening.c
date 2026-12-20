/* Native admission of Taku_Camp_Event(10020), TEXT_PICK and speaker-1
 * TEXT_SHOW. The generated block preserves the recovered fade/slide logic.
 * Native scene/camera/C400 continue after narration; BGM and dialogue beyond
 * the opening remain separate. */
#include "opening.h"
#include "campaign_scene.h"
#include "campaign_deck.h"
#include "dialogue.h"
#include <string.h>
static opening_state_t state;
static void opening_pick(void) {
    if(state.talkPage == 10) ++state.talkPage;
    state.talkMessageCount = 15;
    state.talkMessage = state.talkPage + 0x7ec;
    platform_event("OPENING_PAGE", state.talkPage);
}
void opening_init(void) {
    campaign_deck_set_reincarnation_count(0);
    memset(&state, 0, sizeof(state));
    /* tkcamp init calls CINEMA_Init(3): completely closed until event0. */
    state.cinemaCut[0]=state.cinemaCut[1]=64;state.cinemaCut[2]=116;
    campaign_scene_init();
    dialogue_init();
    platform_event("OPENING_SCENE", 10020);
}
const opening_state_t *opening_state(void) { return &state; }
void opening_resume_map(unsigned faction,unsigned deck,unsigned completed_factions) {
    campaign_scene_map_entry();
    state=(opening_state_t){.complete=true};
    dialogue_resume_map(faction,deck,completed_factions);
}
void opening_resume_allegiance(unsigned deck,unsigned completed_factions) {
    campaign_scene_resume_allegiance();
    state=(opening_state_t){.complete=true};
    dialogue_resume_allegiance(deck,completed_factions);
}
void opening_act(unsigned pressed,unsigned held) {
    opening_state_t *w = &state;
    campaign_scene_tick(w->complete);
    if(w->complete) {dialogue_act(pressed,held);return;}
    /* Event10020 starts only after SzGame's loading and incoming fade retire.
     * CINEMA mode2 keeps cuts0/1 at64 and retracts cut2 by8 each update. */
    if(w->cinemaState==0) {w->cinemaState=1;platform_music(24,1);}
    if(w->cinemaState==1) {
        w->cinemaCut[2]=w->cinemaCut[2]>8?w->cinemaCut[2]-8:0;
        if(!w->cinemaCut[2])w->cinemaState=2;
        return;
    }
    if(w->talkStep == 0) {
        w->talkStep = 1; w->talkPage = 1; opening_pick();
    }
    /* Retail input advances only a fully revealed page. */
    if((pressed & DOTR_CONFIRM) && w->talkStep == 4) {
        w->talkStep = 5;
        SzSound_PlaySE(0, 2);
    }
    int j, flagA = 0;
#include "opening_logic.inc"
    if(w->talkStep == 12) {
        w->complete = true;
        platform_event("OPENING_NARRATION_COMPLETE", 10020);
    }
}
