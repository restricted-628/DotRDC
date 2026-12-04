/* Memory-card helper (RhMemCard_*). */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/scanout.h"
#endif

/* Starts the memory card system (nothing to do here). */
s32 RhMemCard_Init(void) {
#ifdef DOTR_DREAMCAST
    return dotr_card_service_ready();
#else
    func_00193808();
    return 1;
#endif
}

/* Ends the memory card system. */
s32 RhMemCard_Term(void) {
#ifdef DOTR_DREAMCAST
    extern int dotr_card_service_end(void);
    return dotr_card_service_end();
#else
    return 1;
#endif
}

/* The memory card system's per-frame work. */
s32 RhMemCard_Act(void) {
    return 1;
}
