#include "practice_actor_frame.h"
#include "board_lod.h"
#include "effect_packet_move.h"
#include "practice_actor_atlas.h"
#include "battle_room.h"
#include "dreamcast/practice_actor_game_bridge.h"
#include "dreamcast/native_math.h"

#include <errno.h>
#include <string.h>

/* Read the original live texture state before the temporary draw setup is
 * unwound. The retained motion snapshot supplies the pointer-free clock. */
extern uint8_t SzEffect_GetBlackOutForMonster(void);
extern int8_t SzModel_GetAnim(int slot);
extern int SzModel_GetPauseFlag(int slot);
extern int SzModel_GetStoneFlag(int slot);

enum { FORCED_DEPTH = 0xfffff6 };

typedef struct {
    dotr_practice_actor_frame_t *frame;
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    const uint8_t *scene_fog;
    uint8_t *private_fog;
    dotr_field_packet_buffer_t opaque, cutout, sorted;
    const dotr_field_packet_buffer_t *coverage;
    uint32_t medium;
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    uint8_t trail_views[2][2];
#endif
} actor_capture_t;

static bool filtered(const dotr_duel_unit_filter_t *filter) {
    static const uint8_t nominal[] = {128, 128, 128, 128};
    return (filter->overlay_mode && filter->overlay_raw_alpha) || filter->composite_mode ||
           memcmp(filter->composite_rgba, nominal, sizeof(nominal));
}

int dotr_practice_actor_reflections(const dotr_battle_frame_t *battle,
                                   const dotr_practice_model_draw_t *out[2]) {
    if(!battle || !out)
        return -EINVAL;
    for(unsigned i = 0; i < 2; ++i) {
        const dotr_practice_actor_view_t *view = battle->views[i];
        const dotr_practice_model_draw_t *base = battle->actors[i];
        out[i] = base;
        if(!view)
            continue;
        if(!view->plan || !battle->actor_leases[i] || !battle->owners[i])
            return -ESTALE;
        if((!view->plan->animation && !view->sheet) ||
           (view->plan->animation && view->plan->animation->atlas) ||
           view->plan->secondary || view->plan->tertiary)
            continue;
        if(!base || !base->asset || base->asset->slot != view->slot)
            return -ESTALE;
        const unsigned slot = view->slot;
        dotr_retained_draw_inputs_t input;
        if(!dotr_szmodel_capture_retained_draw(slot, &input, &base->source))
            return -ENODATA;
        const float tick = input.motion.kind == DOTR_MODEL_REST ? -1.0f : input.motion.frame[0];
        int alternate = dotr_practice_actor_slot_texture_preview(battle->owners[i],
            battle->actor_leases[i], (unsigned)SzModel_GetAnim(slot), (uint32_t)dotr_f2u_sat(tick),
            SzModel_GetPauseFlag(slot) || SzModel_GetStoneFlag(slot));
        if(alternate < 0)
            return alternate;
        if(alternate) {
            const dotr_practice_actor_mesh_t *mesh =
                dotr_practice_actor_slot_mesh(battle->owners[i], battle->actor_leases[i]);
            out[i] = view->plan->animation->cycle ? dotr_practice_actor_mesh_phase(mesh, alternate) :
                                                   dotr_practice_actor_mesh_animated_draw(mesh);
            if(!out[i])
                return -ENODATA;
        }
    }
    return 0;
}

/* Once the arena has been projected, its punch-through and ordered
 * reservations are upper bounds. Let a solid fighter use the tails of
 * those lists without increasing the shared TA budget. The existing
 * actor and effect writers can borrow unused opaque space back later. */
