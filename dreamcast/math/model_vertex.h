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
 * Weights are unsigned with 4096 equal to unity. */
typedef struct {
    uint16_t joint;
    uint16_t weight;
    int16_t normal[3];
    int16_t xyz[3];
} dotr_model_influence_t;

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
