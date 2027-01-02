#include "practice_model_draw.h"
#include "actor_geometry.h"
#include "model_motion_tracks.h"
#include "field_model_bounds.h"
#include "model_draw_bounds.h"
#include "model_palette.h"
#include "model_vertex.h"
#include "retained_skin.h"
#include "dreamcast/matrix_math.h"

#include <errno.h>
#include <string.h>

/* Battle fields use one already-packed, rigid influence per vertex.
 * Keep the immutable rows in the leased asset, including for reflection. */
static const dotr_field_mixed_t arena_policy = {.trim_display = true};

static bool uses_skin_rows(const dotr_practice_model_draw_t *model) {
    return model->packed || model->rigid_joint || model->sheet_phase == &arena_policy;
}

static size_t exported_joints(const dotr_practice_model_asset_t *asset) {
    size_t count = 1;
    for(unsigned i = 0; i < asset->node_count; ++i) {
        const unsigned joint = asset->skeleton[i].joint;
        if(joint >= count)
            count = joint + 1u;
    }
    return count;
}

static int bind_model(dotr_practice_model_draw_t *out, const dotr_practice_model_asset_t *asset,
                      const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                      const pvr_poly_hdr_t **materials, size_t strip_capacity, size_t header_capacity, pvr_list_t list,
                      const dotr_practice_actor_binding_t *packed, const float pivot[3],
                      const dotr_model_node_sphere_t *authored_spheres, const pvr_poly_hdr_t *cells,
                      bool battle, const dotr_board_source_t *board) {
    if(!out || !asset || !base || !headers || !materials)
        return -EINVAL;
    const size_t count = board ? board->geometry->strip_count : asset->geometry->cache.strip_count;
    if(count > strip_capacity)
        return -ENOSPC;
    dotr_practice_model_draw_t binding = {
        .asset = asset, .materials = materials, .list = list, .packed = packed, .animated_cells = cells,
    };
    size_t samples;
    if(packed) {
        const retained_model_t *model = &packed->topology.model;
        if(model->nodes != asset->skeleton || model->node_count != asset->node_count)
            return -EINVAL;
        binding.spheres = packed->spheres;
        binding.joint_count = model->joint_count;
        binding.source.center_offset = pivot;
        samples = model->sample_count;
    } else {
        binding.spheres = authored_spheres;
        if(!binding.spheres)
            return -EINVAL;
        binding.joint_count = exported_joints(asset);
        samples = asset->skin.bytes / sizeof(dotr_model_rigid_row_t);
    }
    memcpy(binding.source.root_center, binding.spheres->center, sizeof(binding.source.root_center));
    for(unsigned i = 0; i < sizeof(asset->motion) / sizeof(asset->motion[0]); ++i) {
        if(asset->motion[i].frames)
            binding.source.motion_mask |= (unsigned char)(1u << i);
    }
    int status;
    if(board) {
        if(!packed || board->samples != samples) return -EINVAL;
        binding.mesh = (dotr_retained_field_mesh_t){NULL, samples, board->geometry};
    } else {
        status = dotr_retained_field_bind(&binding.mesh, asset->geometry, samples);
        if(status < 0) return status;
    }

    size_t headers_used = 0;
    const pvr_poly_hdr_t *last[3] = {0};
    const dotr_actor_group_t *group = board ? board->groups : NULL;
    for(unsigned i = 0; i < count; ) {
        pvr_material_t material;
        size_t end = i + 1;
        if(group) {
            pvr_poly_cxt_t context = *base;
            const pvr_chunk_strip_view_t strip = {.type = group->type, .flags = group->state.strip_flags};
            if(pvr_chunk_render_state_list(&group->state, &context.list_type) < 0 ||
               pvr_chunk_material_resolve(&material, &context, &asset->textures, &group->state, &strip) < 0)
                return -errno;
            end = group++->end;
        } else {
            status = dotr_practice_compile_material(&material, asset, i, base);
            if(status < 0) return status;
        }
        if(material.list == PVR_LIST_PT_POLY && list == PVR_LIST_OP_POLY) {
            binding.has_cutout = true;
            if(packed || battle)
                material.header.m2.txralpha_dis = false;
        } else if(battle && material.list == PVR_LIST_TR_POLY) {
            material.header.m1.depth_write_dis = true;
            material.header.m2.alpha = true;
            material.header.m2.shading = PVR_TXRENV_MODULATEALPHA;
            material.header.m2.txralpha_dis = false;
        } else if(packed && material.list == PVR_LIST_TR_POLY &&
                asset->slot >= 20 && asset->slot <= 32 &&
                material.header.m2.blend_src == PVR_BLEND_SRCALPHA &&
                (material.header.m2.blend_dst == PVR_BLEND_INVSRCALPHA ||
                 material.header.m2.blend_dst == PVR_BLEND_ONE)) {
            material.header.m1.depth_write_dis = true;
            material.header.m2.alpha = true;
            /* MODULATE alone would discard the Compact diffuse alpha. */
            material.header.m2.shading = PVR_TXRENV_MODULATEALPHA;
            material.header.m2.txralpha_dis = false;
        } else if(material.list != list && !(cells && material.list == PVR_LIST_TR_POLY))
            return -ENOTSUP;
#ifdef DOTR_BOARD_SHADOWS
        if(!packed && !battle && asset->slot >= 74 && asset->slot <= 83 &&
           material.list == PVR_LIST_OP_POLY)
            material.header.cmd |= PVR_TA_CMD_MODIFIER;
#endif
        if(packed || battle) {
            size_t existing = 0;
            while(existing < headers_used &&
                  memcmp(&headers[existing], &material.header, sizeof(material.header)))
                ++existing;
            if(existing == headers_used) {
                if(headers_used == header_capacity)
                    return -ENOSPC;
                headers[headers_used++] = material.header;
            }
            materials[i] = &headers[existing];
        } else if(i && !memcmp(materials[i - 1], &material.header, sizeof(material.header))) {
            materials[i] = materials[i - 1];
        } else {
            headers[i] = material.header;
            materials[i] = &headers[i];
        }
        if(battle || packed) {
            /* Account once at bind time, not once per frame or reflection. */
            unsigned lane = material.list == PVR_LIST_TR_POLY ? 2 :
                            material.list == PVR_LIST_PT_POLY ? 1 : 0;
            uint16_t *packets = lane == 2 ? &binding.blend_packets :
                                lane == 1 ? &binding.cutout_packets : &binding.opaque_packets;
            /* A board record can describe many strips with identical state.
             * Keep a header pointer for each ordinal used by animated sheets. */
            size_t add = last[lane] != materials[i];
            if(board) {
                const dotr_actor_strip_t *runs = board->geometry->strips;
                add += runs[end-1].first + runs[end-1].count - runs[i].first;
                for(size_t j = i + 1; j < end; ++j) materials[j] = materials[i];
            } else {
                add += asset->geometry->cache.strips[i].vertex_count;
            }
            if(add > (size_t)UINT16_MAX - *packets)
                return -EOVERFLOW;
            *packets += add;
            last[lane] = materials[i];
        }
        i = end;
    }
    if(battle) binding.sheet_phase = &arena_policy;
    *out = binding;
    return 0;
}

