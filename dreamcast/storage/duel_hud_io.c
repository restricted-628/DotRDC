#include "duel_hud_io.h"

#include <errno.h>

#include "duel_hud_chunks.inc"

_Static_assert(sizeof(hud_chunks) / sizeof(hud_chunks[0]) == DOTR_DUEL_HUD_CHUNKS,
               "unexpected duel HUD chunk count");

const dotr_duel_hud_chunk_t *dotr_duel_hud_chunk(unsigned chunk) {
    return chunk < DOTR_DUEL_HUD_CHUNKS ? &hud_chunks[chunk] : NULL;
}

int dotr_duel_hud_begin(dotr_model_reader_t *reader, unsigned chunk, void *staging,
                       size_t capacity, dotr_model_verify_t verify, uint32_t *generation) {
    const dotr_duel_hud_chunk_t *layout = dotr_duel_hud_chunk(chunk);
    if(!layout)
        return -EINVAL;
    return dotr_model_begin(reader, hud_path, hud_package_bytes, &layout->extent,
                            staging, capacity, verify, generation);
}
