#include "editor_board.h"
#include "replay_copy.h"
#include "dreamcast/practice_model_groups.h"
#include "dreamcast/viewer_entry.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { PREVIEW_OP = 96*1024, PREVIEW_PT = 32*1024, UI = 64*1024 };
/* Only the 15 rigid stage/terrain models: the selected plan peaks at
 * 1,949 samples, five materials and four nodes. Joint IDs reach eight. */
enum { SAMPLES = 2048, MATERIALS = 8, NODES = 4, JOINTS = 16 };
_Static_assert(sizeof(dotr_model_point_joint_t) >= sizeof(dotr_model_joint_t),
               "editor joint storage also holds directional lighting");
static const size_t limits[DOTR_PRACTICE_STAGE_SPANS] = {
    [DOTR_WORLD_OPAQUE] = 768*1024, [DOTR_WORLD_CUTOUT] = 32*1024,
    [DOTR_WORLD_ORDERED_FIELD] = 48*1024, [DOTR_WORLD_SORTED_WORLD] = 112*1024
};

struct dotr_editor_board {
    dotr_practice_scene_owner_t scene;
    dotr_practice_model_work_t work;
    bool reserved;
    _Alignas(32) retained_sample_t samples[SAMPLES];
    _Alignas(32) dotr_model_material_t materials[MATERIALS];
    _Alignas(32) dotr_model_motion_tracks_t tracks[2*NODES];
    _Alignas(32) dotr_model_pose_t pose[NODES];
    _Alignas(32) dotr_model_point_joint_t joints[JOINTS];
    _Alignas(32) dotr_model_vertex_t vertices[SAMPLES];
    _Alignas(32) bool accepted[SAMPLES];
    _Alignas(32) uint8_t packets[DOTR_VIEWER_PACKET_LIMIT];
    _Alignas(32) uint8_t preview[PREVIEW_OP + PREVIEW_PT];
};

int dotr_editor_board_open(dotr_editor_board_t **out, uint32_t medium, dotr_model_verify_t verify) {
    if(!out || *out) return -EINVAL;
    dotr_editor_board_t *b = aligned_alloc(32, sizeof(*b));
    if(!b) return -ENOMEM;
    memset(b, 0, offsetof(dotr_editor_board_t, samples));
    b->work = (dotr_practice_model_work_t){
        .samples=b->samples, .sample_capacity=SAMPLES, .materials=b->materials, .material_capacity=MATERIALS,
        .tracks=b->tracks, .track_capacity=2*NODES,
        .project={.pose=b->pose, .pose_capacity=NODES, .joint_storage=b->joints,
                  .joint_bytes=sizeof(b->joints), .vertices=b->vertices,
                  .accepted=b->accepted, .vertex_capacity=SAMPLES},
    };
    *out = b; /* close also owns a partially opened scene */
    int rc = dotr_practice_assets_begin(&b->scene.assets, medium, verify);
    if(!rc) rc = dotr_szmodel_prepare_editor_groups();
    b->reserved = !rc;
    return rc;
}

int dotr_editor_board_poll(dotr_editor_board_t *b, uint32_t medium) {
    return b && b->reserved ? dotr_practice_scene_poll(&b->scene, medium) : -EINVAL;
}