static const dotr_model_node_sphere_t *field_spheres(const dotr_practice_model_asset_t *asset) {
    if(!asset)
        return NULL;
    size_t count;
    const dotr_model_node_sphere_t *spheres = dotr_practice_field_nodes(asset->slot, &count);
    return spheres && count == asset->node_count ? spheres : NULL;
}

/* The leased field rows are immutable. Classify once at bind time so
 * identical-joint placements can use a single scheduled span. Zero keeps
 * the ordinary multi-joint path, including terrain with moving parts. */
static int field_skin(const dotr_practice_model_asset_t *asset, uint16_t *joint) {
    _Static_assert(sizeof(dotr_model_rigid_row_t) ==
        sizeof(dotr_packed_skin_row_t) + sizeof(dotr_model_influence_t), "rigid Compact stride");
    const dotr_model_rigid_row_t *skin = asset->skin.data;
    const size_t count = asset->skin.bytes / sizeof(*skin);
    const size_t nmat = asset->materials.bytes / sizeof(dotr_model_material_record_t);
    if(!skin || !count || asset->skin.bytes % sizeof(*skin)) return -EBADMSG;
    if(count > DOTR_WORLD_VERTICES) return -ENOSPC;
    uint16_t common = skin[0].influence.joint;
    for(size_t i = 0; i < count; ++i) {
        if(skin[i].count != 1 || skin[i].influence.weight != 4096 || skin[i].material >= nmat)
            return -EBADMSG;
        if(skin[i].influence.joint != common)
            common = 0;
    }
    *joint = 0;
    if(common && asset->skeleton) {
        for(unsigned i = 0; i < asset->node_count; ++i) {
            if(asset->skeleton[i].joint == common) {
                *joint = common;
                break;
            }
        }
    }
    return 0;
}

