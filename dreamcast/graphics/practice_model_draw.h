#ifndef DOTR_PRACTICE_MODEL_DRAW_H
#define DOTR_PRACTICE_MODEL_DRAW_H

#include "practice_assets.h"
#include "retained_field.h"
#include "practice_actor_binding.h"
#include "dreamcast/model_draw_inputs.h"

/* One shared projection workspace: the largest terrain is Labyrinth
 * 807. Only board scenery needs expanded sample descriptors (max 1949). */
enum { DOTR_WORLD_VERTICES = 7860, DOTR_BOARD_SAMPLES = 2048 };

typedef struct {
    const dotr_practice_model_asset_t *asset;
    const dotr_model_node_sphere_t *spheres;
    const dotr_practice_actor_binding_t *packed;
    dotr_retained_draw_source_t source;
    dotr_retained_field_mesh_t mesh;
    const pvr_poly_hdr_t *const *materials;
    size_t joint_count;
    pvr_list_t list;
    bool has_cutout;
    /* The reflection can reuse this binding without sampling a texture clock. */
    bool fixed_actor_textures;
    /* Full-visibility vertices and list-local headers, in 32-byte units. */
    uint16_t blend_packets, opaque_packets, cutout_packets;
    /* Immutable strip policy: animated UVs, blend operations or arena bounds. */
    const dotr_field_mixed_t *sheet_phase;
    /* Non-NULL only for the viewer's mixed-list, four-cell atlas models. */
    const pvr_poly_hdr_t *animated_cells;
    /* Nonzero only for an admitted single-joint Compact surface. */
    uint16_t rigid_joint;
    /* Cooked Compact runs for battle scenery, in original vertex order. */
    uint16_t field_run_count;
    const retained_skin_run_t *field_runs;
    const dotr_actor_geometry_t *board_lod;
} dotr_practice_model_draw_t;

typedef struct {
    dotr_model_view_t view;
    dotr_model_volume_t volume;
    float world_to_view[16];
} dotr_practice_draw_view_t;

typedef struct {
    const dotr_practice_model_draw_t *model;
    dotr_model_draw_lighting_t lighting;
    dotr_model_placement_t placement;
    dotr_model_pose_motion_t motion;
    dotr_model_fog_ranges_t fog;
    dotr_model_point_light_t point;
    float directional[3][3];
    bool point_ready;
    bool homogeneous;
    bool scene_saves_xmtrx;
    bool stone_surface;
    bool idle_clip;
    uint16_t idle_reach;
    size_t (*coordinate_nodes)(int, size_t);
    const uint8_t *shade_back;
    const dotr_surface_groups_t *surface_groups;
    const int16_t *stone_box; /* Cooked joint-local xyz minima then maxima. */
    int (*publish_coordinates)(int, const dotr_model_pose_t *, size_t, const float *, const float *);
} dotr_practice_model_state_t;

/* Reusable scene scratch. It may be shared by successive model types,
 * but views within one prepared state borrow samples, materials and tracks. */
typedef struct {
    retained_sample_t *samples;
    size_t sample_capacity;
    dotr_model_material_t *materials;
    size_t material_capacity;
    dotr_model_motion_tracks_t *tracks;
    size_t track_capacity;
    retained_model_work_t project;
    /* No borrowed scene pointers: multiple actors can share this exact
     * directional transform. Translation doesn't affect a direction. */
    struct {
        float basis[3][4], world[3][3], rgb[3][3], result[3][3];
        bool valid;
    } sun;
    /* The battle effect callback can immediately request the last solid
     * fighter again. Vertices and acceptance flags stay in project only
     * until its next writer. The actor lease ends after this callback. */
    struct {
        const dotr_practice_model_draw_t *model;
        dotr_retained_draw_inputs_t inputs;
        dotr_practice_draw_view_t view;
    } shot;
} dotr_practice_model_work_t;

/* Prepare opaque strips once per leased asset and chosen pass. The caller
 * keeps both arrays at stable addresses until the binding is replaced.
 * Each array has one entry of capacity per source strip. */
int dotr_practice_opaque_bind(dotr_practice_model_draw_t *out,
                             const dotr_practice_model_asset_t *asset,
                             const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                             const pvr_poly_hdr_t **materials, size_t strip_capacity);

