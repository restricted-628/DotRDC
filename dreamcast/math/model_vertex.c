#include "model_vertex.h"
#include "model_transform.h"

void dotr_model_prepare_directional(float out[3][3], const float world_to_view[4][4],
                                    const float world_directions[3][3], const float light_rgb[3][3])
{
    if (!world_directions) {
        __builtin_memset(out, 0, sizeof(float[3][3]));
        return;
    }

    shz_vec3_t view[3], rgb[3];
    const shz_vec3_t x = shz_vec3_init(world_to_view[0][0], world_to_view[0][1], world_to_view[0][2]);
    const shz_vec3_t y = shz_vec3_init(world_to_view[1][0], world_to_view[1][1], world_to_view[1][2]);
    const shz_vec3_t z = shz_vec3_init(world_to_view[2][0], world_to_view[2][1], world_to_view[2][2]);
    for (int i = 0; i < 3; ++i) {
        const float *world = world_directions[i];
        const float *color = light_rgb[i];
        view[i] = shz_vec3_add(shz_vec3_add(shz_vec3_scale(x, world[0]), shz_vec3_scale(y, world[1])),
                               shz_vec3_scale(z, world[2]));
        rgb[i] = shz_vec3_init(color[0], color[1], color[2]);
    }
    const float row[3][3] = {{view[0].x, view[1].x, view[2].x},
                             {view[0].y, view[1].y, view[2].y},
                             {view[0].z, view[1].z, view[2].z}};
    for (int col = 0; col < 3; ++col) {
        shz_vec3_t color = shz_vec3_add(shz_vec3_scale(rgb[0], row[col][0]),
                                        shz_vec3_scale(rgb[1], row[col][1]));
        color = shz_vec3_add(color, shz_vec3_scale(rgb[2], row[col][2]));
        out[col][0] = color.x;
        out[col][1] = color.y;
        out[col][2] = color.z;
    }
}

static uint8_t material_channel(float direct, const dotr_model_material_t *m, size_t ch)
{
    float lit = shz_fmaxf(direct, 0.0f) * m->diffuse[ch] + m->ambient[ch];
    return (uint8_t)shz_fmaxf(0.0f, shz_fminf(lit, shz_fminf(255.0f, m->ceiling[ch])));
}

bool dotr_model_nonpoint_vertex(const dotr_model_nonpoint_t *method,
                                const dotr_model_joint_t *joints, size_t joint_count,
                                const dotr_model_influence_t *influences, size_t count,
                                bool weighted, const dotr_model_material_t *material,
                                dotr_model_vertex_t *vertex)
{
    if (count == 0 || (!weighted && count != 1))
        return false;

    shz_vec4_t position = shz_vec4_fill(0.0f);
    shz_vec3_t light = shz_vec3_fill(0.0f);
    for (size_t i = 0; i < count; ++i) {
        const dotr_model_influence_t *input = &influences[i];
        if (input->joint >= joint_count)
            return false;
        const dotr_model_joint_t *joint = &joints[input->joint];
        shz_vec4_t point = shz_vec4_init(input->xyz[0], input->xyz[1], input->xyz[2], 1.0f);
        shz_vec4_t transformed = skin_position(joint->position, point, method->joint_in_xmtrx);
        shz_vec3_t lit = direct_rgb(joint->normal_rgb, input->normal);
        if (weighted) {
            float w = input->weight * (1.0f / 4096.0f);
            position = shz_vec4_add(position, shz_vec4_scale(transformed, w));
            light = shz_vec3_add(light, shz_vec3_scale(lit, w));
        } else {
            position = transformed;
            light = lit;
        }
    }

    shz_vec4_t projected = position;
    float depth = position.w;
    if (method->clipped) {
        projected = project(method->view_to_screen, position);
        const float view[3] = {position.x, position.y, position.z};
        if (!method->homogeneous && dotr_model_clip_reject(&method->clip, view, projected.w))
            return false;
        depth = position.z;
    }
    if (!method->homogeneous && !(projected.w > 0.0f))
        return false;

    float world_y = 0.0f;
    dotr_model_fog_t fog = method->fog;
    if (method->height_fog) {
        const float *row = method->screen_to_world_y;
        world_y = ((row[0] * projected.x + row[1] * projected.y) +
                   row[2] * projected.z) + row[3] * projected.w;
    } else {
        fog.height_offset = fog.height_slope = 0.0f;
    }
    float q = method->homogeneous ? 1.0f : 1.0f / projected.w;
    const dotr_model_vertex_t result = {
        .screen = {projected.x * q, projected.y * q, method->homogeneous ? projected.w : projected.z * q},
        .q = q,
        .rgba = {material_channel(light.x, material, 0),
                 material_channel(light.y, material, 1),
                 material_channel(light.z, material, 2),
                 (uint8_t)shz_fmaxf(0.0f, shz_fminf(255.0f, material->alpha))},
        .fog = dotr_model_fog_byte(&fog, depth, world_y),
    };
    *vertex = result;
    return true;
}
