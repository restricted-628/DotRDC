#ifndef DOTR_RETAINED_FIELD_H
#define DOTR_RETAINED_FIELD_H

#include <dc/pvr_chunk_cache.h>
#include "field_placements.h"
#include "model_vertex.h"

typedef struct {
    const pvr_chunk_model_cache_t *cache;
    size_t projected_count;
} dotr_retained_field_mesh_t;

typedef struct {
    void *packets;
    size_t capacity, bytes;
} dotr_field_packet_buffer_t;

/* Bind an admitted Compact cache and its source-indexed projection table.
 * Check the index mapping once. The native cache must stay immutable. */
int dotr_retained_field_bind(dotr_retained_field_mesh_t *out,
                             const pvr_chunk_cache_draw_t *draw, size_t projected_count);

/* Append one projected mesh to a caller-owned, aligned TA list. vertices and
 * visible have projected_count entries. The caller supplies one prepared
 * header per strip in the intended list, indexed as the cache's strip table.
 * Neighboring strips using the same header reuse its state. Keep projected
 * depth and the cached per-corner UVs. XY is viewport-local and
 * viewport_y places the clip rectangle within the render target.
 * On failure the original published byte count remains unchanged. */
int dotr_retained_field_emit(const dotr_retained_field_mesh_t *mesh,
                             const dotr_model_vertex_t *vertices, const bool *visible,
                             const pvr_poly_hdr_t *const *materials,
                             float viewport_y,
                             void *output, size_t capacity, size_t *written);

/* The asset owner has validated and pinned every header and the bound mesh.
 * Check only the caller's mutable packet destination on each instance. */
int dotr_retained_field_emit_prepared(const dotr_retained_field_mesh_t *mesh,
                                      const dotr_model_vertex_t *vertices, const bool *visible,
                                      const pvr_poly_hdr_t *const *materials, float viewport_y,
                                      void *output, size_t capacity, size_t *written);

/* Route the precompiled opaque and punch-through headers into the two
 * distinct pass-0 lists. Their buffers must be disjoint. Both byte
 * extents publish only on success. */
int dotr_retained_field_emit_split(const dotr_retained_field_mesh_t *mesh,
                                   const dotr_model_vertex_t *vertices, const bool *visible,
                                   const pvr_poly_hdr_t *const *materials, float viewport_y,
                                   dotr_field_packet_buffer_t *opaque,
                                   dotr_field_packet_buffer_t *cutout);

/* Extra per-instance state for leaders whose coverage cannot be flattened
 * into an opaque selection texture. The optional UV span is half-open. */
typedef struct {
    uint32_t additive;
    size_t first, end;
    float du, dv, scale_v;
} dotr_field_mixed_t;

int dotr_retained_field_emit_mixed(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted);

/* Project each source vertex once per placed instance. The owner resolves
 * the live view, pose, light/fog and matching texture generation. */
typedef int (*dotr_field_project_t)(const dotr_field_placement_t *placement,
                                     dotr_model_vertex_t *projected, bool *visible, void *context);

/* Capture the real game base field and stage its native packets. Only
 * placements belonging to slot are accepted for this single-cache capture.
 * The scene owner composes cursor, deck leaders, walls and later layers.
 * Packet storage remains private until written is advanced on success. */
int dotr_retained_field_capture(const dotr_retained_field_mesh_t *mesh, unsigned slot,
                                const pvr_poly_hdr_t *const *materials,
                                dotr_field_project_t project, void *context,
                                dotr_model_vertex_t *projected, bool *visible,
                                float viewport_y,
                                void *output, size_t capacity, size_t *written);

#endif