static bool reserve_solid(actor_capture_t *capture, size_t bytes) {
    dotr_field_packet_buffer_t *op = &capture->opaque, *tr = &capture->sorted;
    dotr_field_packet_buffer_t *field = &capture->frame->ordered, *pt = &capture->cutout;
    const size_t left = op->capacity - op->bytes;
    if(bytes <= left) return true;
    size_t shift = bytes - left;
    const size_t tail = field->capacity - field->bytes;
    const size_t punch = shift > tail ? shift - tail : 0;
    if(punch > pt->capacity - pt->bytes ||
       (uint8_t *)op->packets + op->capacity != tr->packets ||
       (uint8_t *)tr->packets + tr->capacity != field->packets ||
       (punch && (uint8_t *)field->packets + field->capacity != pt->packets))
        return false;
    /* Growing rightward requires moving the highest live prefix first. */
    if(punch) {
        uint8_t *dst = (uint8_t *)pt->packets + punch;
        dotr_packet_move(dst, pt->packets, pt->bytes);
        pt->packets = dst;
        pt->capacity -= punch;
    }
    uint8_t *dst = (uint8_t *)field->packets + shift;
    dotr_packet_move(dst, field->packets, field->bytes);
    field->packets = dst;
    field->capacity -= shift - punch;
    dst = (uint8_t *)tr->packets + shift;
    dotr_packet_move(dst, tr->packets, tr->bytes);
    tr->packets = dst;
    op->capacity += shift;
    return true;
}

/* The subtractive body has no opaque runs. Move only live prefixes,
 * keeping sorted geometry separate from the ordered inversion pair. */
static int reserve_ordered(actor_capture_t *capture, size_t bytes) {
    dotr_field_packet_buffer_t *op = &capture->opaque, *tr = &capture->sorted;
    dotr_field_packet_buffer_t *out = &capture->frame->ordered;
    if(!out->packets || out->bytes > out->capacity) return -EINVAL;
    size_t left = out->capacity - out->bytes;
    if(left >= bytes) return 0;
    size_t extra = bytes - left;
    if(extra > op->capacity - op->bytes ||
       (uint8_t *)op->packets + op->capacity != tr->packets ||
       (uint8_t *)tr->packets + tr->capacity != out->packets) return -ENOSPC;
    op->capacity -= extra;
    uint8_t *dst = (uint8_t *)op->packets + op->capacity;
    dotr_packet_move(dst, tr->packets, tr->bytes);
    tr->packets = dst;
    dst += tr->capacity;
    dotr_packet_move(dst, out->packets, out->bytes);
    out->packets = dst;
    out->capacity += extra;
    return 0;
}

#ifdef DOTR_DREAMCAST_BATTLE_POOL
/* Game thread only. No render bank borrows the saved poses; packet output
 * and the battle's two actor loans are the only replay dependencies. */
static int capture_trails(actor_capture_t *capture, int boundary) {
    static dotr_model_trail_t poses[31];
    dotr_model_trail_pass_t pass = {0};
    int rc = dotr_szmodel_take_trails(boundary, &pass, poses, 31);
    if(rc) return rc;
    for(unsigned i=0; i<pass.count; ++i) {
        const dotr_battle_frame_t *battle=capture->frame->battle;
        unsigned side=0;
        while(side<2 && (!battle->views[side] || battle->views[side]->slot!=poses[i].model))
            ++side;
        if(side==2 || !battle->actor_leases[side] || !capture->frame->sampled[side]) return -ESTALE;
        const dotr_practice_model_draw_t *draw=capture->frame->sampled[side];
        const dotr_practice_actor_plan_t *plan=battle->views[side]->plan;
        dotr_field_trail_t style={0};
        if(draw->sheet_phase) style.mixed=*draw->sheet_phase;
        /* Inversion spans use the sorted buffer, never the single ordered
         * trail stream. Model subtraction is handled by the trail header. */
        style.mixed.subtract_end=0;
        if(plan->secondary) {
            rc=dotr_actor_sheet_view(style.mixed.sheets,plan,plan->secondary,capture->trail_views[side][0]);
            if(rc<0) return rc;
        }
        if(plan->tertiary) {
            rc=dotr_actor_sheet_view(style.mixed.sheets+1,plan,plan->tertiary,capture->trail_views[side][1]);
            if(rc<0) return rc;
        }
        dotr_retained_draw_inputs_t input;
        dotr_duel_unit_filter_t filter;
        if(!dotr_szmodel_capture_trail_inputs(&poses[i], &draw->source, &input, &filter))
            return -ESTALE;
        if(input.lighting.suppress_base_draw) continue;
        /* Trails share the battle pass's fog register with the live
         * actors. Saved poses still supply their own fog distances. */
        memcpy(style.rgba,filter.composite_rgba,4);
        style.mode=filter.composite_mode;
        if(filter.overlay_mode && filter.overlay_raw_alpha)
            return -ENOTSUP;
        dotr_practice_model_state_t saved;
        rc = dotr_practice_model_prepare(&saved, draw, capture->view, capture->work, &input);
        if(rc < 0) return rc;
        rc = dotr_practice_model_project(&saved, capture->view, NULL, NULL, capture->work);
        if(rc < 0) return rc;
        if(!rc) continue;
        for(unsigned attempt=0; attempt<2; ++attempt) {
            size_t required=0;
            rc = dotr_retained_field_emit_trail(&draw->mesh, capture->work->project.vertices,
                capture->work->project.accepted, draw->materials, 16.0f, &style,
                &capture->frame->ordered, &required);
            if(rc!=-ENOSPC || !required || attempt) break;
            rc = reserve_ordered(capture,required);
            if(rc) return rc;
        }
        if(rc) return rc;
    }
    return pass.count;
}
#endif

