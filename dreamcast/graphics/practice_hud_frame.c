#include "practice_hud_frame.h"
#include "practice_lesson.h"

#include <errno.h>

int dotr_practice_hud_frame_capture(dotr_practice_hud_frame_t *frame,
                                    dotr_duel_window_media_t *windows, uint32_t medium,
                                    const dotr_practice_scene_frame_t *scene,
                                    dotr_practice_model_work_t *work,
                                    void *preview_op, size_t preview_op_bytes,
                                    void *preview_pt, size_t preview_pt_bytes) {
    if(!frame || !windows || !medium || !scene || !scene->generation || !work)
        return -EINVAL;
    if(frame->media.windows.generation)
        return -EBUSY;
    dotr_duel_panel_frame_t media;
    int status = dotr_duel_window_media_acquire_panels(windows, medium, &media);
    if(status < 0)
        return status;

    dotr_duel_player_panels_t panels = {0};
    dotr_practice_preview_capture_t view = {0};
    bool visible = false;
    if(dotr_duel_player_panels_mode_draw()) {
        status = dotr_duel_capture_player_panels(&panels);
        if(status >= 0) {
            visible = status > 0;
            if(visible)
                status = dotr_practice_preview_capture(&frame->preview, scene, &panels, work,
                                   preview_op, preview_op_bytes, preview_pt, preview_pt_bytes, &view);
        }
    }
    if(status < 0) {
        const int released = dotr_duel_windows_release(&windows->assets, media.windows.generation);
        if(released < 0) {
            frame->windows = windows;
            frame->media = media;
            return released;
        }
        return status;
    }

    frame->windows = windows;
    frame->media = media;
    frame->panels = panels;
    frame->view = view;
    frame->visible = visible;
    frame->layers_recorded = false;
    frame->ready = !visible;
    return 0;
}

int dotr_practice_hud_frame_prepare(dotr_practice_hud_frame_t *frame,
                                    const pvr_render_ticket_t *preceding,
                                    const uint8_t fog[4], dotr_field_packet_buffer_t *ordered_ui) {
    if(!frame || !frame->media.windows.generation || !frame->layers_recorded)
        return -EINVAL;
    if(frame->ready)
        return 0;
    const int status = dotr_practice_preview_insert(&frame->preview, &frame->view, fog,
                         &frame->media.materials->solid, preceding, ordered_ui, frame->preview_at);
    if(status == 0)
        frame->ready = true;
    return status;
}

int dotr_practice_hud_frame_append(dotr_practice_hud_frame_t *frame,
                                   dotr_field_packet_buffer_t *ordered_ui) {
    if(!frame || !frame->media.windows.generation || !ordered_ui)
        return -EINVAL;
    if(frame->layers_recorded)
        return -EBUSY;
    if(!frame->visible)
        return 0;
    size_t used = ordered_ui->bytes;
    int status = dotr_duel_panel_append(frame->media.materials, &frame->panels,
                                         ordered_ui->packets, ordered_ui->capacity, &used);
    if(status < 0)
        return status;
    frame->preview_at = used;
    if(frame->media.materials->banner_font_bound) {
        status = dotr_duel_banners_append(frame->media.materials, &frame->panels.detail,
                                          ordered_ui->packets, ordered_ui->capacity, &used);
        if(!status)
            status = dotr_duel_guide_append(frame->media.materials, &frame->panels, ordered_ui->packets,
                                            ordered_ui->capacity, &used);
        if(!status)
            status = dotr_duel_help_append(frame->media.materials, &frame->panels, ordered_ui->packets,
                                           ordered_ui->capacity, &used);
        if(!status)
            status = dotr_duel_hand_marks_append(frame->media.materials, &frame->panels, ordered_ui->packets,
                                                 ordered_ui->capacity, &used);
    }
    if(status == 0)
        ordered_ui->bytes = used;
    return status;
}

int dotr_practice_hud_frame_activate(const dotr_practice_hud_frame_t *frame) {
    if(!frame || !frame->media.windows.generation)
        return -EINVAL;
    if(!frame->ready)
        return -EAGAIN;
    dotr_duel_window_media_t *windows = frame->windows;
    if(!windows)
        return -EINVAL;
    const bool bind_lesson = windows->lesson.vram && !windows->panel_palettes_active;
    int status = dotr_duel_window_media_activate_panels(windows, &frame->media);
    if(!status && bind_lesson) {
        status = dotr_practice_lesson_activate();
        if(status < 0)
            windows->panel_palettes_active = false;
    }
    return status;
}

int dotr_practice_hud_frame_retire(dotr_practice_hud_frame_t *frame, bool close) {
    if(!frame)
        return -EINVAL;
    int status = dotr_practice_preview_retire(&frame->preview, close);
    if(status < 0)
        return status;
    if(frame->media.windows.generation) {
        status = dotr_duel_windows_release(&frame->windows->assets, frame->media.windows.generation);
        if(status < 0)
            return status;
    }
    frame->windows = NULL;
    frame->media = (dotr_duel_panel_frame_t){0};
    frame->ready = false;
    frame->visible = false;
    return 0;
}
