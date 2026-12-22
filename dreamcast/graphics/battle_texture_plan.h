#ifndef DOTR_BATTLE_TEXTURE_PLAN_H
#define DOTR_BATTLE_TEXTURE_PLAN_H
#include "model_range.h"

/* Generated, immutable tables. Only the chosen table is linked. Texture
 * bands can go to final VRAM; palette points to a separate CPU-read extent.
 * Compact VQ binds 256-index_base entries, using the SDK sampling address. */
enum { DOTR_BTX_1555, DOTR_BTX_VQ1555, DOTR_BTX_PAL8 };
typedef struct {
    uint16_t width, height, authored_w, authored_h, uploaded_w, uploaded_h, sampler_w, sampler_h;
    uint16_t first_band, palette; /* UINT16_MAX = no palette */
    uint8_t bands, format, index_base;
} dotr_battle_image_t;
typedef struct { uint16_t first; uint8_t mask; } dotr_battle_slots_t;

typedef struct {
    const dotr_model_extent_t *extents;
    const dotr_battle_image_t *images;
    const dotr_battle_slots_t *models;
    const uint8_t *bindings;
    uint32_t package_bytes;
    unsigned extent_count, image_count, model_count, binding_count;
} dotr_battle_texture_plan_t;

/* No allocation or platform pointer in the bindings. An absent slot does not
 * borrow the previous attack's texture. Readiness/lifetime are scene-owned. */
static inline const dotr_battle_image_t *dotr_battle_image_lookup(
        const dotr_battle_texture_plan_t *p, unsigned physical, unsigned slot) {
    if(!p || physical >= p->model_count || slot >= 8) return NULL;
    const dotr_battle_slots_t m = p->models[physical];
    unsigned bit = 1u << slot;
    if(!(m.mask & bit)) return NULL;
    unsigned idx = m.first;
    for(unsigned lower = m.mask & (bit-1); lower; lower &= lower-1) ++idx;
    if(idx >= p->binding_count) return NULL;
    unsigned id = p->bindings[idx];
    return id < p->image_count ? &p->images[id] : NULL;
}
#endif