/* The campaign owner has verified the authored node spheres against the
 * admitted skeleton and holds them with the other model backing. */
int dotr_practice_opaque_bind_with_spheres(dotr_practice_model_draw_t *out,
    const dotr_practice_model_asset_t *asset, const dotr_model_node_sphere_t *spheres,
    size_t sphere_count, const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
    const pvr_poly_hdr_t **materials, size_t strip_capacity);

/* Bind verified weighted skin and an authored board pivot. The stage
 * working sample array is unused on this base-model path. */
struct dotr_board_source;
int dotr_practice_packed_opaque_bind(dotr_practice_model_draw_t *out,
                                     const dotr_practice_model_asset_t *asset,
                                     const dotr_practice_actor_binding_t *packed, const float pivot[3],
                                     const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                                     const pvr_poly_hdr_t **materials, size_t strip_capacity, size_t header_capacity,
                                     const struct dotr_board_source *board);

/* Authored after-stage walls use the CPU alpha path and a translucent list. */
int dotr_practice_alpha_bind(dotr_practice_model_draw_t *out,
                            const dotr_practice_model_asset_t *asset,
                            const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                            const pvr_poly_hdr_t **materials, size_t strip_capacity);

/* The caller runs the game's view application and stage preamble first.
 * Capture one view per scene and one state per model slot. */
int dotr_practice_draw_capture_view(dotr_practice_draw_view_t *out);
int dotr_practice_model_capture(dotr_practice_model_state_t *out,
                                const dotr_practice_model_draw_t *model,
                                const dotr_practice_draw_view_t *view,
                                dotr_practice_model_work_t *work);

/* Prepare a Compact draw from a previously captured ordinary or trail pose.
 * The matching asset stays leased. Reuses the same lighting, MOT sampling,
 * material and skinning paths without another live model-slot lookup. */
int dotr_practice_model_prepare(dotr_practice_model_state_t *out,
                                const dotr_practice_model_draw_t *model,
                                const dotr_practice_draw_view_t *view,
                                dotr_practice_model_work_t *work,
                                const dotr_retained_draw_inputs_t *input);

int dotr_battle_field_bind(dotr_practice_model_draw_t *out, const dotr_practice_model_asset_t *asset,
    const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers, const pvr_poly_hdr_t **materials,
    size_t strip_capacity, size_t header_capacity);

int dotr_viewer_mixed_bind(dotr_practice_model_draw_t *out, const dotr_practice_model_asset_t *asset,
    const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers, const pvr_poly_hdr_t **materials,
    size_t strip_capacity, const pvr_poly_hdr_t cells[4]);

/* Update hidden actor coordinates without lighting or projecting the mesh. */
int dotr_practice_model_anchors(const dotr_practice_model_state_t *state,
                               const dotr_practice_draw_view_t *view,
                               const float position[3], const int rotation[3],
                               dotr_practice_model_work_t *work);

/* Return 1 for projected vertices, 0 for suppressed/culled, negative on error. */
int dotr_practice_model_project(const dotr_practice_model_state_t *state,
                               const dotr_practice_draw_view_t *view,
                               const float position[3], const int rotation[3],
                               dotr_practice_model_work_t *work);

/* Apply the source placement offsets and append to the caller's opaque span.
 * Reuse captured slot/material data for all placements of the same model. */
int dotr_practice_opaque_append(const dotr_practice_model_state_t *state,
                               const dotr_practice_draw_view_t *view,
                               const float position[3], const int rotation[3],
                               dotr_practice_model_work_t *work, float viewport_y,
                               void *packets, size_t capacity, size_t *written);

/* Project once and split the authored opaque and cutout strips. */
int dotr_practice_opaque_append_split(const dotr_practice_model_state_t *state,
                                      const dotr_practice_draw_view_t *view,
                                      const float position[3], const int rotation[3],
                                      dotr_practice_model_work_t *work, float viewport_y,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout);

int dotr_practice_alpha_append(const dotr_practice_model_state_t *state,
                              const dotr_practice_draw_view_t *view,
                              const float position[3], dotr_practice_model_work_t *work,
                              float viewport_y, void *packets, size_t capacity, size_t *written);

#endif
