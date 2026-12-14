#include "practice_stage_frame.h"

#include <errno.h>
#include <string.h>

static bool overlaps(const void *first, size_t first_size, const void *second, size_t second_size) {
    if(!first_size || !second_size)
        return false;
    const uintptr_t a = (uintptr_t)first, b = (uintptr_t)second;
    return a <= b ? b - a < first_size : a - b < second_size;
}

int dotr_practice_stage_frame_capture_base(dotr_practice_stage_frame_t *frame,
                                      const dotr_practice_scene_frame_t *scene,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS],
                                      void *color_packets, size_t color_capacity) {
    if(!frame || !scene || !scene->generation || !scene->stage || !scene->marks || !scene->walls ||
       !view || !work || !spans || (color_capacity && !color_packets) ||
       ((uintptr_t)color_packets & 31u))
        return -EINVAL;
    if(frame->generation)
        return -EBUSY;
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i) {
        if(!spans[i].packets || spans[i].bytes > spans[i].capacity ||
           (((uintptr_t)spans[i].packets | spans[i].bytes) & 31u) ||
           overlaps(spans[i].packets, spans[i].capacity, color_packets, color_capacity))
            return -EINVAL;
        for(unsigned j = 0; j < i; ++j) {
            if(overlaps(spans[i].packets, spans[i].capacity, spans[j].packets, spans[j].capacity))
                return -EINVAL;
        }
    }

    dotr_field_packet_buffer_t next[DOTR_PRACTICE_STAGE_SPANS];
    memcpy(next, spans, sizeof(next));
    dotr_field_packet_buffer_t *field = &next[DOTR_WORLD_ORDERED_FIELD];
    uint8_t fog[4] = {0};
    dotr_practice_selected_tile_t selected;
    int status = dotr_practice_capture_tint_stage(scene->stage, view, work,
                           &next[DOTR_WORLD_OPAQUE], &next[DOTR_WORLD_CUTOUT], fog, &selected,
                           scene->stage_cache, &frame->base);
    if(status < 0)
        return status;
    const bool has_base = frame->base.owner ||
                          next[DOTR_WORLD_OPAQUE].bytes != spans[DOTR_WORLD_OPAQUE].bytes ||
                          next[DOTR_WORLD_CUTOUT].bytes != spans[DOTR_WORLD_CUTOUT].bytes;
    /* Keep the old per-list limits and the end of the opaque scratch range
     * unchanged. The ordered effect stage may borrow its unused tail. */
    next[DOTR_WORLD_OPAQUE].packets = (uint8_t *)next[DOTR_WORLD_OPAQUE].packets + frame->base.packets.opaque.bytes;
    next[DOTR_WORLD_OPAQUE].capacity -= frame->base.packets.opaque.bytes;
    /* The cached base lives in separate storage. Charge its cutout
     * packets at the far end so the dynamic list stays next to ordered. */
    next[DOTR_WORLD_CUTOUT].capacity -= frame->base.packets.cutout.bytes;

    const size_t tint_offset = field->bytes;
    status = dotr_practice_tint_prepare(&frame->tint, &selected, fog, color_packets, color_capacity);
    if(status < 0) {
        dotr_practice_base_release(&frame->base);
        return status;
    }
    if(frame->tint.bytes > field->capacity - field->bytes) {
        dotr_practice_tint_retire(&frame->tint, false);
        dotr_practice_base_release(&frame->base);
        return -ENOSPC;
    }
    field->bytes += frame->tint.bytes;
    memcpy(frame->spans, next, sizeof(next));
    memcpy(frame->fog_rgba, fog, sizeof(fog));
    frame->tint_offset = tint_offset;
    frame->generation = scene->generation;
    frame->base_fog = has_base;
    return 0;
}

int dotr_practice_stage_frame_capture_after(dotr_practice_stage_frame_t *frame,
                                            const dotr_practice_scene_frame_t *scene,
                                            const dotr_practice_draw_view_t *view,
                                            dotr_practice_model_work_t *work) {
    if(!frame || !frame->generation || !scene || scene->generation != frame->generation ||
       !scene->walls || !scene->marks || !view || !work)
        return -EINVAL;
    if(frame->after_stage)
        return -EALREADY;

    uint8_t wall_fog[4];
    dotr_field_packet_buffer_t sorted = frame->spans[DOTR_WORLD_SORTED_WORLD];
    dotr_field_packet_buffer_t field = frame->spans[DOTR_WORLD_ORDERED_FIELD];
    int status = dotr_practice_capture_stage_walls(scene->walls, view, work, sorted.packets,
                                                   sorted.capacity, &sorted.bytes, wall_fog);
    if(status < 0)
        return status;
    const bool has_walls = sorted.bytes != frame->spans[DOTR_WORLD_SORTED_WORLD].bytes;
    if(has_walls && frame->base_fog && memcmp(frame->fog_rgba, wall_fog, 3))
        return -ENOTSUP;
    status = dotr_practice_append_field_marks(scene->marks, &view->view, field.packets,
                                              field.capacity, &field.bytes);
    if(status < 0)
        return status;
    if(has_walls)
        memcpy(frame->fog_rgba, wall_fog, sizeof(frame->fog_rgba));
    frame->spans[DOTR_WORLD_SORTED_WORLD] = sorted;
    frame->spans[DOTR_WORLD_ORDERED_FIELD] = field;
    frame->after_stage = true;
    return 0;
}

int dotr_practice_stage_frame_capture(dotr_practice_stage_frame_t *frame,
                                      const dotr_practice_scene_frame_t *scene,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS],
                                      void *color_packets, size_t color_capacity) {
    int status = dotr_practice_stage_frame_capture_base(frame, scene, view, work, spans,
                                                        color_packets, color_capacity);
    if(status < 0)
        return status;
    status = dotr_practice_stage_frame_capture_after(frame, scene, view, work);
    if(status < 0) {
        const int retired = dotr_practice_stage_frame_retire(frame, false);
        if(retired < 0)
            return retired;
    }
    return status;
}

int dotr_practice_stage_frame_finish(dotr_practice_stage_frame_t *frame,
                                     const pvr_render_ticket_t *preceding,
                                     dotr_world_span_t out[DOTR_PRACTICE_STAGE_SPANS]) {
    if(!frame || !frame->generation || !frame->after_stage || !out)
        return -EINVAL;
    if(!frame->ready) {
        int status = dotr_practice_tint_render(&frame->tint, preceding);
        if(status < 0)
            return status;
        dotr_field_packet_buffer_t field = frame->spans[DOTR_WORLD_ORDERED_FIELD];
        field.bytes = frame->tint_offset;
        status = dotr_practice_tint_append(&frame->tint, &field);
        if(status < 0)
            return status;
        if(field.bytes != frame->tint_offset + frame->tint.bytes)
            return -EIO;
        frame->ready = true;
    }
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i)
        out[i] = (dotr_world_span_t){frame->spans[i].packets, frame->spans[i].bytes};
    return 0;
}

int dotr_practice_stage_frame_retire(dotr_practice_stage_frame_t *frame, bool close) {
    if(!frame)
        return -EINVAL;
    const int status = dotr_practice_tint_retire(&frame->tint, close);
    if(status < 0)
        return status;
    dotr_practice_base_release(&frame->base);
    frame->generation = 0;
    frame->base_fog = frame->after_stage = frame->ready = false;
    return 0;
}