/* Share the remaining board packet budget with units still to draw.
 * The full topology can exhaust the opaque span even with plenty of
 * VRAM. Choose the existing board mesh before projecting any vertices,
 * so one unit never needs a second pose or texture tick. */
static bool board_pressure(const actor_capture_t *capture,
                           const dotr_practice_model_draw_t *draw) {
    const dotr_practice_actor_frame_t *frame = capture->frame;
    unsigned remaining = 1;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        if(frame->owner[i] && !(frame->visited & (1u << i)))
            ++remaining;
    const size_t available = capture->opaque.capacity - capture->opaque.bytes;
    return remaining * (size_t)draw->opaque_packets > available / 32u;
}

static int project_fighter(actor_capture_t *capture, const dotr_practice_model_state_t *model,
                           const dotr_retained_draw_inputs_t *input, const float *position,
                           const int *rotation, bool reduced) {
    dotr_practice_model_work_t *work = capture->work;
    int result = dotr_practice_model_project(model, capture->view, position, rotation, work);
    /* A private shot ignores the previous lighting center. That can
     * change point-light selection, so only share directional draws
     * under the same lease. Never retain the stack-local reduced draw. */
    if(result > 0 && capture->frame->battle && !reduced && !model->point_ready) {
        work->shot.inputs = *input;
        dotr_model_placement_t *placed = &work->shot.inputs.placement;
        for(unsigned i = 0; i < 3; ++i) {
            if(position) placed->position[i] += position[i];
            if(rotation) placed->rotation[i] = (int)((unsigned)placed->rotation[i] + (unsigned)rotation[i]);
        }
        work->shot.view = *capture->view;
        work->shot.model = model->model;
    }
    return result;
}

