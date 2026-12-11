#ifndef DOTR_BATTLE_SPOT_H
#define DOTR_BATTLE_SPOT_H

#include "retained_field.h"
#include "dreamcast/b540_draw.h"

typedef struct { uint16_t x, y; } dotr_spot_xy_t;
typedef struct {
    pvr_poly_hdr_t additive;
    float rim[36][2]; /* the authored samples; the closing point is explicit */
} dotr_b540_material_t;
typedef struct {
    const void *packets; /* NULL for the compact spot */
    size_t bytes;
    uint16_t key, next;
} dotr_battle_run_t;

/* One main-list capture between ordering barriers, on the game thread.
 * Scope, descriptors, material and borrowed native runs remain disjoint
 * from the output and live until finish. Sampled textures remain the
 * scene owner's responsibility through rendering and replay. */
typedef struct {
    dotr_field_packet_buffer_t *out;
    dotr_battle_run_t *runs;
    const dotr_b540_material_t *material;
    void *base;
    size_t capacity, start, total;
    unsigned head, used, limit;
    int error;
    bool recorded;
    float x, y;
    uint32_t color;
    uint64_t visible;
    dotr_spot_xy_t center, rim[37];
} dotr_battle_order_t;

void dotr_b540_bind_spot(dotr_b540_material_t *material);
int dotr_battle_order_begin(dotr_battle_order_t *s, dotr_field_packet_buffer_t *out,
                            dotr_battle_run_t *runs, unsigned limit,
                            const dotr_b540_material_t *material, float x, float y);
/* Complete, immutable native packet run, not an immediate submission. */
int dotr_battle_order_ready(dotr_battle_order_t *s, uint32_t key,
                            const void *packets, size_t bytes);
int dotr_battle_order_finish(dotr_battle_order_t *s, int invoke_status);
#endif
