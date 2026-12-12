#include "retained_model_draw.h"
#include "model_palette.h"
#include "retained_skin.h"

#include <sh4zam/shz_xmtrx.h>

#include <errno.h>
#include <string.h>

/* Native lighting and projection decisions, independent of packet encoding. */
dotr_model_method_t dotr_model_select_method(int clipped, int height_fog, int point) {
    if (point)
        return clipped ? DOTR_MODEL_POINT_CLIPPED : DOTR_MODEL_POINT;
    if (height_fog)
        return clipped ? DOTR_MODEL_DIRECT_CLIPPED_HEIGHT : DOTR_MODEL_DIRECT_HEIGHT;
    return clipped ? DOTR_MODEL_DIRECT_CLIPPED : DOTR_MODEL_DIRECT;
}

dotr_model_draw_plan_t dotr_model_plan_draw(dotr_model_route_t route, int volume_flags,
                                           int height_fog, int point) {
    if (route == DOTR_MODEL_CULLED || !(volume_flags & DOTR_MODEL_VOLUME_VISIBLE))
        return (dotr_model_draw_plan_t) {DOTR_MODEL_NO_METHOD, DOTR_MODEL_VIEW_SPACE};

    if (route == DOTR_MODEL_FAST)
        return (dotr_model_draw_plan_t) {
            dotr_model_select_method(0, height_fog, 0), DOTR_MODEL_PROJECT_ROOT,
        };

    const int guarded = volume_flags & DOTR_MODEL_VOLUME_GUARD;
    return (dotr_model_draw_plan_t) {
        dotr_model_select_method(guarded, height_fog, point),
        guarded || point ? DOTR_MODEL_VIEW_SPACE : DOTR_MODEL_PROJECT_JOINTS,
    };
}

