#include "normal_field_draw.h"
#include "retained_model_draw.h"
#include "model_draw_bounds.h"

#include <errno.h>
#include <string.h>

enum { NORMAL_SLOT = 81, NORMAL_JOINT_COUNT = 2 };

typedef struct {
    retained_model_t model;
    dotr_model_view_t view;
    float world_to_view[16];
    dotr_model_volume_t volume;
    dotr_model_fog_ranges_t fog;
    dotr_retained_draw_inputs_t slot;
    dotr_model_point_light_t point;
    float rgb_from_view[3][3];
} normal_capture_t;

static const dotr_model_pose_motion_t rest = {.kind = DOTR_MODEL_REST};

static int project_cell(const dotr_field_placement_t *tile, dotr_model_vertex_t *projected,
                        bool *visible, void *context) {
    const normal_capture_t *state = context;
    dotr_model_placement_t placement = state->slot.placement;
    for(unsigned i = 0; i < 3; ++i)
        placement.position[i] += tile->position[i];

    float basis[16];
    dotr_model_to_view(basis, state->world_to_view, &placement);
    const dotr_practice_light_state_t *light = &state->slot.lighting.light;
    const dotr_model_point_light_t *point = light->point_candidate && !light->height_fog ?
                                           &state->point : NULL;
    dotr_model_pose_t pose;
    const dotr_model_bound_inputs_t inputs = {
        .object_to_view = basis, .world_to_view = state->world_to_view,
        .placement = &placement, .volume = &state->volume, .point = point,
        .previous_world_center = state->slot.lighting.has_previous_center ?
                                 state->slot.lighting.previous_world_center : NULL,
    };
    dotr_model_draw_bounds_t bounds;
    if(!dotr_model_prepare_draw_bounds(&bounds, &inputs, &pose, 1,
                                       state->model.nodes, NULL, state->model.node_count, &rest))
        return -EINVAL;
    const retained_instance_t instance = {
        .view = &state->view, .object_to_view = basis, .motion = &rest,
        .light_rgb = state->rgb_from_view, .point_in_range = bounds.point_in_range ? point : NULL,
        .fog_override = &state->fog, .route = bounds.route, .volume_flags = bounds.volume_flags,
        .use_depth_fog = light->depth_fog, .use_height_fog = light->height_fog,
    };
    union {
        dotr_model_joint_t directional[NORMAL_JOINT_COUNT];
        dotr_model_point_joint_t point[NORMAL_JOINT_COUNT];
    } joints;
    retained_model_work_t work = {
        .pose = &pose, .pose_capacity = 1, .joint_storage = &joints, .joint_bytes = sizeof(joints),
        .vertices = projected, .accepted = visible, .vertex_capacity = state->model.sample_count,
    };
    dotr_model_draw_plan_t plan;
    const int result = retained_model_project(&state->model, &instance, &work, &plan);
    if(result == 0 && plan.method == DOTR_MODEL_NO_METHOD)
        memset(visible, 0, state->model.sample_count * sizeof(*visible));
    return result;
}

static void prepare_materials(dotr_model_material_t *out, const dotr_model_material_t *base,
                              size_t count, const float gain[2]) {
    const dotr_model_material_control_t control = {
        .scale = 1, .diffuse_gain = gain[0], .ambient_gain = gain[1], .ceiling_gain = 1.0f,
    };
    for(size_t m = 0; m < count; ++m) {
        dotr_model_material_record_t record;
        memset(&record, 0, sizeof(record));
        memcpy(record.ambient, base[m].ambient, sizeof(base[m].ambient));
        memcpy(record.diffuse, base[m].diffuse, sizeof(base[m].diffuse));
        memcpy(record.ceiling, base[m].ceiling, sizeof(base[m].ceiling));
        record.alpha = base[m].alpha;
        dotr_model_adjust_material(&record, &control);
        memcpy(out[m].ambient, record.ambient, sizeof(out[m].ambient));
        memcpy(out[m].diffuse, record.diffuse, sizeof(out[m].diffuse));
        memcpy(out[m].ceiling, record.ceiling, sizeof(out[m].ceiling));
        out[m].alpha = record.alpha;
    }
}

int dotr_normal_field_capture_live(const dotr_normal_field_draw_t *field,
                                   dotr_model_vertex_t *projected, bool *visible,
                                   void *output, size_t capacity, size_t *written,
                                   uint8_t fog_rgba[4]) {
    if(!field || !field->mesh || !field->pose || !field->root || !field->source ||
       !projected || !visible || !output || !written || !fog_rgba ||
       field->root->joint != 1 || field->root->parent != -1)
        return -EINVAL;

    const int stage = dotr_duel_prepare_retained_stage();
    if(stage <= 0)
        return stage < 0 ? -ENOTSUP : 0;

    normal_capture_t state;
    if(!dotr_szmodel_capture_retained_draw(NORMAL_SLOT, &state.slot, field->source))
        return -ENODATA;
    if(state.slot.lighting.suppress_base_draw)
        return 0;

    if(state.slot.motion.kind != DOTR_MODEL_REST || state.slot.placement.recenter)
        return -ENOTSUP;
    if(!dotr_rhview_capture_model_view(&state.view) || !dotr_rhview_model_volume(&state.volume))
        return -ENODATA;
    memcpy(state.world_to_view, state.view.world_to_view, sizeof(state.world_to_view));

    const dotr_practice_light_state_t *light = &state.slot.lighting.light;
    memcpy(state.fog.depth, light->depth_range, sizeof(state.fog.depth));
    memcpy(state.fog.height, light->height_range, sizeof(state.fog.height));
    dotr_model_prepare_directional(state.rgb_from_view, state.view.world_to_view,
                                    light->directional_active ? light->directional_world : NULL,
                                    light->directional_rgb);
    if(light->point_candidate && !light->height_fog &&
       !dotr_model_prepare_point_light(&state.point, state.view.world_to_view, light->point_world,
                                       light->point_rgb, light->point_range[0], light->point_range[1],
                                       light->point_range[2]))
        return -ENOTSUP;

    dotr_model_material_t material[sizeof(field->pose->material)/sizeof(*field->pose->material)];
    const size_t material_count = sizeof(material)/sizeof(*material);
    prepare_materials(material, field->pose->material, material_count, state.slot.lighting.material_gain);
    retained_sample_t samples[sizeof(field->pose->skin)/sizeof(*field->pose->skin)];
    const size_t count = sizeof(samples)/sizeof(*samples);
    if(field->mesh->projected_count != count)
        return -EINVAL;
    for(size_t i = 0; i < count; ++i) {
        const dotr_meadow_vertex_t *v = &field->pose->skin[i];
        samples[i] = (retained_sample_t){.influences = &v->influence, .influence_count = 1,
                                        .material = &material[v->material]};
    }
    state.model = (retained_model_t){.nodes = field->root, .node_count = 1,
        .joint_count = NORMAL_JOINT_COUNT, .samples = samples, .sample_count = count};
    const size_t initial_bytes = *written;
    const int result = dotr_retained_field_capture(field->mesh, NORMAL_SLOT, field->materials,
        project_cell, &state, projected, visible, 0.0f, 0.0f, 16.0f, output, capacity, written);
    if(result == 0 && *written != initial_bytes)
        memcpy(fog_rgba, light->fog_rgba, sizeof(light->fog_rgba));
    return result;
}