int dotr_editor_board_prepare(dotr_editor_board_t *b, dotr_editor_bank_t *f,
                             dotr_gallery_bank_t *hud, dotr_duel_window_media_t *windows,
                             uint32_t medium) {
    if(!b || !f || !hud || !windows || !b->reserved) return -EINVAL;
    int rc;
    if(!f->scene.generation) {
        rc = dotr_practice_scene_acquire(&b->scene, medium, &f->scene);
        if(rc) return rc;
    }
    if(!f->stage.after_stage) {
        dotr_practice_draw_view_t view;
        if((rc = dotr_practice_draw_capture_view(&view))) return rc;
        if(!f->stage.generation) {
            dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS];
            size_t offset = 0;
            /* Same physical order as Practice; submission order is unchanged. */
            static const unsigned order[] = {DOTR_WORLD_OPAQUE, DOTR_WORLD_SORTED_WORLD,
                                               DOTR_WORLD_ORDERED_FIELD, DOTR_WORLD_CUTOUT};
            for(unsigned n=0; n<DOTR_PRACTICE_STAGE_SPANS; ++n) {
                unsigned i = order[n];
                if(limits[i] > sizeof(b->packets) - UI - offset) return -ENOSPC;
                spans[i] = (dotr_field_packet_buffer_t){b->packets+offset, limits[i], 0};
                offset += limits[i];
            }
            /* The editor uses marks, not the duel's selected-tile color. */
            rc = dotr_practice_stage_frame_capture_base(&f->stage, &f->scene, &view,
                                                         &b->work, spans);
            if(rc) return rc;
        }
        if(!hud->owner) {
            rc = dotr_gallery_bank_capture(hud, 13, windows, medium, 48);
            if(rc) return rc;
        }
        if(!f->piece.stage_generation) {
            /* Color index zero, but unlike the first duel panel, x = 6. */
            const dotr_duel_player_panels_t panel = {.field_kind=hud->view.editor.selected};
            rc = dotr_practice_preview_capture(&f->preview, &f->scene, &panel, &b->work,
                b->preview, PREVIEW_OP, b->preview+PREVIEW_OP, PREVIEW_PT, &f->piece);
            if(rc) return rc;
            f->piece.left = true;
        }
        rc = dotr_practice_stage_frame_capture_after(&f->stage, &f->scene, &view, &b->work);
        if(rc) return rc;
    }
    pvr_render_ticket_t prior;
    if((rc = dotr_native_world_preceding_ticket(&prior))) return rc;
    if((rc = dotr_practice_stage_frame_finish(&f->stage, f->spans)))
        return rc;
    rc = dotr_practice_preview_render(&f->preview, &f->piece, prior.id ? &prior : NULL);
    f->prepared = !rc;
    return rc;
}

int dotr_editor_board_capture(dotr_editor_board_t *b, dotr_editor_bank_t *f,
                             const dotr_gallery_bank_t *hud, void **packets, size_t *bytes) {
    if(!b || !f || !f->prepared || !hud || hud->mode!=13 || !packets || *packets || !bytes)
        return -EINVAL;
    dotr_field_packet_buffer_t ui = {b->packets+sizeof(b->packets)-UI, UI, 0};
    int rc = dotr_practice_preview_append(&f->preview, &f->piece, ui.packets, UI, &ui.bytes);
    if(!rc) rc = dotr_gallery_bank_map(hud, &ui);
    if(rc) return rc;
    f->spans[DOTR_WORLD_ORDERED_UI] = (dotr_world_span_t){ui.packets, ui.bytes};
    size_t used = 0;
    for(unsigned i=0; i<DOTR_WORLD_LIST_COUNT; ++i) {
        if(f->spans[i].bytes > sizeof(b->packets)-used) return -EOVERFLOW;
        used += f->spans[i].bytes;
    }
    uint8_t *dst = aligned_alloc(32, used);
    if(!dst) return -ENOMEM;
    *packets = dst;
    *bytes = used;
    for(unsigned i=0; i<DOTR_WORLD_LIST_COUNT; ++i) {
        dotr_world_span_t *span = &f->spans[i];
        if(!span->bytes) continue;
        dotr_replay_copy(dst, span->packets, span->bytes);
        span->packets = dst;
        dst += span->bytes;
    }
    return 0;
}

int dotr_editor_board_submit(const dotr_editor_bank_t *f, const dotr_fade_color_t *fades,
                            size_t count, pvr_render_ticket_t *ticket) {
    const uint8_t *fog = f->stage.fog_rgba;
    pvr_fog_vertex_color(fog[0]/255.0f, fog[1]/255.0f, fog[2]/255.0f);
    return dotr_native_world_submit_base(&f->stage.base.packets, f->spans, fades, count, 0, ticket);
}

int dotr_editor_bank_retire(dotr_editor_board_t *b, dotr_editor_bank_t *f, bool close) {
    int rc = dotr_practice_preview_retire(&f->preview, close);
    if(rc) return rc;
    if((rc = dotr_practice_stage_frame_retire(&f->stage, close))) return rc;
    if(f->scene.generation &&
       (rc = dotr_practice_scene_release(&b->scene, f->scene.generation))) return rc;
    f->scene.generation = f->piece.stage_generation = 0;
    f->prepared = false;
    return 0;
}

int dotr_editor_board_close(dotr_editor_board_t **board) {
    dotr_editor_board_t *b = *board;
    if(!b) return 0;
    int rc = dotr_practice_scene_close(&b->scene);
    if(rc) return rc;
    if(b->reserved) dotr_szmodel_retire_practice_groups();
    free(b);
    *board = NULL;
    return 0;
}