int dotr_practice_opaque_bind(dotr_practice_model_draw_t *out,
                             const dotr_practice_model_asset_t *asset,
                             const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                             const pvr_poly_hdr_t **materials, size_t strip_capacity) {
    if(!asset || !asset->skeleton) return -EINVAL;
    uint16_t joint;
    int status = field_skin(asset, &joint);
    if(status < 0) return status;
    status = bind_model(out, asset, base, headers, materials, strip_capacity, strip_capacity,
                        PVR_LIST_OP_POLY, NULL, NULL, field_spheres(asset), NULL, false, NULL);
    if(!status) out->rigid_joint = joint;
    return status;
}

int dotr_practice_opaque_bind_with_spheres(dotr_practice_model_draw_t *out,
    const dotr_practice_model_asset_t *asset, const dotr_model_node_sphere_t *spheres,
    size_t sphere_count, const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
    const pvr_poly_hdr_t **materials, size_t strip_capacity) {
    if(!asset || !spheres || !sphere_count || sphere_count != asset->node_count)
        return -EINVAL;
    return bind_model(out, asset, base, headers, materials, strip_capacity, strip_capacity,
                      PVR_LIST_OP_POLY, NULL, NULL, spheres, NULL, false, NULL);
}

int dotr_battle_field_bind(dotr_practice_model_draw_t *out, const dotr_practice_model_asset_t *asset,
    const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers, const pvr_poly_hdr_t **materials,
    size_t strip_capacity, size_t header_capacity) {
    if(!asset || !asset->root || !((asset->slot >= 7 && asset->slot <= 19) ||
                                    (asset->slot >= 34 && asset->slot <= 65)))
        return -EINVAL;
    uint16_t joint;
    int status = field_skin(asset, &joint);
    if(status < 0) return status;
    status = bind_model(out, asset, base, headers, materials, strip_capacity, header_capacity,
                        PVR_LIST_OP_POLY, NULL, NULL, asset->root, NULL, true, NULL);
    if(!status) out->rigid_joint = joint;
    return status;
}

int dotr_viewer_mixed_bind(dotr_practice_model_draw_t *out, const dotr_practice_model_asset_t *asset,
    const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers, const pvr_poly_hdr_t **materials,
    size_t strip_capacity, const pvr_poly_hdr_t cells[4]) {
    if(!asset || !asset->root || !cells || (asset->slot != 36 && asset->slot != 37))
        return -EINVAL;
    return bind_model(out, asset, base, headers, materials, strip_capacity, strip_capacity,
                      PVR_LIST_OP_POLY, NULL, NULL, asset->root, cells, false, NULL);
}

