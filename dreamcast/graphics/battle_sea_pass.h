#ifndef DOTR_BATTLE_SEA_PASS_H
#define DOTR_BATTLE_SEA_PASS_H
#include "battle_sea.h"
#include "native_world.h"

/* One zero-initialized stable object per replayable display bank. Never move
 * this object: history borrows the embedded image and surface. */
typedef struct {
    dotr_battle_sea_t sea;
    dotr_scene_model_frame_t reflected;
    pvr_txr_surface_t surface;
    _Alignas(32) sh4der_kos_image_t image;
    sh4der_kos_trail_history_t history;
    pvr_render_ticket_t producer, reader;
    uint64_t generation;
    int phase, failure;
} dotr_sea_pass_t;

/* Call once while the field lease and up to two participating actor leases
 * are held. display and scratch are distinct owned spans. Scratch starts
 * empty and can be reused after resolve succeeds. Supply NULL for absent
 * actors. A failed capture must be discarded, not clocked again. */
int dotr_sea_record(dotr_sea_pass_t *pass, const dotr_battle_fields_t *owner,
    uint32_t lease, const dotr_practice_model_draw_t *const actors[2],
    dotr_practice_model_work_t *work, const dotr_scene_model_frame_t *display,
    const dotr_scene_model_frame_t *scratch, dotr_sea_style_t style, float seconds);

/* Resolve before display submission; retry -EAGAIN with the same bank.
 * preceding is the prior use of global PVR state, or NULL when drained. */
int dotr_sea_resolve(dotr_sea_pass_t *pass, const pvr_render_ticket_t *preceding,
                     dotr_scene_model_frame_t *display);

/* Replay the resolved bank with the battle owner's actor/effect/UI spans.
 * Sea owns the ordered field list. The other lists are optional; the main
 * actor geometry follows the arena in opaque and punch-through. */
int dotr_sea_submit(dotr_sea_pass_t *pass, const dotr_world_span_t *additional,
                    const dotr_fade_color_t *fades, size_t count, unsigned blur,
                    pvr_render_ticket_t *ticket);

/* Stop replay first. submit records the last reader automatically. If using
 * an external compositor instead, supply its final ticket. Keep all loans
 * on failure. */
int dotr_sea_retire(dotr_sea_pass_t *pass, const pvr_render_ticket_t *last_reader, bool close);
#endif
