#ifndef DOTR_CAMPAIGN_STONE_TEXTURES_H
#define DOTR_CAMPAIGN_STONE_TEXTURES_H

#include <dc/pvr_chunk_binding.h>
#include "model_range.h"

struct dotr_campaign_stone_textures_state;
typedef struct {
    struct dotr_campaign_stone_textures_state *state;
} dotr_campaign_stone_textures_t;

/* Scene-thread operation. Supply an exclusively borrowed 32 KiB aligned
 * scratch until poll reports ready or close finishes. The caller owns the
 * PAL8 bank and its exclusive sampling lifetime across recorded frames. */
int dotr_campaign_stone_textures_begin(dotr_campaign_stone_textures_t *owner, uint32_t medium,
    unsigned bank, void *scratch, size_t capacity, dotr_model_verify_t verify);
int dotr_campaign_stone_textures_poll(dotr_campaign_stone_textures_t *owner, uint32_t medium);

/* Populate a caller-owned texture binding after ready. One model's
 * bindings retain the surface until that model and all its frames retire. */
int dotr_campaign_stone_textures_bind(const dotr_campaign_stone_textures_t *owner,
    uint32_t medium, unsigned slot, unsigned texture, pvr_chunk_texture_binding_t *out);
int dotr_campaign_stone_textures_activate(const dotr_campaign_stone_textures_t *owner,
                                          uint32_t medium, bool retained);

/* Retire the scene's bindings/render loans before close. -EAGAIN means
 * a transport operation still holds scratch. Keep the owner and scratch. */
int dotr_campaign_stone_textures_close(dotr_campaign_stone_textures_t *owner);

#endif
