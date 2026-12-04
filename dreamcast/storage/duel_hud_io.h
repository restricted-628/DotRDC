#ifndef DOTR_DUEL_HUD_IO_H
#define DOTR_DUEL_HUD_IO_H

#include "model_range.h"

enum {
    DOTR_DUEL_HUD_CHUNKS = 5,
    DOTR_DUEL_HUD_STAGING_BYTES = DOTR_MODEL_READ_BYTES
};

typedef struct {
    dotr_model_extent_t extent;
    unsigned member;
    uint32_t destination_offset;
} dotr_duel_hud_chunk_t;

/* Member 0 is the paired palette. Members 1 and 2 are PAL8 surfaces from
 * source slots 6 and 7. The chunk order is also the delivery order. */
const dotr_duel_hud_chunk_t *dotr_duel_hud_chunk(unsigned chunk);

/* Use the scene-owned reader and 32-byte-aligned staging. Poll/acquire on
 * the SzFile owner thread outside its pump. Release only after the consumer
 * has finished with the bytes (including upload drain). On failure retain
 * the destination until the request can be discarded. The scene owns medium
 * and presentation generation, publication and render-use retirement. */
int dotr_duel_hud_begin(dotr_model_reader_t *reader, unsigned chunk, void *staging,
                       size_t capacity, dotr_model_verify_t verify, uint32_t *generation);

#endif