int dotr_practice_packed_opaque_bind(dotr_practice_model_draw_t *out,
                                     const dotr_practice_model_asset_t *asset,
                                     const dotr_practice_actor_binding_t *packed, const float pivot[3],
                                     const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                                     const pvr_poly_hdr_t **materials, size_t strip_capacity, size_t header_capacity,
                                     const dotr_board_source_t *board) {
    if(!packed)
        return -EINVAL;
    return bind_model(out, asset, base, headers, materials, strip_capacity, header_capacity,
                      PVR_LIST_OP_POLY, packed, pivot, NULL, NULL, false, board);
}

int dotr_practice_alpha_bind(dotr_practice_model_draw_t *out,
                            const dotr_practice_model_asset_t *asset,
                            const pvr_poly_cxt_t *base, pvr_poly_hdr_t *headers,
                            const pvr_poly_hdr_t **materials, size_t strip_capacity) {
    if(!asset || (asset->slot != 3 && asset->slot != 4) || !base)
        return -EINVAL;
    pvr_poly_cxt_t context = *base;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    return bind_model(out, asset, &context, headers, materials, strip_capacity, strip_capacity, PVR_LIST_TR_POLY, NULL, NULL, field_spheres(asset), NULL, false, NULL);
}

int dotr_practice_draw_capture_view(dotr_practice_draw_view_t *out) {
    if(!out)
        return -EINVAL;
    dotr_practice_draw_view_t view;
    if(!dotr_rhview_capture_model_view(&view.view) || !dotr_rhview_model_volume(&view.volume))
        return -ENODATA;
    memcpy(view.world_to_view, view.view.world_to_view, sizeof(view.world_to_view));
    *out = view;
    return 0;
}

static int prepare_motion(dotr_practice_model_state_t *state,
                          const dotr_model_motion_state_t *in, dotr_practice_model_work_t *work) {
    const dotr_practice_model_asset_t *asset = state->model->asset;
    state->motion = (dotr_model_pose_motion_t){
        .kind = in->kind, .time = {in->frame[0], in->frame[1]},
        .weight = {in->weight[0], in->weight[1]}, .translation_factor = asset->translation_factor,
    };
    const unsigned clips = in->kind == DOTR_MODEL_REST ? 0u : in->kind == DOTR_MODEL_BLEND ? 2u : 1u;
    if(clips && (!work->tracks || work->track_capacity < clips * asset->node_count))
        return -ENOSPC;
    for(unsigned i = 0; i < clips; ++i) {
        const int index = in->clip[i];
        if(index < 0 || index >= 8)
            return -ENODATA;
        dotr_practice_motion_asset_t clip = asset->motion[index];
        if(asset->resident)
            clip.span = asset->resident[index];
        dotr_model_motion_tracks_t *tracks = work->tracks + i * asset->node_count;
        if(!clip.frames || !clip.span.data)
            return -ENODATA;
        const size_t bound = dotr_bind_motion_tracks(clip.span.data, clip.span.bytes, clip.channels,
                                                     asset->resident != NULL, asset->node_count, tracks);
        if(!bound)
            return -ENODATA;
        state->motion.tracks[i] = tracks;
        state->motion.track_count[i] = bound;
    }
    return 0;
}

static void prepare_draw_materials(dotr_practice_model_work_t *work, const dotr_practice_model_draw_t *model,
                            size_t material_count, const float gain[2]) {
    const dotr_practice_model_asset_t *asset = model->asset;
    const dotr_model_material_record_t *material = asset->materials.data;
    /* Scale-only draw: the authored diffuse red lane gates both gains.
     * Unpack straight into the lighting rows; alpha and ceiling are fixed. */
    for(size_t i = 0; i < material_count; ++i) {
        const dotr_model_material_record_t *record = &material[i];
        dotr_model_material_t *out = &work->materials[i];
        const bool lit = record->diffuse[0] != 0.0f && (gain[0]!=1.f || gain[1]!=1.f);
        for(unsigned ch = 0; ch < 3; ++ch) {
            out->ambient[ch] = lit ? record->ambient[ch] * gain[1] : record->ambient[ch];
            out->diffuse[ch] = lit ? record->diffuse[ch] * gain[0] : record->diffuse[ch];
            out->ceiling[ch] = record->ceiling[ch];
        }
        out->alpha = record->alpha;
    }
    if(uses_skin_rows(model))
        return;
    const dotr_model_rigid_row_t *skin = asset->skin.data;
    for(size_t i = 0; i < model->mesh.projected_count; ++i) {
        work->samples[i] = (retained_sample_t){.influences = &skin[i].influence, .influence_count = 1,
                                              .material = &work->materials[skin[i].material]};
    }
}

