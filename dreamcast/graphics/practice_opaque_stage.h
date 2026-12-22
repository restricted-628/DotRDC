#ifndef DOTR_PRACTICE_OPAQUE_STAGE_H
#define DOTR_PRACTICE_OPAQUE_STAGE_H

#include "practice_model_draw.h"
#include "field_placements.h"
#include "native_world.h"

enum {
    DOTR_PRACTICE_TERRAIN_TYPES = 10, DOTR_PRACTICE_OPAQUE_STAGE_MODELS = 3,
    DOTR_PRACTICE_LEADERS = 2,
};

typedef struct {
    const dotr_practice_model_draw_t *terrain[DOTR_PRACTICE_TERRAIN_TYPES];
    const dotr_practice_model_draw_t *stage[DOTR_PRACTICE_OPAQUE_STAGE_MODELS];
    const dotr_practice_model_draw_t *leaders[DOTR_PRACTICE_LEADERS];
    pvr_poly_hdr_t raised_sides;
} dotr_practice_opaque_stage_t;

enum {
    DOTR_PRACTICE_OPAQUE_BINDINGS = DOTR_PRACTICE_TERRAIN_TYPES + DOTR_PRACTICE_OPAQUE_STAGE_MODELS,
    DOTR_PRACTICE_MAX_OPAQUE_BINDINGS = DOTR_PRACTICE_OPAQUE_BINDINGS + DOTR_PRACTICE_LEADERS,
};

typedef struct {
    dotr_practice_model_draw_t models[DOTR_PRACTICE_MAX_OPAQUE_BINDINGS];
    pvr_poly_hdr_t *headers;
    const pvr_poly_hdr_t **material_slots;
    size_t strip_capacity;
} dotr_practice_opaque_storage_t;

/* The stage owner obtains one lease from the practice asset owner before
 * building the immutable render bindings. Keep the storage and that lease
 * through the last replay and render retirement. */
int dotr_practice_opaque_strip_count(const dotr_practice_assets_t *assets, uint32_t lease,
                                    size_t *strip_count);
int dotr_practice_opaque_stage_bind(dotr_practice_opaque_stage_t *out,
                                    const dotr_practice_assets_t *assets, uint32_t lease,
                                    const pvr_poly_cxt_t *base, dotr_practice_opaque_storage_t *storage);

/* Append the stage's opaque terrain and base meshes to a private frame span.
 * The scene owner holds the bindings and asset lease until frame retirement.
 * Raised base tiles include the authored four opaque walls. Highlighted
 * terrain requires its separate composer.
 * A visible leader needs the admitted slot 5/6 binding. The after-stage
 * wall/line and HUD have their own layers.
 * On refusal the authoritative extent and fog color stay unchanged. */
int dotr_practice_capture_opaque_stage(const dotr_practice_opaque_stage_t *stage,
                                       const dotr_practice_draw_view_t *view,
                                       dotr_practice_model_work_t *work,
                                       void *packets, size_t capacity, size_t *written,
                                       uint8_t fog_rgba[4]);

/* This entry also captures a source-selected tile and its later tint.
 * Its base is already in the opaque span. The caller must consume the
 * tint before publishing the complete frame. */
int dotr_practice_capture_selected_stage(const dotr_practice_opaque_stage_t *stage,
                                         const dotr_practice_draw_view_t *view,
                                         dotr_practice_model_work_t *work,
                                         void *packets, size_t capacity, size_t *written,
                                         uint8_t fog_rgba[4], dotr_field_selection_t *selection);

typedef struct {
    dotr_field_selection_t source;
    const void *model_packets;
    size_t model_bytes;
    size_t cutout_bytes;
} dotr_practice_selected_tile_t;

typedef struct dotr_practice_stage_cache dotr_practice_stage_cache_t;

typedef struct {
    dotr_practice_stage_cache_t *owner;
    dotr_world_base_t packets;
} dotr_practice_base_loan_t;

/* One optional cache per immutable stage binding. Destroy after all frames
 * release their loans, before freeing or rebinding the sampled surfaces. */
dotr_practice_stage_cache_t *dotr_practice_stage_cache_create(void);
void dotr_practice_stage_cache_destroy(dotr_practice_stage_cache_t *cache);
void dotr_practice_base_release(dotr_practice_base_loan_t *loan);

/* Complete pass-0 stage capture, including authored punch-through strips.
 * Route the buffers to DOTR_WORLD_OPAQUE and DOTR_WORLD_CUTOUT in the
 * same pass. Neither extent publishes if any draw refuses. */
int dotr_practice_capture_split_stage(const dotr_practice_opaque_stage_t *stage,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout,
                                      uint8_t fog_rgba[4], dotr_field_selection_t *selection);

/* Also borrow the selected model's self-contained TA range, excluding
 * raised sides. It belongs to the same frame as the original spans. */
int dotr_practice_capture_tint_stage(const dotr_practice_opaque_stage_t *stage,
                                     const dotr_practice_draw_view_t *view,
                                     dotr_practice_model_work_t *work,
                                     dotr_field_packet_buffer_t *opaque,
                                     dotr_field_packet_buffer_t *cutout,
                                     uint8_t fog_rgba[4], dotr_practice_selected_tile_t *tile,
                                     dotr_practice_stage_cache_t *cache, dotr_practice_base_loan_t *loan);

#endif
