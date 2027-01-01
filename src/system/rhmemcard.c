/* Memory-card helper (RhMemCard_*). */

#include "common.h"
#include "dreamcast/scanout.h"

/* Starts the memory card system (nothing to do here). */
s32 RhMemCard_Init(void) {
    return dotr_card_service_ready();
}

/* Ends the memory card system. */
s32 RhMemCard_Term(void) {
    extern int dotr_card_service_end(void);
    return dotr_card_service_end();
}

/* The memory card system's per-frame work. */
s32 RhMemCard_Act(void) {
    return 1;
}