static int emit_unit(void *context, unsigned slot, const float position[3],
                         const int rotation[3], uint32_t flags) {
    actor_capture_t *capture = context;
    dotr_practice_actor_frame_t *frame = capture->frame;
    const unsigned i = dotr_practice_actor_index(slot);
    if(frame->map_leader && (slot != 30 || frame->battle))
        return -ENOTSUP;
    if(i == DOTR_PRACTICE_ACTOR_COUNT || flags != (0x80000000u | FORCED_DEPTH))
        return -ENOTSUP;
    if(frame->visited & (1u << i))
        return -EALREADY;
    frame->visited |= 1u << i;

    dotr_duel_unit_filter_t filter;
    if(!dotr_szmodel_capture_unit_filter(slot, &filter))
        return -ENODATA;
    /* A hidden board model has the same zero-alpha gate in SzModel. Keep
     * its booking for immediate reveals, but don't pin it to this frame. */
    if(!frame->battle && !frame->map_leader && !capture->private_fog && !filter.composite_rgba[3])
        return 0;

    const dotr_practice_actor_view_t *assets;
    dotr_practice_actor_slot_t *owner = frame->owner[i];
    uint32_t lease;
    int result;
    unsigned side = 0;
    if(frame->battle) {
        const dotr_battle_frame_t *held = frame->battle;
        while(side < 2 && (!held->views[side] || held->views[side]->slot != slot))
            ++side;
        if(side == 2 || !held->actor_leases[side])
            return -ESTALE;
        owner = held->owners[side];
        assets = held->views[side];
        lease = held->actor_leases[side];
    } else {
        if(!owner)
            return -ENODATA;
        result = dotr_practice_actor_slot_acquire(owner, capture->medium, &assets, &frame->lease[i]);
        if(result < 0)
            return result;
        lease = frame->lease[i];
    }
    if(assets->slot != slot)
        return -ESTALE;
    const dotr_practice_actor_mesh_t *mesh = dotr_practice_actor_slot_mesh(owner, lease);
    const dotr_practice_model_draw_t *draw = dotr_practice_actor_mesh_draw(mesh);
    if(!draw)
        return -ENODATA;

    dotr_practice_model_state_t model;
    dotr_retained_draw_inputs_t input;
    if(!dotr_szmodel_capture_retained_draw(draw->asset->slot, &input, &draw->source))
        return -ENODATA;
    result = dotr_practice_model_prepare(&model, draw, capture->view, capture->work, &input);
    if(result < 0 || model.lighting.suppress_base_draw)
        return result;

#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
    /* Only the main actor draw owns effect anchors, not the sea reflection,
     * ground shadow, map leader or a private portrait. */
    if(!frame->map_leader && !capture->private_fog) {
        model.publish_coordinates = dotr_szmodel_actor_coordinates;
        if(!frame->battle && position && assets->idle_reach && model.idle_clip) {
            model.idle_reach = assets->idle_reach;
            model.coordinate_nodes = dotr_szmodel_actor_coordinate_nodes;
        }
    }
#endif
    uint8_t views[2] = {0};
    const dotr_actor_texture_plan_t *texture = assets->plan->animation;
    if(texture || assets->sheet) {
        const unsigned clip = (unsigned)SzModel_GetAnim(slot);
        const float motion_frame = model.motion.kind == DOTR_MODEL_REST ? -1.0f : model.motion.time[0];
        const bool paused_or_stoned = SzModel_GetPauseFlag(slot) || SzModel_GetStoneFlag(slot);
        bool animated;
        result = dotr_practice_actor_slot_texture_draw(owner, lease, clip,
            (uint32_t)dotr_f2u_sat(motion_frame), paused_or_stoned, &animated, views);
        if(result < 0)
            return result;
        if(animated) {
            model.model = texture->cycle ? dotr_practice_actor_mesh_phase(mesh, views[0]) :
                                           dotr_practice_actor_mesh_animated_draw(mesh);
            if(!model.model)
                return -ENODATA;
        }
    }

#ifdef DOTR_DREAMCAST_BATTLE_POOL
    if(frame->battle) {
        frame->sampled[side]=model.model;
        memcpy(capture->trail_views[side],views,sizeof views);
        result=capture_trails(capture,(int)slot);
        if(result<0) return result;
        if(result) {
            /* Restore the live pose scratch without advancing the texture clock. */
            dotr_practice_model_state_t restore;
            result=dotr_practice_model_capture(&restore,draw,capture->view,capture->work);
            if(result<0) return result;
        }
    }
#endif

    /* Ta_Eff_109 books the actor at zero scale before the reveal. Its
     * animation still ticks, but a collapsed mesh emits no geometry. */
    if(slot == DOTR_SUMMON_SLOT && model.placement.scale[0] == 0.0f &&
       model.placement.scale[1] == 0.0f && model.placement.scale[2] == 0.0f)
        return 0;

    /* A zero light gain alone leaves fog, silhouette composites and depth
     * coverage alive across the camera cut. Advance the texture clock and
     * retain any effect anchors, but submit no board geometry at blackout.
     * The battle, map and offscreen portraits have independent visibility. */
    if(!frame->battle && !frame->map_leader && !capture->private_fog &&
       !SzEffect_GetBlackOutForMonster()) {
        return dotr_practice_model_anchors(&model, capture->view, position, rotation, capture->work);
    }

    const dotr_practice_light_state_t *light = &model.lighting.light;
    if(capture->private_fog) {
        /* A separate render target has its own fog. The panel alpha is
         * applied once to the resolved image, not to individual strips. */
        memcpy(capture->private_fog, light->fog_rgba, 4);
        if(filtered(&filter)) return -ENOTSUP;
    }
    static const uint8_t nominal[] = {128, 128, 128, 128};
    const unsigned alpha = filter.composite_rgba[3];
#ifdef DOTR_BOARD_SHADOWS
    /* Only the board walk supplies the live terrain offset. Never use the
     * model's elevated pivot as ground or cast for an auxiliary slot. */
    if(position && !frame->map_leader && !frame->battle && !capture->private_fog &&
       slot >= 20 && slot <= 31 && position[1] >= 0 && alpha &&
       model.placement.scale[0] && model.placement.scale[2]) {
        float *p = frame->contacts[frame->contact_count++];
        p[0] = model.placement.position[0] + position[0];
        p[1] = position[1];
        p[2] = model.placement.position[2] + position[2];
    }
#endif
    /* RTT preserves the original opacity on the first two solid units.
     * Mixed geometry keeps its native lists. For a plain fade, use the
     * first port's reveal; the game already owns scale/rise for other modes. */
    if(position && !frame->battle && !frame->map_leader && !capture->private_fog &&
       alpha < 128 && !filter.composite_mode && !memcmp(filter.composite_rgba, nominal, 3) &&
       (draw->blend_packets || draw->has_cutout || frame->count >= DOTR_PRACTICE_ACTOR_TINTS)) {
        if(dotr_szmodel_reveal_mode(slot) == 1) {
            const float t = (float)alpha * (1.0f / 128.0f);
            model.placement.position[1] -= 24.0f * (1.0f - t);
            for(unsigned axis = 0; axis < 3; ++axis)
                model.placement.scale[axis] *= 0.45f + 0.55f * t;
        }
        filter.composite_rgba[3] = 128;
    }
    if(frame->map_leader && alpha != 128) {
        if(alpha > 128 || filter.composite_mode || (filter.overlay_mode && filter.overlay_raw_alpha) ||
           memcmp(filter.composite_rgba, nominal, 3))
            return -ENOTSUP;
        /* The source texture clock above must still advance when hidden. */
        if(!alpha)
            return 0;
        if(draw->blend_packets || draw->has_cutout) {
            frame->mixed_fade = alpha;
            filter.composite_rgba[3] = 128;
        }
    }
    /* Only an unfiltered, solid body writes solely to opaque. Keep the
     * full animation and material clocks even if the entire arena and
     * both fighters cannot fit at full detail in the same TA frame. */
    const bool pressure = frame->battle && !filtered(&filter) && !draw->has_cutout &&
        !draw->blend_packets && !reserve_solid(capture, 32u * model.model->opaque_packets);
    dotr_practice_model_draw_t distant;
    const bool board = position && !frame->battle && !frame->map_leader &&
                       !capture->private_fog && slot >= 20 && slot <= 31;
    const bool reduced = draw->board_lod && (pressure || (board &&
        (dotr_board_distant(slot, false, capture->view->world_to_view,
                            model.placement.position, position) ||
         board_pressure(capture, model.model))));
    if(reduced) {
        distant = *model.model;
        distant.mesh.actor = draw->board_lod;
        distant.packed = dotr_practice_actor_board_skin(mesh);
        model.model = &distant;
    }
    dotr_field_packet_buffer_t *target = &capture->opaque;
    dotr_field_packet_buffer_t *cutout = &capture->cutout;
    /* An ordinary selected opaque unit can use the same fragment offset
     * as the mixed meshes. Keep post-fog tint, atlas remapping and real
     * opacity composites on their existing silhouette paths. */
    const bool direct_gain = !frame->battle && !frame->map_leader &&
        filter.overlay_mode == 1 && filter.overlay_raw_alpha && !filter.composite_mode &&
        !memcmp(filter.composite_rgba, nominal, sizeof(nominal)) &&
        !light->depth_fog && !light->height_fog && !(texture && texture->atlas);
    /* Attack flashes scale the field and the actors independently.
     * Like the mirror, the main battle pass has one PVR fog color.
     * Keep the actor's lighting and per-vertex fog factors, with the
     * stage color already selected for this target. A separate tint
     * target still uses the actor's own color below. */
    const bool incompatible_fog = !frame->battle && (light->depth_fog || light->height_fog) &&
        memcmp(capture->scene_fog, light->fog_rgba, 3);
    if(draw->blend_packets || draw->has_cutout || direct_gain) {
        /* An opaque RTT would fill punched holes and flatten translucent
         * layers. Apply the selected-unit gain on surviving fragments. */
        dotr_field_mixed_t mixed = {0};
        if(model.model->sheet_phase)
            mixed = *model.model->sheet_phase;
        /* The full visible count bounds clipped output. Avoid a second
         * walk for a mostly opaque mesh with a small translucent detail. */
        mixed.borrow_opaque = model.model->blend_packets >
            (capture->sorted.capacity - capture->sorted.bytes) / 32u;
        if(incompatible_fog)
            return -ENOTSUP;
        if(filtered(&filter)) {
            if(filter.overlay_mode != 1 || !filter.overlay_raw_alpha || filter.composite_mode ||
               memcmp(filter.composite_rgba, nominal, sizeof(nominal)))
                return -ENOTSUP;
            for(unsigned c = 0; c < 3; ++c) {
                unsigned value = (filter.overlay_rgb[c] * filter.overlay_alpha) >> 7;
                mixed.additive = (mixed.additive << 8) | (value > 255 ? 255 : value);
            }
        }
        if(assets->plan->secondary) {
            result = dotr_actor_sheet_view(mixed.sheets, assets->plan, assets->plan->secondary, views[0]);
            if(result < 0)
                return result;
        }
        if(assets->plan->tertiary) {
            result = dotr_actor_sheet_view(mixed.sheets+1, assets->plan, assets->plan->tertiary, views[1]);
            if(result < 0)
                return result;
        }
        result = project_fighter(capture, &model, &input, position, rotation, reduced);
        if(result <= 0)
            return result;
        dotr_field_packet_buffer_t *translucent = &capture->sorted;
        if(mixed.invert) {
            result = reserve_ordered(capture, 32u * draw->blend_packets);
            if(result) return result;
            translucent = &frame->ordered;
            mixed.borrow_opaque = false;
        }
        dotr_field_packet_buffer_t *ordered = !mixed.invert &&
            model.model->cutout_packets > (cutout->capacity - cutout->bytes) / 32u ?
            &frame->ordered : NULL;
        const dotr_field_counts_t full = {
            model.model->opaque_packets, model.model->cutout_packets, model.model->blend_packets,
        };
        return dotr_retained_field_emit_actor(&model.model->mesh, capture->work->project.vertices,
            capture->work->project.accepted, model.model->materials, 16.0f, &mixed, target,
            cutout, translucent, ordered, reduced ? NULL : &full);
    }
    if(filtered(&filter)) {
        if(frame->count == DOTR_PRACTICE_ACTOR_TINTS)
            return -ENOSPC;
        const unsigned index = frame->count++;
        dotr_practice_actor_layer_t *layer = &frame->layer[index];
        layer->coverage = capture->coverage[index];
        /* Pack both silhouettes by actual visible bytes, not by side.
         * Disjoint client allocations retain their independent limits. */
        const dotr_field_packet_buffer_t *first = capture->coverage;
        if((uint8_t *)first->packets + first->capacity == first[1].packets) {
            const size_t used = index ? frame->layer[0].coverage.bytes : 0;
            if(index)
                frame->layer[0].coverage.capacity = used;
            layer->coverage.packets = (uint8_t *)first->packets + used;
            layer->coverage.capacity = first->capacity + first[1].capacity - used;
        }
        layer->filter = filter;
        layer->depth = flags & 0x7fffffffu;
        memcpy(layer->fog_rgba, light->fog_rgba, sizeof(layer->fog_rgba));
        target = &layer->coverage;
        cutout = NULL;
    } else if(incompatible_fog)
        return -ENOTSUP;
    if(model.model->sheet_phase) {
        result = project_fighter(capture, &model, &input, position, rotation, reduced);
        if(result <= 0)
            return result;
        return dotr_retained_field_emit_mixed(&model.model->mesh, capture->work->project.vertices,
            capture->work->project.accepted, model.model->materials, 16.0f, model.model->sheet_phase,
            target, &capture->cutout, &capture->sorted);
    }
    if(texture && texture->atlas) {
        if(draw->has_cutout || draw->animated_cells)
            return -ENOTSUP;
        result = project_fighter(capture, &model, &input, position, rotation, reduced);
        if(result <= 0)
            return result;
        return dotr_actor_atlas_emit(texture->atlas, views, &assets->plan->surface[texture->surface],
            &model.model->mesh, capture->work->project.vertices, capture->work->project.accepted,
            draw->materials, 16.0f, target);
    }
    /* Battle cameras regularly leave an entire fighter behind the
     * viewport during the other actor's attack and defeat. Keep the pose
     * and all effect anchors, but trim fully offscreen strip ends before
     * they consume opaque space or the ordered tint and particle budget. */
    if(frame->battle) {
        static const dotr_field_mixed_t clip = {.trim_display = true};
        result = project_fighter(capture, &model, &input, position, rotation, reduced);
        if(result <= 0) return result;
        /* Only the dense schedule writes every acceptance byte. */
        const dotr_field_counts_t full = {.opaque = model.model->opaque_packets};
        result = dotr_retained_field_emit_actor(&model.model->mesh, capture->work->project.vertices,
            capture->work->project.accepted, model.model->materials, 16.0f, &clip,
            target, &capture->cutout, &capture->sorted, NULL, reduced ? NULL : &full);
        return result;
    }
    return dotr_practice_opaque_append_split(&model, capture->view, position, rotation,
        capture->work, 16.0f, target, cutout);
}

