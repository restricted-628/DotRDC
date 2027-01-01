/* Battle events (SzEvent_*). */

#include "common.h"

/* Starts event scene `scene`: which models draw, the light. */
void SzEvent_Init(s32 scene) {
    s32 i;

    SzView_SetStraightLight(0, 9, 1);
    i = 0;
    do {
        SzModel_SetDrawFlag(i, 0);
        i += 1;
    } while (i < 0x54);
    i = 0;
    do {
        SzModel_SetDrawFlag(i + 0x22, 1);
        i += 1;
    } while (i < 0x28);
    i = 0;
    do {
        SzModel_SetDrawFlag(i + 0x1E, 1);
        i += 1;
    } while (i < 2);
    if (scene != eventLoadedScene) {
        eventLoadedScene = scene;
    }
}


/* Ends the event scene (nothing to do). */
void SzEvent_Term(void) {

}
