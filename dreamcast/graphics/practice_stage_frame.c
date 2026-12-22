#include "practice_stage_frame.h"
#include "effect_packet_move.h"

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
                                      const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS]) {
    if(!frame || !scene || !scene->generation || !scene->stage || !scene->marks || !scene->walls ||
       !view || !work || !spans)
        return -EINVAL;
    if(frame->generation)
        return -EBUSY;
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i) {
        if(!spans[i].packets || spans[i].bytes > spans[i].capacity ||
           (((uintptr_t)spans[i].packets | spans[i].bytes) & 31u))
            return -EINVAL;
        for(unsigned j = 0; j < i; ++j) {
            if(overlaps(spans[i].packets, spans[i].capacity, spans[j].packets, spans[j].capacity))
                return -EINVAL;
        }
    }

    dotr_field_packet_buffer_t next[DOTR_PRACTICE_STAGE_SPANS];
    memcpy(next, spans, sizeof(next));
    dotr_field_packet_buffer_t *op = &next[DOTR_WORLD_OPAQUE];
    dotr_field_packet_buffer_t *sorted = &next[DOTR_WORLD_SORTED_WORLD];
    dotr_field_packet_buffer_t *field = &next[DOTR_WORLD_ORDERED_FIELD];
    dotr_field_packet_buffer_t *pt = &next[DOTR_WORLD_CUTOUT];
    /* The board and editor share one arena. The two middle lists are
     * empty until after base capture. Use their space to measure and emit
     * the visible cutouts once, without replaying game-side draw hooks. */
    const size_t reserved = pt->capacity;
    const bool packed = !pt->bytes && !sorted->bytes && !field->bytes &&
        (uint8_t *)op->packets + op->capacity == sorted->packets &&
        (uint8_t *)sorted->packets + sorted->capacity == field->packets &&
        (uint8_t *)field->packets + field->capacity == pt->packets;
    if(packed) {
        pt->packets = sorted->packets;
        pt->capacity += sorted->capacity + field->capacity;
    }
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
    if(packed) {
        /* Pay for actual overflow from unused opaque space, including on
         * cache hits. Leave both later list budgets and the UI intact. */
        const size_t used = pt->bytes + frame->base.packets.cutout.bytes;
        const size_t extra = used > reserved ? used - reserved : 0;
        if(extra > op->capacity - op->bytes - frame->base.packets.opaque.bytes) {
            dotr_practice_base_release(&frame->base);
            return -ENOSPC;
        }
        op->capacity -= extra;
        sorted->packets = (uint8_t *)op->packets + op->capacity;
        field->packets = (uint8_t *)sorted->packets + sorted->capacity;
        uint8_t *tail = (uint8_t *)field->packets + field->capacity;
        if(pt->bytes) dotr_packet_move(tail, pt->packets, pt->bytes);
        pt->packets = tail;
        pt->capacity = reserved + extra;
    }
    next[DOTR_WORLD_OPAQUE].packets = (uint8_t *)next[DOTR_WORLD_OPAQUE].packets + frame->base.packets.opaque.bytes;
    next[DOTR_WORLD_OPAQUE].capacity -= frame->base.packets.opaque.bytes;
    /* The cached base lives in separate storage. Charge its cutout
     * packets at the far end so the dynamic list stays next to ordered. */
    next[DOTR_WORLD_CUTOUT].capacity -= frame->base.packets.cutout.bytes;

    status = dotr_practice_tile_tint_append(&selected, field);
    if(status < 0) {
        dotr_practice_base_release(&frame->base);
        return status;
    }
    memcpy(frame->spans, next, sizeof(next));
    memcpy(frame->fog_rgba, fog, sizeof(fog));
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
                                      const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS]) {
    int status = dotr_practice_stage_frame_capture_base(frame, scene, view, work, spans);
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
                                     dotr_world_span_t out[DOTR_PRACTICE_STAGE_SPANS]) {
    if(!frame || !frame->generation || !frame->after_stage || !out)
        return -EINVAL;
    frame->ready = true;
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i)
        out[i] = (dotr_world_span_t){frame->spans[i].packets, frame->spans[i].bytes};
    return 0;
}

void dotr_practice_stage_lend_ui(const dotr_practice_stage_frame_t *frame,
                                 dotr_field_packet_buffer_t *ui, size_t reserved) {
    if(!frame->ready || ui->bytes)
        return;
    /* Cached prefixes are already charged against these capacities. The
     * submitted spans end at bytes, even when replay snapshots are taken. */
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i) {
        const dotr_field_packet_buffer_t *span = &frame->spans[i];
        if(span->bytes >= span->capacity)
            continue;
        const size_t free_bytes = span->capacity - span->bytes;
        if(free_bytes > reserved && free_bytes - reserved > ui->capacity) {
            ui->packets = (uint8_t *)span->packets + span->bytes;
            ui->capacity = free_bytes - reserved;
        }
    }
}

int dotr_practice_stage_frame_retire(dotr_practice_stage_frame_t *frame, bool close) {
    if(!frame)
        return -EINVAL;
    (void)close;
    dotr_practice_base_release(&frame->base);
    frame->generation = 0;
    frame->base_fog = frame->after_stage = frame->ready = false;
    return 0;
}