/* Each model appends independently. Retain any acquired lease until frame
 * retirement even if we roll back the unsent tail of the packet lists. */
static int capture_unit(void *context, unsigned slot, const float position[3],
                        const int rotation[3], uint32_t flags) {
    actor_capture_t *capture = context;
    dotr_practice_actor_frame_t *frame = capture->frame;
    if(frame->battle || frame->map_leader || capture->private_fog)
        return emit_unit(context, slot, position, rotation, flags);
    if(dotr_practice_actor_omitted(slot)) return 0;
    const dotr_field_packet_buffer_t opaque = capture->opaque, cutout = capture->cutout,
        sorted = capture->sorted, ordered = frame->ordered;
    const unsigned count = frame->count;
    const size_t capacity = count ? frame->layer[0].coverage.capacity : 0;
#ifdef DOTR_BOARD_SHADOWS
    const unsigned contacts = frame->contact_count;
#endif
    int result = emit_unit(context, slot, position, rotation, flags);
    if(result >= 0 || result == -EAGAIN || result == -ESTALE) return result;
    capture->opaque = opaque;
    capture->cutout = cutout;
    capture->sorted = sorted;
    frame->ordered = ordered;
    frame->count = count;
    if(count) frame->layer[0].coverage.capacity = capacity;
#ifdef DOTR_BOARD_SHADOWS
    frame->contact_count = contacts;
#endif
    dotr_practice_actor_draw_error(slot, result);
    return 0;
}

