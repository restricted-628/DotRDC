#ifndef DOTR_MODEL_SHOT_H
#define DOTR_MODEL_SHOT_H

#include <stdint.h>

/* Two potentially unaligned eight-byte fields in the overlay ABI. These
 * identify a frame-owned snapshot, never a VRAM address or a GS register. */
typedef struct {
    uint32_t serial, slot;
    uint32_t filter, tag;
} dotr_model_shot_key_t;

/* Game thread only. Record synchronously while the overlay's camera is
 * installed. Finish even on invocation failure: some callers return void.
 * Do not retain the key pointer or overlay workspace. */
typedef struct {
    void *context;
    int (*record)(void *context, const dotr_model_shot_key_t *key);
} dotr_model_shot_sink_t;

int dotr_model_shots_begin(const dotr_model_shot_sink_t *sink);
int dotr_model_shots_end(const dotr_model_shot_sink_t *sink);

#endif
