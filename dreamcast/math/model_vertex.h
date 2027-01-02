#ifndef DOTR_MODEL_VERTEX_H
#define DOTR_MODEL_VERTEX_H

#include "model_strip.h"
#include <stddef.h>

/* Column-major joint transforms. Prepare the RGB columns by applying
 * the selected directional-light matrix to the joint's normal basis.
 * Native palette producers allocate this type with its declared alignment. */
typedef struct {
    _Alignas(8) float position[4][4];
    float normal_rgb[3][3];
} dotr_model_joint_t;

/* Decoded Compact influence. XYZ and normal retain source units.
 * Weights are signed with 4096 equal to unity. Some multi-joint rows
 * end in a small negative correction (0xfff1 is -15). */
typedef struct {
    uint16_t joint;
    int16_t weight;
    int16_t normal[3];
    int16_t xyz[3];
} dotr_model_influence_t;

/* Fixed-stride Compact skin, admitted with count=1 and weight=4096. */
typedef struct {
    uint16_t material, count;
    dotr_model_influence_t influence;
} dotr_model_rigid_row_t;

typedef struct {
    float ambient[3];
    float diffuse[3];
    float ceiling[3];
    float alpha;
} dotr_model_material_t;

typedef struct {
    bool clipped;
    bool height_fog;
    bool joint_in_xmtrx;
    bool homogeneous;
    bool neutral_rgb; /* Caller proved identical RGB lighting and material responses. */
    dotr_model_clip_t clip;
    dotr_model_fog_t fog;
    _Alignas(8) float view_to_screen[4][4];
    float screen_to_world_y[4];
} dotr_model_nonpoint_t;

typedef struct {
    float screen[3];
    float q;
    uint8_t rgba[4];
    uint8_t fog;
} dotr_model_vertex_t;

/* Both point methods use local-to-view position columns. Keep view-space
 * normals as well as the precomposed directional RGB basis. Normal columns
 * include the authored 1/32760 scale. */
typedef struct {
    dotr_model_joint_t joint;
    float normal_view[3][3];
} dotr_model_point_joint_t;

typedef struct {
    float view_position[3];
    float rgb[3];
    float attenuation_offset, attenuation_slope, far_distance;
} dotr_model_point_light_t;

typedef struct {
    bool clipped;
    bool joint_in_xmtrx;
    bool homogeneous;
    dotr_model_clip_t clip;
    dotr_model_fog_t fog;
    _Alignas(8) float view_to_screen[4][4];
    dotr_model_point_light_t light;
} dotr_model_point_t;

/* Prepare directional RGB columns from the selected game's light set
 * and the view applied before model placement. Pass NULL directions for
 * an inactive set to clear all columns. The output must be disjoint from the inputs. */
void dotr_model_prepare_directional(float out[3][3], const float world_to_view[4][4],
                                    const float world_directions[3][3], const float light_rgb[3][3]);

/* The clipped methods take local-to-view columns. The unclipped methods
 * take the authored precomposed local-to-screen columns. Select fog pairs
 * before the draw. Supply readable, finite values in caller-owned storage
 * disjoint from vertex. A rejected corner leaves vertex untouched.
 * With homogeneous set, defer the divide and frustum test to the surface
 * clipper. The output screen[] then holds X,Y,W and q is unused.
 * Set joint_in_xmtrx only for a single unweighted influence and only while
 * its position matrix is resident in the caller-owned SH-4 XMTRX. */
bool dotr_model_nonpoint_vertex(const dotr_model_nonpoint_t *method,
                                const dotr_model_joint_t *joints, size_t joint_count,
                                const dotr_model_influence_t *influences, size_t count,
                                bool weighted, const dotr_model_material_t *material,
                                dotr_model_vertex_t *vertex);

/* Scheduled, non-homogeneous rigid span. On SH-4 the caller has already
 * loaded this joint's position into XMTRX and retains ownership of it.
 * joint_in_xmtrx selects FTRV for the first row; later rows always use it. */