static bool buffers_disjoint(const dotr_field_packet_buffer_t *opaque,
                             const dotr_field_packet_buffer_t *cutout,
                             const dotr_field_packet_buffer_t *sorted,
                             const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]) {
    const dotr_field_packet_buffer_t *all[] = {opaque, cutout, sorted, &coverage[0], &coverage[1]};
    for(unsigned i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        const dotr_field_packet_buffer_t *buffer = all[i];
        const uintptr_t start = (uintptr_t)buffer->packets;
        /* A cached board can charge the entire cutout span. Keep its
         * aligned boundary for actors that borrow from opaque; the emitter
         * still has to make space before writing any punch-through packet. */
        if(!start || ((start | buffer->bytes | buffer->capacity) & 31u) ||
           (!buffer->capacity && i != 1) ||
           buffer->capacity > UINTPTR_MAX - start || buffer->bytes > buffer->capacity)
            return false;
        for(unsigned j = 0; j < i; ++j) {
            const uintptr_t other = (uintptr_t)all[j]->packets;
            if(start < other + all[j]->capacity && other < start + buffer->capacity)
                return false;
        }
    }
    return !coverage[0].bytes && !coverage[1].bytes;
}

int dotr_practice_actor_frame_capture(dotr_practice_actor_frame_t *frame,
    dotr_practice_actor_slot_t *const actors[DOTR_PRACTICE_ACTOR_COUNT],
    uint32_t medium, const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    const uint8_t scene_fog[4], dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
    dotr_field_packet_buffer_t *sorted,
    const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]) {
    if(!frame || !actors || !medium || !view || !work || !scene_fog || !opaque || !cutout || !coverage ||
       !sorted || !buffers_disjoint(opaque, cutout, sorted, coverage))
        return -EINVAL;
    if(frame->captured)
        return -EBUSY;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        frame->owner[i] = actors[i];
    actor_capture_t capture = {
        .frame = frame, .view = view, .work = work, .scene_fog = scene_fog,
        .opaque = *opaque, .cutout = *cutout, .sorted = *sorted, .coverage = coverage, .medium = medium,
    };
    work->shot.model = NULL;
    frame->sampled[0]=frame->sampled[1]=NULL;
    frame->captured = true;
    const int result = dotr_duel_capture_units(capture_unit, &capture);
    if(result != 0)
        return result == -EAGAIN ? -EBUSY : result < 0 ? result : -EIO;
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    if(frame->battle) {
        int rc=capture_trails(&capture,-1);
        if(rc<0) return rc;
    }
#endif
    *opaque = capture.opaque;
    *cutout = capture.cutout;
    *sorted = capture.sorted;
    return result;
}