int dotr_practice_model_capture(dotr_practice_model_state_t *out,
                                const dotr_practice_model_draw_t *model,
                                const dotr_practice_draw_view_t *view,
                                dotr_practice_model_work_t *work) {
    if(!out || !model || !model->asset || !view || !work)
        return -EINVAL;
    dotr_retained_draw_inputs_t input;
    if(!dotr_szmodel_capture_retained_draw(model->asset->slot, &input, &model->source))
        return -ENODATA;
    return dotr_practice_model_prepare(out, model, view, work, &input);
}

int dotr_practice_model_prepare(dotr_practice_model_state_t *out,
                                const dotr_practice_model_draw_t *model,
                                const dotr_practice_draw_view_t *view,
                                dotr_practice_model_work_t *work,
                                const dotr_retained_draw_inputs_t *input) {
    if(!out || !model || !model->asset || !view || !work || !input)
        return -EINVAL;
    dotr_practice_model_state_t state = {
        .model = model, .lighting = input->lighting, .placement = input->placement,
    };
    if(input->lighting.suppress_base_draw) {
        *out = state;
        return 0;
    }

    const size_t materials = model->asset->materials.bytes / sizeof(dotr_model_material_record_t);
    if((!uses_skin_rows(model) &&
        (!work->samples || work->sample_capacity < model->mesh.projected_count)) ||
       !work->materials || !work->project.pose ||
       !work->project.vertices || !work->project.accepted || !work->project.joint_storage ||
       work->material_capacity < materials ||
       work->project.vertex_capacity < model->mesh.projected_count ||
       work->project.pose_capacity < model->asset->node_count)
        return -ENOSPC;
    if(!model->packed && input->placement.recenter)
        return -ENOTSUP;

    const int status = prepare_motion(&state, &input->motion, work);
    if(status < 0)
        return status;
    state.idle_clip = input->motion.kind == DOTR_MODEL_FLOAT && input->motion.clip[0] == 0 &&
                      input->motion.frame[0] >= 0.0f;
    const dotr_practice_light_state_t *light = &input->lighting.light;
    if(model->list == PVR_LIST_OP_POLY) {
        memcpy(state.fog.depth, light->depth_range, sizeof(state.fog.depth));
        memcpy(state.fog.height, light->height_range, sizeof(state.fog.height));
        if(light->directional_active) {
            const float (*basis)[4] = view->view.world_to_view;
            if(!work->sun.valid ||
               memcmp(work->sun.basis,basis,sizeof work->sun.basis) ||
               memcmp(work->sun.world,light->directional_world,sizeof work->sun.world) ||
               memcmp(work->sun.rgb,light->directional_rgb,sizeof work->sun.rgb)) {
                dotr_model_prepare_directional(work->sun.result,basis,
                    light->directional_world,light->directional_rgb);
                memcpy(work->sun.basis,basis,sizeof work->sun.basis);
                memcpy(work->sun.world,light->directional_world,sizeof work->sun.world);
                memcpy(work->sun.rgb,light->directional_rgb,sizeof work->sun.rgb);
                work->sun.valid=true;
            }
            memcpy(state.directional,work->sun.result,sizeof state.directional);
        }
        if(light->point_candidate && !light->height_fog) {
            if(!dotr_model_prepare_point_light(&state.point, view->view.world_to_view, light->point_world,
                                               light->point_rgb, light->point_range[0], light->point_range[1],
                                               light->point_range[2]))
                return -ENOTSUP;
            state.point_ready = true;
        }
    }
    prepare_draw_materials(work, model, materials, input->lighting.material_gain);
    /* Field actors and the cloud shell store texture modulation with
     * 128 as unity. Convert the light rows once per material, keeping
     * coverage and fog separate, before clamping for PVR. */
    const unsigned slot = model->asset->slot;
    if((model->packed && slot >= 20 && slot <= 32) || (!model->packed && slot == 2)) {
        for(size_t i = 0; i < materials; ++i) {
            dotr_model_material_t *m = &work->materials[i];
            for(unsigned ch = 0; ch < 3; ++ch) {
                m->ambient[ch] *= 2.f;
                m->diffuse[ch] *= 2.f;
                m->ceiling[ch] *= 2.f;
            }
        }
    }
    *out = state;
    return 0;
}