static int project_model(const retained_model_t *model, const retained_packed_model_t *packed,
                          const retained_instance_t *instance,
                          retained_model_work_t *work, dotr_model_draw_plan_t *selected) {
    const bool requested_point = instance->point_in_range && !instance->use_height_fog;
    const dotr_model_draw_plan_t plan = dotr_model_plan_draw(instance->route, instance->volume_flags,
                                                            instance->use_height_fog, requested_point);
    if(plan.method == DOTR_MODEL_NO_METHOD) {
        *selected = plan;
        return 0;
    }

    const bool point = plan.method == DOTR_MODEL_POINT || plan.method == DOTR_MODEL_POINT_CLIPPED;
    const bool clipped = plan.method == DOTR_MODEL_POINT_CLIPPED ||
                         plan.method == DOTR_MODEL_DIRECT_CLIPPED ||
                         plan.method == DOTR_MODEL_DIRECT_CLIPPED_HEIGHT;
    const size_t joint_stride = point ? sizeof(dotr_model_point_joint_t) : sizeof(dotr_model_joint_t);
    if(model->node_count > work->pose_capacity || model->joint_count > work->joint_bytes/joint_stride ||
       model->sample_count > work->vertex_capacity)
        return -ENOSPC;
    const bool project_root = plan.projection == DOTR_MODEL_PROJECT_ROOT;
    if(project_root && instance->reuse_view_pose)
        return -EINVAL;
    if(!instance->reuse_view_pose && (!instance->motion ||
       (project_root && instance->motion->kind != DOTR_MODEL_REST)))
        return -EINVAL;

    const dotr_model_view_t *view = instance->view;
    const dotr_model_fog_ranges_t *ranges = instance->fog_override ?
                                           instance->fog_override : &view->base_fog;
    dotr_model_fog_t fog;
    if(!dotr_model_prepare_fog(&fog, ranges->depth, ranges->height,
                              instance->use_depth_fog, instance->use_height_fog))
        return -EINVAL;
    float gs_projection[16];
    memcpy(gs_projection, view->view_to_gs, sizeof(gs_projection));
    if(!instance->reuse_view_pose) {
        const bool posed = project_root ?
            dotr_model_pose_build_fast(work->pose, model->nodes, model->node_count,
                                       instance->object_to_view, gs_projection) :
            dotr_model_pose_build(work->pose, model->nodes, model->node_count,
                                  instance->object_to_view, instance->motion, NULL);
        if(!posed)
            return -EINVAL;
    }

    dotr_model_joint_t *directional = NULL;
    dotr_model_point_joint_t *point_joints = NULL;
    if(point)
        point_joints = work->joint_storage;
    else
        directional = work->joint_storage;
    const float *post = plan.projection == DOTR_MODEL_PROJECT_JOINTS ? gs_projection : NULL;
    if(!dotr_model_prepare_palette(directional, point_joints, model->joint_count,
                                  work->pose, model->nodes, model->node_count, instance->light_rgb, post))
        return -EINVAL;

    const dotr_model_clip_t clip = dotr_model_prepare_clip(view->focal_distance,
                                                           view->near_depth, view->far_depth);
    union {
        dotr_model_nonpoint_t directional;
        dotr_model_point_t point;
    } method;
    if(point) {
        method.point = (dotr_model_point_t){.clipped = clipped, .clip = clip, .fog = fog,
                                           .light = *instance->point_in_range};
        memcpy(method.point.view_to_screen, view->view_to_gs, sizeof(view->view_to_gs));
    } else {
        method.directional = (dotr_model_nonpoint_t){.clipped = clipped, .clip = clip, .fog = fog,
                                                   .height_fog = instance->use_height_fog};
        memcpy(method.directional.view_to_screen, view->view_to_gs, sizeof(view->view_to_gs));
        memcpy(method.directional.screen_to_world_y, view->gs_to_world_y, sizeof(view->gs_to_world_y));
    }
#if SHZ_BACKEND == SHZ_SH4
    shz_mat4x4_t saved_xmtrx;
    size_t active_joint = model->joint_count;
    size_t previous_joint = model->joint_count;
#endif
    const size_t run_count = packed ? packed->run_count : 0;
    for(size_t r = 0; r < (run_count ? run_count : 1); ++r) {
        const retained_skin_run_t *run = run_count ? &packed->runs[r] : NULL;
        const size_t first = run ? run->first : 0;
        const size_t end = run ? first + run->count : model->sample_count;
        const uint8_t *cursor = packed ? packed->skin : NULL;
        if(run)
            cursor += run->byte_offset;
        for(size_t i = first; i < end; ++i) {
            retained_sample_t current;
            const retained_sample_t *sample;
            if(packed) {
                const dotr_packed_skin_row_t *row = (const void *)cursor;
                current = (retained_sample_t){
                    .influences = row->influences, .influence_count = row->count,
                    .weighted = dotr_packed_skin_uses_weights(row), .material = &packed->materials[row->material],
                };
                cursor += dotr_packed_skin_row_bytes(row);
                sample = &current;
            } else {
                sample = &model->samples[i];
            }
#if SHZ_BACKEND == SHZ_SH4
            /* A second consecutive rigid vertex pays for one palette load.
             * Keep that matrix through isolated or weighted vertices, whose
             * register-local FIPR path leaves XMTRX available for the next hit. */
            bool use_xmtrx = false;
            if (!sample->weighted && sample->influence_count == 1 &&
                sample->influences[0].joint < model->joint_count) {
                const size_t joint = sample->influences[0].joint;
                if (joint != active_joint && joint == previous_joint) {
                    if (active_joint == model->joint_count)
                        shz_xmtrx_store_4x4(&saved_xmtrx);
                    const float (*matrix)[4] = point ? point_joints[joint].joint.position :
                                                      directional[joint].position;
                    shz_xmtrx_load_4x4((const void *)matrix);
                    active_joint = joint;
                }
                use_xmtrx = joint == active_joint;
                previous_joint = joint;
            } else {
                previous_joint = model->joint_count;
            }
            if (point)
                method.point.joint_in_xmtrx = use_xmtrx;
            else
                method.directional.joint_in_xmtrx = use_xmtrx;
#endif
            dotr_model_vertex_t *vertex = &work->vertices[i];
            const bool accepts = point ?
                dotr_model_point_vertex(&method.point, point_joints, model->joint_count, sample->influences,
                                        sample->influence_count, sample->weighted, sample->material, vertex) :
                dotr_model_nonpoint_vertex(&method.directional, directional, model->joint_count,
                                           sample->influences, sample->influence_count, sample->weighted,
                                           sample->material, vertex);
            work->accepted[i] = accepts;
            if(accepts) {
                vertex->screen[0] -= view->gs_origin_x;
                vertex->screen[1] -= view->gs_origin_y;
            }
        }
    }
#if SHZ_BACKEND == SHZ_SH4
    if (active_joint != model->joint_count)
        shz_xmtrx_load_4x4(&saved_xmtrx);
#endif
    *selected = plan;
    return 0;
}

int retained_model_project(const retained_model_t *model, const retained_instance_t *instance,
                           retained_model_work_t *work, dotr_model_draw_plan_t *selected) {
    return project_model(model, NULL, instance, work, selected);
}

int retained_model_project_packed(const retained_packed_model_t *model, const retained_instance_t *instance,
                                  retained_model_work_t *work, dotr_model_draw_plan_t *selected) {
    return project_model(&model->model, model, instance, work, selected);
}

bool retained_model_alpha(const dotr_model_alpha_view_t *view,
                          const float (*positions)[16], size_t joint_count,
                          const dotr_model_influence_t *influences, size_t count,
                          const dotr_model_material_record_t *material, int u, int v,
                          dotr_model_alpha_vertex_t *corner, uint32_t *rgba) {
    if(!count)
        return false;
    float projected[4] = {0};
    for(size_t i = 0; i < count; ++i) {
        const dotr_model_influence_t *input = &influences[i];
        if(input->joint >= joint_count)
            return false;
        const float xyz[4] = {input->xyz[0], input->xyz[1], input->xyz[2], 1.0f};
        dotr_model_alpha_accumulate(projected, xyz, positions[input->joint], input->weight);
    }
    if(!dotr_model_alpha_finish(corner, view, projected, u, v))
        return false;
    *rgba = dotr_model_alpha_color(material);
    return true;
}