int dotr_actor_capture_rival(dotr_practice_actor_frame_t *frame, uint32_t medium,
    dotr_practice_model_work_t *work, uint8_t fog[4], dotr_field_packet_buffer_t *op,
    dotr_field_packet_buffer_t *pt, dotr_field_packet_buffer_t *tr) {
    dotr_practice_draw_view_t view;
    if(!medium || !frame || !work || !op || !pt || !tr || !fog) return -EINVAL;
    if(frame->captured) return -EBUSY;
    int rc = dotr_practice_draw_capture_view(&view);
    if(rc) return rc;
    frame->owner[dotr_practice_actor_index(31)] = dotr_practice_actor_game_draw_slot(31);
    actor_capture_t capture = {
        .frame=frame, .view=&view, .work=work, .private_fog=fog, .scene_fog=fog,
        .opaque=*op, .cutout=*pt, .sorted=*tr, .medium=medium
    };
    frame->captured = true;
    rc = capture_unit(&capture,31,NULL,NULL,0x80000000u | FORCED_DEPTH);
    if(rc) return rc == -EAGAIN ? -EBUSY : rc;
    *op = capture.opaque;
    *pt = capture.cutout;
    *tr = capture.sorted;
    return 0;
}

int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *frame) {
    if(!frame)
        return -EINVAL;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
        if(!frame->lease[i])
            continue;
        const int result = dotr_practice_actor_slot_release(frame->owner[i], frame->lease[i]);
        if(result < 0)
            return result;
        frame->lease[i] = 0;
    }
    *frame = (dotr_practice_actor_frame_t){0};
    return 0;
}