static bool prepare_bounds(dotr_model_draw_bounds_t *out, float basis[16],
                           const dotr_practice_model_state_t *state, const dotr_practice_draw_view_t *view,
                           const float position[3], const int rotation[3], dotr_practice_model_work_t *work) {
    const dotr_practice_model_draw_t *model = state->model;
    dotr_model_placement_t placement = state->placement;
    for(unsigned i = 0; i < 3; ++i) {
        if(position)
            placement.position[i] += position[i];
        if(rotation)
            placement.rotation[i] = (int)((unsigned)placement.rotation[i] + (unsigned)rotation[i]);
    }
    dotr_model_to_view(basis, view->world_to_view, &placement);
    const dotr_model_bound_inputs_t inputs = {
        .object_to_view = basis, .world_to_view = view->world_to_view,
        .idle_reach = state->idle_reach, .coordinate_nodes = state->coordinate_nodes,
        .slot = model->asset->slot,
        .placement = &placement, .volume = &view->volume, .has_alpha = model->list == PVR_LIST_TR_POLY,
        .point = state->point_ready ? &state->point : NULL,
        .previous_world_center = state->lighting.has_previous_center ?
                                 state->lighting.previous_world_center : NULL,
    };
    const dotr_practice_model_asset_t *asset = model->asset;
    return dotr_model_prepare_draw_bounds(out, &inputs, work->project.pose,
                                          work->project.pose_capacity, asset->skeleton,
                                          model->spheres, asset->node_count, &state->motion);
}

int dotr_practice_opaque_append(const dotr_practice_model_state_t *state,
                               const dotr_practice_draw_view_t *view,
                               const float position[3], const int rotation[3],
                               dotr_practice_model_work_t *work, float viewport_y,
                               void *packets, size_t capacity, size_t *written) {
    if(!written)
        return -EINVAL;
    dotr_field_packet_buffer_t span = {packets, capacity, *written};
    const int status = dotr_practice_opaque_append_split(state, view, position, rotation,
                                                         work, viewport_y, &span, NULL);
    if(!status)
        *written = span.bytes;
    return status;
}

int dotr_practice_opaque_append_split(const dotr_practice_model_state_t *state,
                                      const dotr_practice_draw_view_t *view,
                                      const float position[3], const int rotation[3],
                                      dotr_practice_model_work_t *work, float viewport_y,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout) {
    if(!state || !state->model || !view || !work || !opaque)
        return -EINVAL;
    if(state->lighting.suppress_base_draw)
        return 0;
    const dotr_practice_model_draw_t *model = state->model;
    if(model->animated_cells || model->blend_packets || (model->has_cutout && !cutout))
        return -ENOTSUP;
    const int result = dotr_practice_model_project(state, view, position, rotation, work);
    if(result <= 0)
        return result;
    const unsigned slot = model->asset->slot;
    if(slot < 5 || (slot >= 74 && slot < 84))
        return dotr_retained_stage_emit_split(&model->mesh, work->project.vertices, work->project.accepted,
                                              model->materials, viewport_y, opaque,
                                              model->has_cutout ? cutout : NULL);
    return dotr_retained_field_emit_split(&model->mesh, work->project.vertices, work->project.accepted,
                                          model->materials, viewport_y, opaque,
                                          model->has_cutout ? cutout : NULL);
}

