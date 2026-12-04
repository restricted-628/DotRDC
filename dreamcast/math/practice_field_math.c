#include "practice_field_math.h"
#include "practice_projection.h"

#include <dc/sh4zam.h>

bool dotr_practice_field_camera_prepare(dotr_practice_field_camera_t *out,
                                       const dotr_practice_camera_state_t *state)
{
    if (!out || !state)
        return false;

    const float (*gs)[4] = state->view_to_gs;
    const float *inverse_y = state->view_to_world_y;
    const float fx = gs[0][0], fy = gs[1][1];
    const float cx = gs[2][0] - state->gs_origin_x;
    const float cy = gs[2][1] - state->gs_origin_y;
    const float depth_z = gs[2][2], depth_w = gs[3][2];
    if (!(state->focal_distance > 0.0f) || !__builtin_isfinite(state->focal_distance) ||
        !__builtin_isfinite(depth_z) || !__builtin_isfinite(depth_w) || depth_w == 0.0f ||
        !__builtin_isfinite(fx) || !__builtin_isfinite(fy) || !(fx > 0.0f && fy > 0.0f))
        return false;

    dotr_practice_field_camera_t result;
    result.strip_clip = (dotr_model_clip_t) {
        .lateral_scale = 645.0f / (2.0f * state->focal_distance),
        .near_z = state->near_z + 0.01f,
        .far_z = state->far_z - 0.01f,
    };
    if (!__builtin_isfinite(result.strip_clip.lateral_scale) ||
        result.strip_clip.near_z >= result.strip_clip.far_z)
        return false;

    /* Undo native projection to reconstruct the homogeneous world Y used
     * by height fog. In view space Z = projected W. */
    float *row = result.screen_to_world_y;
    row[0] = inverse_y[0] / fx;
    row[1] = inverse_y[1] / fy;
    row[2] = inverse_y[3] / depth_w;
    row[3] = ((inverse_y[2] - cx * row[0]) - cy * row[1]) - depth_z * row[2];
    for (int col = 0; col < 4; ++col) {
        if (!__builtin_isfinite(row[col]))
            return false;
    }

    __builtin_memcpy(result.world_to_view, state->world_to_view, sizeof(matrix_t));
    if (dotr_practice_projection(&result.frustum, &result.world_to_view,
                                 fx, fy, cx, cy, 0.0f, 0.0f, state->width, state->height,
                                 state->near_z, state->far_z) != 0)
        return false;

    const matrix_t projection = {
        {fx, 0.0f, 0.0f, 0.0f},
        {0.0f, fy, 0.0f, 0.0f},
        {cx, cy, depth_z, 1.0f},
        {0.0f, 0.0f, depth_w, 0.0f},
    };
    __builtin_memcpy(result.view_to_screen, projection, sizeof(projection));
    *out = result;
    return true;
}

bool dotr_practice_field_camera_capture(dotr_practice_field_camera_t *out)
{
    dotr_practice_camera_state_t state;
    return out && dotr_rhview_capture_practice(&state) &&
           dotr_practice_field_camera_prepare(out, &state);
}

bool dotr_practice_field_prepare_lighting(dotr_practice_field_lighting_t *out,
                                         const dotr_practice_field_camera_t *camera,
                                         const dotr_practice_light_state_t *light)
{
    dotr_practice_field_lighting_t result = {.fog = {.depth_offset = 255.0f}};
    if (light->depth_fog) {
        const float near_z = light->depth_range[0], far_z = light->depth_range[1];
        const float span = far_z - near_z;
        if (!__builtin_isfinite(span) || span == 0.0f)
            return false;
        result.fog.depth_slope = 255.0f / span;
        result.fog.depth_offset = far_z * result.fog.depth_slope;
        if (!__builtin_isfinite(result.fog.depth_slope) || !__builtin_isfinite(result.fog.depth_offset))
            return false;
    }
    if (light->height_fog) {
        const float near_y = light->height_range[0], far_y = light->height_range[1];
        const float span = far_y - near_y;
        if (!__builtin_isfinite(span) || span == 0.0f)
            return false;
        result.fog.height_slope = 255.0f / span;
        result.fog.height_offset = near_y * result.fog.height_slope;
        if (!__builtin_isfinite(result.fog.height_slope) || !__builtin_isfinite(result.fog.height_offset))
            return false;
    }

    if (light->directional_active) {
        shz_vec3_t view[3], rgb[3];
        const matrix_t *m = &camera->world_to_view;
        const shz_vec3_t x = shz_vec3_init((*m)[0][0], (*m)[0][1], (*m)[0][2]);
        const shz_vec3_t y = shz_vec3_init((*m)[1][0], (*m)[1][1], (*m)[1][2]);
        const shz_vec3_t z = shz_vec3_init((*m)[2][0], (*m)[2][1], (*m)[2][2]);
        for (int i = 0; i < 3; ++i) {
            const float *world = light->directional_world[i];
            const float *color = light->directional_rgb[i];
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
            result.rgb_from_view[col][0] = color.x;
            result.rgb_from_view[col][1] = color.y;
            result.rgb_from_view[col][2] = color.z;
        }
    }
    *out = result;
    return true;
}

void dotr_practice_field_prepare_method(dotr_model_nonpoint_t *out,
                                       const dotr_practice_field_camera_t *camera,
                                       bool clipped, bool height_fog, dotr_model_fog_t fog)
{
    out->clipped = clipped;
    out->height_fog = height_fog;
    out->fog = fog;
    out->clip = camera->strip_clip;
    __builtin_memcpy(out->view_to_screen, camera->view_to_screen, sizeof(matrix_t));
    __builtin_memcpy(out->screen_to_world_y, camera->screen_to_world_y,
                     sizeof(out->screen_to_world_y));
}

void dotr_practice_field_prepare_joint(dotr_model_joint_t *out,
                                      const dotr_practice_field_camera_t *camera,
                                      const matrix_t *local_to_world,
                                      const float normal_to_view[3][3],
                                      const float rgb_from_view[3][3],
                                      bool clipped)
{
    matrix_t local_to_view;
    shz_kos_matrix_compose_unchecked(&local_to_view, &camera->world_to_view, local_to_world);
    if (clipped) {
        __builtin_memcpy(out->position, local_to_view, sizeof(local_to_view));
    } else {
        matrix_t local_to_screen;
        shz_kos_matrix_compose_unchecked(&local_to_screen, &camera->view_to_screen, &local_to_view);
        __builtin_memcpy(out->position, local_to_screen, sizeof(local_to_screen));
    }

    shz_vec3_t r0 = shz_vec3_init(rgb_from_view[0][0], rgb_from_view[0][1], rgb_from_view[0][2]);
    shz_vec3_t r1 = shz_vec3_init(rgb_from_view[1][0], rgb_from_view[1][1], rgb_from_view[1][2]);
    shz_vec3_t r2 = shz_vec3_init(rgb_from_view[2][0], rgb_from_view[2][1], rgb_from_view[2][2]);
    for (int col = 0; col < 3; ++col) {
        const float *normal = normal_to_view[col];
        shz_vec3_t rgb = shz_vec3_add(shz_vec3_scale(r0, normal[0]), shz_vec3_scale(r1, normal[1]));
        rgb = shz_vec3_add(rgb, shz_vec3_scale(r2, normal[2]));
        out->normal_rgb[col][0] = rgb.x;
        out->normal_rgb[col][1] = rgb.y;
        out->normal_rgb[col][2] = rgb.z;
    }
}
