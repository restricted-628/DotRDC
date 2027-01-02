#include "model_vertex.h"
#include "model_transform.h"

bool dotr_model_prepare_point_light(dotr_model_point_light_t *out,
                                    const float world_to_view[4][4],
                                    const float world_position[4],
                                    const float rgb[3], float near, float far, float power)
{
    const float span = far - near;
    if (span == 0.0f)
        return false;
    const float offset = (power * far) / span;
    const float slope = power / span;

    shz_vec4_t world = shz_vec4_init(world_position[0], world_position[1],
                                      world_position[2], world_position[3]);
    /* This once-per-light call also accepts a plain float matrix. */
    shz_mat4x4_t camera;
    __builtin_memcpy(&camera, world_to_view, sizeof(camera));
    shz_vec4_t view = project((const float (*)[4])&camera, world);
    const dotr_model_point_light_t result = {
        .view_position = {view.x, view.y, view.z},
        .rgb = {rgb[0], rgb[1], rgb[2]},
        .attenuation_offset = offset,
        .attenuation_slope = slope,
        .far_distance = far,
    };
    *out = result;
    return true;
}

bool dotr_model_point_light_in_range(const dotr_model_point_light_t *light,
                                    const float view_center[3], float radius)
{
    const float *p = light->view_position;
    shz_vec3_t delta = shz_vec3_init(p[0] - view_center[0], p[1] - view_center[1],
                                     p[2] - view_center[2]);
    return shz_vec3_magnitude(delta) <= light->far_distance + radius;
}

static inline __attribute__((always_inline)) shz_vec3_t point_color(const dotr_model_point_light_t *light, shz_vec4_t position,
                               shz_vec3_t normal)
{
    const float *p = light->view_position;
    shz_vec3_t delta = shz_vec3_init(p[0] - position.x, p[1] - position.y, p[2] - position.z);
    const float squared = shz_vec3_magnitude_sqr(delta);
    if (squared == 0.0f)
        return shz_vec3_fill(0.0f);
    /* Positive squared distance. Share the approximate inverse length
     * between direction and falloff; rounding can move a colour by one. */
    const float q = shz_inv_sqrtf_fsrra(squared);
    const float distance = squared * q;
    const float falloff = shz_fmaxf(0.0f, light->attenuation_offset - light->attenuation_slope * distance);
    /* Outside the light's reach every channel is zero, including
     * subtractive lights. Keep the existing attenuation rounding. */
    if (falloff == 0.0f)
        return shz_vec3_fill(0.0f);
    const shz_vec3_t rgb = shz_vec3_init(light->rgb[0], light->rgb[1], light->rgb[2]);
    const shz_vec3_t direction = shz_vec3_minv(shz_vec3_scale(delta, q), shz_vec3_fill(1.0f));
    /* Keep the sign through multiplication for subtractive lights. */
    shz_vec3_t response = shz_vec3_scale(rgb, shz_vec3_dot(direction, normal));
    response = shz_vec3_scale(shz_vec3_maxv(response, shz_vec3_fill(0.0f)), falloff);
    return shz_vec3_minv(response, shz_vec3_fill(falloff));
}

static uint8_t point_material_channel(float direct, float point, const dotr_model_material_t *m,
                                       size_t ch, bool separate)
{
    direct = shz_fmaxf(direct, 0.0f);
    float lit = separate
        ? (m->ambient[ch] + direct * m->diffuse[ch]) + point * m->diffuse[ch]
        : (direct + point) * m->diffuse[ch] + m->ambient[ch];
    return (uint8_t)shz_fmaxf(0.0f, shz_fminf(lit, shz_fminf(255.0f, m->ceiling[ch])));
}