void dotr_model_rigid_span(const dotr_model_nonpoint_t *method,
                           const dotr_model_joint_t *joint,
                           const dotr_model_rigid_row_t *rows, size_t count,
                           const dotr_model_material_t *materials,
                           dotr_model_vertex_t *vertices, bool *accepted);

typedef struct {
    float right, bottom, near_w, far_w;
} dotr_surface_planes_t;

typedef struct {
    uint8_t any, common;
    bool ready;
} dotr_surface_summary_t;

/* Preserve exact plane bits for trivial rejection. Bit 6 also forces
 * software clipping beyond one viewport of overhang in either axis. */
static inline unsigned dotr_surface_code(const float p[3], const dotr_surface_planes_t *f,
                                         bool guard) {
    const float right = p[2] * f->right;
    unsigned code = (p[0]<0) | (p[0]>right)<<1 |
                    (p[1]<0)<<2 | (p[1]>p[2]*f->bottom)<<3 |
                    (p[2]<f->near_w)<<4 | (p[2]>f->far_w)<<5;
    if(guard && (code & 15u)) {
        const float bottom = p[2] * f->bottom;
        if(p[0] < -right || p[0] > 2*right || p[1] < -bottom || p[1] > 2*bottom)
            code |= 64u;
    }
    return code;
}

/* Project the entire rigid skin's cooked box. Return -1 only on a shared
 * outside plane, 1 strictly inside, zero for the exact strip clipper. */
int dotr_model_surface_box(const dotr_model_joint_t *joint, const int16_t box[6],
                           const dotr_surface_planes_t *planes);

/* Each box encloses every face touching any row assigned to it. */
typedef struct {
    const uint16_t *position_back;
    const int16_t (*boxes)[6];
    const uint8_t *ids;
    unsigned count;
} dotr_surface_groups_t;

/* Admitted homogeneous surface with one common joint. The first sample
 * uses the register-local transform, the remaining samples share XMTRX.
 * Only a caller restoring XMTRX on every scene exit may opt out of local save.
 * shade_back is NULL or a cooked distance per row (0 = shade directly,
 * otherwise an earlier identical normal/material in this same draw).
 * position_back similarly identifies identical joint-local XYZ within
 * the FTRV span. Its matches are independent of material and UV seams. */
bool dotr_model_rigid_surface(const dotr_model_nonpoint_t *method,
                              const dotr_model_joint_t *joint,
                              const dotr_model_rigid_row_t *rows, size_t count,
                              const dotr_model_material_t *materials,
                              dotr_model_vertex_t *vertices, bool scene_saves_xmtrx,
                              const dotr_surface_planes_t *planes, unsigned char *codes,
                              dotr_surface_summary_t *summary, const uint8_t *shade_back,
                              const dotr_surface_groups_t *groups);

void dotr_model_point_span(const dotr_model_point_t *method,
                           const dotr_model_point_joint_t *joint,
                           const dotr_model_rigid_row_t *rows, size_t count,
                           const dotr_model_material_t *materials,
                           dotr_model_vertex_t *vertices, bool *accepted);

/* Use the world homogeneous position and the selected SzView point set.
 * Capture transforms first and preserves output for invalid coefficients. */
bool dotr_model_prepare_point_light(dotr_model_point_light_t *out,
                                    const float world_to_view[4][4],
                                    const float world_position[4],
                                    const float rgb[3], float near, float far, float power);

/* The caller tests the active cache and authored flags before the sphere.
 * The per-vertex calculation uses only its separate attenuation terms. */
bool dotr_model_point_light_in_range(const dotr_model_point_light_t *light,
                                    const float view_center[3], float radius);

/* Native numeric entries for the 0x580/0x6D4 point methods. Inputs are
 * finite in the authored model/camera range. The two methods accept
 * independent and weighted Compact influences with the nonpoint rules,
 * including the same joint_in_xmtrx contract. */
bool dotr_model_point_vertex(const dotr_model_point_t *method,
                             const dotr_model_point_joint_t *joints, size_t joint_count,
                             const dotr_model_influence_t *influences, size_t count,
                             bool weighted, const dotr_model_material_t *material,
                             dotr_model_vertex_t *vertex);

#endif
