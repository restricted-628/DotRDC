#include "practice_stage_frame.h"

#include <errno.h>
#include <string.h>

static bool overlaps(const void *first, size_t first_size, const void *second, size_t second_size) {
    if(!first_size || !second_size)
        return false;
    const uintptr_t a = (uintptr_t)first, b = (uintptr_t)second;
    return a <= b ? b - a < first_size : a - b < second_size;
}

int dotr_practice_stage_frame_capture(dotr_practice_stage_frame_t *frame,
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
    dotr_field_packet_buffer_t *sorted = &next[DOTR_WORLD_SORTED_WORLD];
    uint8_t fog[4] = {0}, wall_fog[4];
    dotr_practice_selected_tile_t selected;
    int status = dotr_practice_capture_tint_stage(scene->stage, view, work,
                           &next[DOTR_WORLD_OPAQUE], &next[DOTR_WORLD_CUTOUT], fog, &selected);
    if(status < 0)
        return status;
    const bool has_base = next[DOTR_WORLD_OPAQUE].bytes != spans[DOTR_WORLD_OPAQUE].bytes ||
                          next[DOTR_WORLD_CUTOUT].bytes != spans[DOTR_WORLD_CUTOUT].bytes;

    status = dotr_practice_capture_stage_walls(scene->walls, view, work, sorted->packets,
                                               sorted->capacity, &sorted->bytes, wall_fog);
    if(status < 0)
        return status;
    if(sorted->bytes != spans[DOTR_WORLD_SORTED_WORLD].bytes) {
        if(has_base && memcmp(fog, wall_fog, 3))
            return -ENOTSUP;
        memcpy(fog, wall_fog, sizeof(fog));
    }

    const size_t tint_offset = field->bytes;
    status = dotr_practice_tint_prepare(&frame->tint, &selected, fog, color_packets, color_capacity);
    if(status < 0)
        return status;
    if(frame->tint.bytes > field->capacity - field->bytes) {
        dotr_practice_tint_retire(&frame->tint, false);
        return -ENOSPC;
    }
    field->bytes += frame->tint.bytes;
    status = dotr_practice_append_field_marks(scene->marks, &view->view, field->packets,
                                               field->capacity, &field->bytes);
    if(status < 0) {
        dotr_practice_tint_retire(&frame->tint, false);
        return status;
    }

    memcpy(frame->spans, next, sizeof(next));
    memcpy(frame->fog_rgba, fog, sizeof(fog));
    frame->color_packets = color_packets;
    frame->tint_offset = tint_offset;
    frame->generation = scene->generation;
    return 0;
}

int dotr_practice_stage_frame_finish(dotr_practice_stage_frame_t *frame,
                                     const pvr_render_ticket_t *preceding,
                                     dotr_world_span_t out[DOTR_PRACTICE_STAGE_SPANS]) {
    if(!frame || !frame->generation || !out)
        return -EINVAL;
    if(!frame->ready) {
        int status = dotr_practice_tint_render(&frame->tint, frame->color_packets, preceding);
        if(status < 0)
            return status;
        dotr_field_packet_buffer_t field = frame->spans[DOTR_WORLD_ORDERED_FIELD];
        field.bytes = frame->tint_offset;
        status = dotr_practice_tint_append(&frame->tint, &field);
        if(status < 0)
            return status;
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
    frame->generation = 0;
    frame->ready = false;
    frame->color_packets = NULL;
    return 0;
}