static inline __attribute__((always_inline)) bool finish_point(
                         const dotr_model_point_t *method, shz_vec4_t position,
                         shz_vec3_t directional, shz_vec3_t normal, bool weighted,
                         const dotr_model_material_t *material, dotr_model_vertex_t *vertex)
{
    shz_vec4_t projected = project(method->view_to_screen, position);
    const float view[3] = {position.x, position.y, position.z};
    if (!method->homogeneous && (!(projected.w > 0.0f) ||
        (method->clipped && dotr_model_clip_reject(&method->clip, view, projected.w))))
        return false;

    const shz_vec3_t point = point_color(&method->light, position, normal);
    const bool separate = weighted || method->clipped;
    const float q = method->homogeneous ? 1.0f : 1.0f / projected.w;
    /* This path has depth fog only. Avoid a per-vertex structure copy
     * and the height term, which is identically zero here. */
    const float fog = method->fog.depth_offset - projected.w * method->fog.depth_slope;
    const dotr_model_vertex_t result = {
        .screen = {projected.x * q, projected.y * q, method->homogeneous ? projected.w : projected.z * q},
        .q = q,
        .rgba = {point_material_channel(directional.x, point.x, material, 0, separate),
                 point_material_channel(directional.y, point.y, material, 1, separate),
                 point_material_channel(directional.z, point.z, material, 2, separate),
                 (uint8_t)shz_fmaxf(0.0f, shz_fminf(255.0f, material->alpha))},
        .fog = (uint8_t)shz_fmaxf(0.0f, shz_fminf(255.0f, fog)),
    };
    *vertex = result;
    return true;
}

bool dotr_model_point_vertex(const dotr_model_point_t *method,
                             const dotr_model_point_joint_t *joints, size_t joint_count,
                             const dotr_model_influence_t *influences, size_t count,
                             bool weighted, const dotr_model_material_t *material,
                             dotr_model_vertex_t *vertex)
{
    if (count == 0 || (!weighted && count != 1))
        return false;

    shz_vec4_t position = shz_vec4_fill(0.0f);
    shz_vec3_t directional = shz_vec3_fill(0.0f);
    shz_vec3_t normal = shz_vec3_fill(0.0f);
    for (size_t i = 0; i < count; ++i) {
        const dotr_model_influence_t *input = &influences[i];
        if (input->joint >= joint_count)
            return false;
        const dotr_model_point_joint_t *joint = &joints[input->joint];
        shz_vec4_t point = shz_vec4_init(input->xyz[0], input->xyz[1], input->xyz[2], 1.0f);
        shz_vec4_t transformed = skin_position(joint->joint.position, point, method->joint_in_xmtrx);
        shz_vec3_t lit = direct_rgb(joint->joint.normal_rgb, input->normal);
        shz_vec3_t n = direct_rgb(joint->normal_view, input->normal);
        if (weighted) {
            float w = input->weight * (1.0f / 4096.0f);
            position = shz_vec4_add(position, shz_vec4_scale(transformed, w));
            directional = shz_vec3_add(directional, shz_vec3_scale(lit, w));
            normal = shz_vec3_add(normal, shz_vec3_scale(n, w));
        } else {
            position = transformed;
            directional = lit;
            normal = n;
        }
    }

    return finish_point(method, position, directional, normal, weighted, material, vertex);
}

void dotr_model_point_span(const dotr_model_point_t *method,
                           const dotr_model_point_joint_t *joint,
                           const dotr_model_rigid_row_t *rows, size_t count,
                           const dotr_model_material_t *materials,
                           dotr_model_vertex_t *vertices, bool *accepted)
{
    for(size_t i = 0; i < count; ++i) {
        const dotr_model_influence_t *input = &rows[i].influence;
        const shz_vec4_t point = shz_vec4_init(input->xyz[0], input->xyz[1], input->xyz[2], 1.0f);
        const shz_vec4_t position = skin_position(joint->joint.position, point,
                                                 i != 0 || method->joint_in_xmtrx);
        const shz_vec3_t light = direct_rgb(joint->joint.normal_rgb, input->normal);
        const shz_vec3_t normal = direct_rgb(joint->normal_view, input->normal);
        accepted[i] = finish_point(method, position, light, normal, false,
                                   &materials[rows[i].material], vertices + i);
    }
}
