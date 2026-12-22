#ifndef DOTR_RETAINED_FIELD_H
#define DOTR_RETAINED_FIELD_H

#include <dc/pvr_chunk_cache.h>
#include "field_placements.h"
#include "model_vertex.h"
#include "practice_actor_assets.h"

/* After material binding an actor no longer needs the SDK's rest vertices,
 * deformation rows or strip states. Preserve full float UVs and offset RGB.
 * The two forms are exclusive; never pass reduced data back to the SDK. */
typedef struct {
    uint16_t first, count;
    uint32_t alpha_rgb;
} dotr_actor_strip_t;

typedef struct { float u, v; } dotr_actor_uv_t;

typedef struct {
    const dotr_actor_strip_t *strips;
    const dotr_actor_uv_t *uv;
    const uint32_t *offsets; /* only for varying specular RGB within a strip */
    const uint16_t *indices;
    size_t strip_count, vertex_count;
} dotr_actor_geometry_t;

typedef struct {
    const pvr_chunk_model_cache_t *cache;
    size_t projected_count;
    const dotr_actor_geometry_t *actor;
} dotr_retained_field_mesh_t;

static inline size_t dotr_mesh_strips(const dotr_retained_field_mesh_t *mesh) {
    return mesh->actor ? mesh->actor->strip_count : mesh->cache->strip_count;
}

static inline size_t dotr_mesh_packets(const dotr_retained_field_mesh_t *mesh) {
    return dotr_mesh_strips(mesh) +
           (mesh->actor ? mesh->actor->vertex_count : mesh->cache->vertex_count);
}

/* Aligned CPU spans hold interleaved polygon headers and vertices. Inspect
 * the command before using the matching view, without a stack copy. */
typedef union __attribute__((may_alias)) {
    uint32_t command;
    pvr_poly_hdr_t header;
    pvr_vertex_t vertex;
} dotr_field_packet_t;
_Static_assert(sizeof(dotr_field_packet_t) == 32, "one field TA record");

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

/* Opaque animated atlas: map only the selected UV spans during emission. */
int dotr_actor_atlas_emit(const dotr_actor_atlas_t *atlas, const uint8_t views[2],
    const dotr_actor_surface_extent_t *source, const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, dotr_field_packet_buffer_t *opaque);

/* Board and rotating terrain preview share the authored half-range
 * texture modulation. Other Compact consumers supply native RGB. */
int dotr_retained_stage_emit_split(const dotr_retained_field_mesh_t *mesh,
                                  const dotr_model_vertex_t *vertices, const bool *visible,
                                  const pvr_poly_hdr_t *const *materials, float viewport_y,
                                  dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout);

/* Optional half-open strip ranges for independently animated sheets. */
typedef struct {
    size_t first, end;
    float du, dv, scale_v;
} dotr_field_uv_range_t;

typedef struct {
    uint32_t additive;
    dotr_field_uv_range_t sheets[4];
    /* Only for adjacent [opaque][sorted] spans in one actor scratch block.
     * The sorted prefix can move; consume the returned descriptors. */
    bool borrow_opaque;
    /* Arena display coordinates. Smaller reflection targets also fit
     * inside this conservative rectangle. Never apply to clip-space XYZ. */
    bool trim_display;
    const dotr_sheet_state_t *program;
    const pvr_poly_hdr_t *invert;
    size_t subtract_end;
} dotr_field_mixed_t;

typedef struct { uint8_t rgba[4], mode; dotr_field_mixed_t mixed; } dotr_field_trail_t;

/* Saved poses use 128 as neutral gain. Modes 2/3 approximate reverse subtraction.
 * Keep mesh order, including punch-through holes, in one translucent span.
 * On ENOSPC, required is the visible append size, not the whole mesh. */
int dotr_retained_field_emit_trail(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_trail_t *style, dotr_field_packet_buffer_t *ordered, size_t *required);

int dotr_retained_field_emit_mixed(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted);

/* Bound strip vertices and list-local headers in 32-byte records. */
typedef struct {
    uint16_t opaque, cutout, blend;
} dotr_field_counts_t;

/* Under cutout pressure the board may move live prefixes within the
 * single [opaque][sorted][ordered][cutout] allocation. Keep all four
 * returned spans. Non-adjacent layouts retain the normal list limits.
 * Pass the active material binding's full counts or NULL to measure. */
int dotr_retained_field_emit_actor(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted,
    dotr_field_packet_buffer_t *ordered, const dotr_field_counts_t *full);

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