static bool neutral_channels(const float rgb[3]) {
    return rgb[0] == rgb[1] && rgb[0] == rgb[2];
}

/* Inspect the final per-draw values after gains and texture modulation.
 * A colored material or light anywhere in this draw keeps the RGB path. */
static bool neutral_lighting(const float light[3][3], const dotr_model_material_t *materials,
                             size_t count) {
    for(unsigned i = 0; i < 3; ++i)
        if(!neutral_channels(light[i]))
            return false;
    for(size_t i = 0; i < count; ++i) {
        const dotr_model_material_t *m = materials + i;
        if(!neutral_channels(m->ambient) || !neutral_channels(m->diffuse) ||
           !neutral_channels(m->ceiling))
            return false;
    }
    return true;
}

/* Motion bounds populate all requested view-space anchors even on early
 * rejection. Rest poses use the root because their joints can be projected. */
static int publish_anchors(const dotr_practice_model_state_t *state,
                           const dotr_practice_draw_view_t *view, const float basis[16],
                           const dotr_practice_model_work_t *work) {
    const dotr_practice_model_asset_t *asset = state->model->asset;
    const dotr_model_pose_t *pose = state->motion.kind != DOTR_MODEL_REST ? work->project.pose : NULL;
    float root[4];
    if(!pose) {
        const float *center = state->placement.root_center;
        const float local[4] = {center[0], center[1], center[2], 1.0f};
        dotr_transform(basis, local, root);
    }
    return state->publish_coordinates(asset->slot, pose, asset->node_count,
                                      pose ? NULL : root, view->view.view_to_world);
}

int dotr_practice_model_anchors(const dotr_practice_model_state_t *state,
                               const dotr_practice_draw_view_t *view,
                               const float position[3], const int rotation[3],
                               dotr_practice_model_work_t *work) {
    if(!state || !state->model || !view || !work)
        return -EINVAL;
    if(!state->publish_coordinates || state->lighting.suppress_base_draw)
        return 0;

    if(state->model->list != PVR_LIST_OP_POLY)
        return -EINVAL;
    float basis[16];
    dotr_model_draw_bounds_t bounds;
    if(!prepare_bounds(&bounds, basis, state, view, position, rotation, work))
        return -EINVAL;
    return publish_anchors(state, view, basis, work);
}

