#ifndef RETAINED_MODEL_DRAW_H
#define RETAINED_MODEL_DRAW_H

#include "dreamcast/model_method.h"
#include "dreamcast/model_alpha.h"
#include "dreamcast/model_pose.h"
#include "dreamcast/model_view.h"
#include "model_vertex.h"

typedef struct {
    const dotr_model_influence_t *influences;
    size_t influence_count;
    bool weighted;
    const dotr_model_material_t *material;
} retained_sample_t;

/* The producer admits this immutable topology once. Each sample distinguishes
 * both its influences and material. Every influence names an exported joint
 * below joint_count. Corner UVs are owned by the draw strips. */
typedef struct {
    const dotr_model_pose_node_t *nodes;
    size_t node_count, joint_count;
    const retained_sample_t *samples;
    size_t sample_count;
} retained_model_t;

/* One contiguous span of admitted skin rows: either all weighted, or
 * all rigid with the same joint. Work order may differ from
 * strip order; first always indexes the original projected vertex table. */
typedef struct {
    /* Packed skin rows start on four-byte boundaries. This offset
     * indexes the in-memory stream, never the on-disc vertex table. */
    uint16_t word_offset;
    uint16_t first, count;
} retained_skin_run_t;
_Static_assert(sizeof(retained_skin_run_t) == 6, "actor schedule footprint");

/* Alternate topology for a verified sequential MONSTER skin stream.
 * The influence/material views are derived while visiting vertices. This
 * keeps the file bytes authoritative and avoids one pointer table per model. */
typedef struct {
    retained_model_t model;
    const void *skin;
    const dotr_model_material_t *materials;
    const retained_skin_run_t *runs;
    size_t run_count;
} retained_packed_model_t;

typedef struct {
    const dotr_model_view_t *view;
    const float *object_to_view;
    const dotr_model_pose_motion_t *motion;
    const float (*light_rgb)[3];
    const dotr_model_point_light_t *point_in_range;
    const dotr_model_fog_ranges_t *fog_override;
    dotr_model_route_t route;
    int volume_flags;
    bool use_depth_fog, use_height_fog;
    /* The caller filled work->pose in normal view space for this instance.
     * The same pose can feed the final volume test, opaque and alpha draws. */
    bool reuse_view_pose;
    bool homogeneous; /* Surface consumer performs clipping before division. */
    bool neutral_rgb; /* Both directional and prepared material RGB lanes agree. */
    bool scene_saves_xmtrx; /* Rigid surfaces only; matrix contents never shared across models. */
    bool stone_surface; /* Emit guarded outcodes into accepted[] for the packet pass. */
    uint16_t rigid_joint; /* Nonzero certifies fixed rows with this joint. */
    const uint8_t *shade_back;
    const dotr_surface_groups_t *surface_groups;
    const int16_t *stone_box; /* Cooked joint-local xyz minima then maxima. */
} retained_instance_t;

typedef struct {
    dotr_model_pose_t *pose;
    size_t pose_capacity;
    /* Storage sized for either palette. Only the selected representation
     * is used. Provide its native alignment. No copy of the other palette is required. */
    void *joint_storage;
    size_t joint_bytes;
    dotr_model_vertex_t *vertices;
    bool *accepted;
    size_t vertex_capacity;
    dotr_surface_summary_t surface;
} retained_model_work_t;

/* The scene owner provides the chosen route and passes the result of the
 * point-light range test. This callback prepares one palette and evaluates
 * each material/vertex pair once. Output XY is viewport-local, fog retains
 * its authored units, and q is the reciprocal projection depth. */
int retained_model_project(const retained_model_t *model, const retained_instance_t *instance,
                           retained_model_work_t *work, dotr_model_draw_plan_t *selected);

/* The packed topology has already passed admission. Consume the same draw
 * plan and math leaves as retained_model_project. */
int retained_model_project_packed(const retained_packed_model_t *model, const retained_instance_t *instance,
                                  retained_model_work_t *work, dotr_model_draw_plan_t *selected);

/* Direct translucent projection. UVs remain in the Compact cache; the
 * returned vertex owns viewport XY, reciprocal depth, color and fog. */
typedef struct {
    float far_depth, half_width, half_height;
    float fog_offset, fog_slope;
} retained_alpha_view_t;

retained_alpha_view_t retained_alpha_view(const dotr_model_view_t *view, bool depth_fog);
bool retained_model_alpha(const retained_alpha_view_t *view,
                          const float (*positions)[16], size_t joint_count,
                          const retained_sample_t *sample, dotr_model_vertex_t *out);

#endif
