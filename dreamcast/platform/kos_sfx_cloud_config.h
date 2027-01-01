#ifndef DOTR_KOS_SFX_CLOUD_CONFIG_H
#define DOTR_KOS_SFX_CLOUD_CONFIG_H

enum {
    CLOUD_FIRST_CUE=0x22, CLOUD_FRAMES=87920, CLOUD_BYTES=CLOUD_FRAMES/2,
    CLOUD_RATE=11016, CLOUD_RING=8192, CLOUD_DRAIN=512, CLOUD_STOP_MS=100,
    /* A restart must confirm both stopped slots, observe the silent
     * successor on each channel and retire it before reusing the ring.
     * Bound that whole handoff separately from a single STOP. */
    CLOUD_RESTART_MS=400
};

#endif