int dotr_practice_model_project(const dotr_practice_model_state_t *state,
                               const dotr_practice_draw_view_t *view,
                               const float position[3], const int rotation[3],
                               dotr_practice_model_work_t *work) {
    if(!state || !state->model || !view || !work)
        return -EINVAL;
    if(state->lighting.suppress_base_draw)
        return 0;

    const dotr_practice_model_draw_t *model = state->model;
    if(model->list != PVR_LIST_OP_POLY)
        return -EINVAL;
    float basis[16];
    dotr_model_draw_bounds_t bounds;
    if(!prepare_bounds(&bounds, basis, state, view, position, rotation, work))
        return -EINVAL;
    const dotr_practice_model_asset_t *asset = model->asset;

    const retained_model_t drawable = {
        .nodes = asset->skeleton, .node_count = asset->node_count, .joint_count = model->joint_count,
        .samples = work->samples, .sample_count = model->mesh.projected_count,
    };
    const retained_instance_t instance = {
        .view = &view->view, .object_to_view = basis, .motion = &state->motion,
        .neutral_rgb = (model->packed || (state->stone_surface && model->rigid_joint)) &&
                       !bounds.point_in_range &&
                       neutral_lighting(state->directional, work->materials,
                           asset->materials.bytes / sizeof(dotr_model_material_record_t)),
        .light_rgb = state->directional, .point_in_range = bounds.point_in_range ? &state->point : NULL,
        .fog_override = &state->fog, .route = bounds.route, .volume_flags = bounds.volume_flags,
        .use_depth_fog = state->lighting.light.depth_fog, .use_height_fog = state->lighting.light.height_fog,
        .reuse_view_pose = state->motion.kind != DOTR_MODEL_REST,
        .homogeneous = state->homogeneous,
        .scene_saves_xmtrx = state->scene_saves_xmtrx,
        .stone_surface = state->stone_surface,
        .surface_groups = state->surface_groups,
        .shade_back = state->shade_back, .stone_box = state->stone_box,
        .rigid_joint = model->rigid_joint,
    };
    work->shot.model = NULL;
    dotr_model_draw_plan_t plan;
    int status;
    if(uses_skin_rows(model)) {
        retained_packed_model_t topology = model->packed ? model->packed->topology :
            (retained_packed_model_t){.model = drawable, .skin = asset->skin.data};
        /* A surface needs undivided XYZW for clipping. Leave its schedule
         * empty for the existing homogeneous surface kernel. The other
         * field draws use the same cold first row and warm XMTRX as actors. */
        retained_skin_run_t span;
        if(model->field_runs && !state->homogeneous) {
            topology.runs = model->field_runs;
            topology.run_count = model->field_run_count;
        } else if(model->rigid_joint && !state->homogeneous && !model->packed && model->sheet_phase != &arena_policy) {
            _Static_assert(DOTR_WORLD_VERTICES <= UINT16_MAX, "field span count");
            span = (retained_skin_run_t){.count = drawable.sample_count};
            topology.runs = &span;
            topology.run_count = 1;
        }
        topology.materials = work->materials;
        status = retained_model_project_packed(&topology, &instance, &work->project, &plan);
    } else {
        status = retained_model_project(&drawable, &instance, &work->project, &plan);
    }
    if(status < 0)
        return status;
    if(state->publish_coordinates) {
        status = publish_anchors(state, view, basis, work);
        if(status < 0)
            return status;
    }
    return plan.method != DOTR_MODEL_NO_METHOD;
}

int dotr_practice_alpha_append(const dotr_practice_model_state_t *state,
                              const dotr_practice_draw_view_t *view,
                              const float position[3], dotr_practice_model_work_t *work,
                              float viewport_y, void *packets, size_t capacity, size_t *written) {
    if(!state || !state->model || !view || !work || !packets || !written ||
       state->model->list != PVR_LIST_TR_POLY)
        return -EINVAL;
    if(state->lighting.suppress_base_draw)
        return 0;

    const dotr_practice_model_draw_t *model = state->model;
    const dotr_practice_model_asset_t *asset = model->asset;
    if(model->joint_count > work->project.joint_bytes / sizeof(float[16]))
        return -ENOSPC;
    float basis[16];
    dotr_model_draw_bounds_t bounds;
    if(!prepare_bounds(&bounds, basis, state, view, position, NULL, work))
        return -EINVAL;
    if(!(bounds.volume_flags & DOTR_MODEL_VOLUME_VISIBLE))
        return 0;
    if(state->motion.kind == DOTR_MODEL_REST &&
       !dotr_model_pose_build(work->project.pose, asset->skeleton, asset->node_count,
                              basis, &state->motion, NULL))
        return -EINVAL;

    float view_to_screen[16];
    memcpy(view_to_screen, view->view.view_to_screen, sizeof(view_to_screen));
    work->shot.model = NULL;
    float (*positions)[16] = work->project.joint_storage;
    if(!dotr_model_prepare_alpha_palette(positions, model->joint_count, work->project.pose,
                                        asset->skeleton, asset->node_count, view_to_screen))
        return -EINVAL;
    const retained_alpha_view_t alpha =
        retained_alpha_view(&view->view, state->lighting.light.depth_fog);
    for(size_t i = 0; i < model->mesh.projected_count; ++i)
        work->project.accepted[i] = retained_model_alpha(&alpha, positions, model->joint_count,
                                                        &work->samples[i], &work->project.vertices[i]);
    return dotr_retained_field_emit_prepared(&model->mesh, work->project.vertices, work->project.accepted,
                                            model->materials, viewport_y, packets, capacity, written);
}
