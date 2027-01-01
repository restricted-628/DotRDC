#include "practice_world.h"
#include "effect_packet_move.h"
#include "practice_actor_game.h"
#include "practice_lesson.h"
#include "dreamcast/practice_entry.h"
#include "dreamcast/practice_mode.h"
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
#include "../effects/shared_effect_window.h"
#include "practice_c604_numeral.h"
#include "duel_clash_card.h"
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
#include "practice_field_glow.h"
#ifdef DOTR_DREAMCAST_PRACTICE_C611
#include "practice_c611.h"
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_AFTERIMAGES
#include "practice_afterimage.h"
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
#include "practice_marker.h"
#endif
#include "practice_c605_flakes.h"
#ifdef DOTR_DREAMCAST_PRACTICE_C612
#include "practice_c612.h"
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
#include "practice_c557.h"
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
#include "practice_homing.h"
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
#include "practice_seal.h"
#endif
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
#include "practice_c500.h"
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C603
#include "practice_c603.h"
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C513
#include "practice_c513.h"
#endif
#include "dreamcast/campaign_effect_draw.h"
#ifdef DOTR_DREAMCAST_BATTLE_POOL
#include "battle_pool.h"
#endif
#endif

#include <dc/cdrom.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>


enum {
    FIRST_WINDOW_PALETTE = 0, LEADER_PALETTE = 2, DIGIT_PALETTE = 48, BUTTON_PALETTE = 49,
    OPAQUE_BYTES = 768 * 1024, CUTOUT_BYTES = 32 * 1024,
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    ORDERED_BYTES = 80 * 1024,
#else
    ORDERED_BYTES = 64 * 1024,
#endif
    SORTED_BYTES = 112 * 1024, UI_BYTES = 32 * 1024,
    /* Physical 372: 8,462 corners + five material runs at full coverage. */
    ACTOR_COVERAGE_BYTES = (8462 + 5) * 32,
    TINT_BYTES = ACTOR_COVERAGE_BYTES, PREVIEW_OP_BYTES = 96 * 1024, PREVIEW_PT_BYTES = 32 * 1024,
    /* Overlays sample ordinary 32-byte TA vertices. Leave the remainder of
     * the opening's 1,052,672-byte TA layout for scene/list overhead. */
    WORLD_BYTES = OPAQUE_BYTES + CUTOUT_BYTES + ORDERED_BYTES + SORTED_BYTES + UI_BYTES,
    MAX_MODEL_VERTICES = DOTR_WORLD_VERTICES, MAX_MODEL_NODES = DOTR_ACTOR_MAX_NODES,
    MAX_MODEL_JOINTS = DOTR_ACTOR_MAX_JOINTS,
    MAX_MODEL_MATERIALS = 256,
};

_Static_assert(WORLD_BYTES + 4096 <= 1052672, "practice must fit the shared TA profile");

static struct {
    dotr_practice_world_t world;
    dotr_practice_scene_owner_t scene;
    dotr_duel_window_media_t windows;
    dotr_duel_hand_media_t cards;
    dotr_practice_card_frame_t card_work;
    dotr_practice_model_work_t model_work;
    dotr_practice_lesson_t lesson;
    dotr_gallery_cache_t *gallery;
    dotr_gallery_queue_t pictures;
    void *packets, *math;
    int listener, failure;
    uint32_t observed, medium;
    bool listener_live, started, stage_ready, actors_ready, cards_ready, clash_ready;
    pvr_poly_hdr_t invert, fade, turn_reveal;
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
    uint32_t clash_generation;
    pvr_poly_hdr_t numeral, glow[DOTR_C604_QUAD_COUNT];
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
    pvr_poly_hdr_t ring_add, ring_replace;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
    pvr_poly_hdr_t marker;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    dotr_practice_c612_materials_t crush;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
    dotr_practice_c557_materials_t leader_hit;
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    dotr_homing_materials_t homing;
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    dotr_seal_materials_t seal;
#endif
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
    dotr_practice_c500_materials_t curse;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    pvr_poly_hdr_t terrain_spark;
#endif
    dotr_practice_c605_materials_t defeat;
#endif
} room;

extern int SzEffect_IsUse2(int group, int card);

static void media_changed(const cdrom_media_event_t *event, void *context) {
    (void)context;
    __atomic_store_n(&room.observed, event->current.sequence, __ATOMIC_RELEASE);
}

static uint32_t medium(void) {
    return __atomic_load_n(&room.observed, __ATOMIC_ACQUIRE) + 1;
}

#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
extern int RhBase_GetScreenCenter(int *x, int *y);

typedef struct {
    dotr_field_packet_buffer_t *span;
    const dotr_duel_panel_frame_t *unbound_media;
    dotr_duel_effect_cards_t *cards;
    dotr_duel_effect_palette_t *palette;
    dotr_field_history_t *history;
    float x, y;
    unsigned active_card, slot, single_card, clashes;
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    unsigned terrain_invocations, reveal_invocations, crest_invocations;
    dotr_practice_c513_t terrain;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_AFTERIMAGES
    dotr_practice_afterimage_t afterimage;
#endif
    union {
        dotr_practice_c604_numeral_t c604;
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
        dotr_homing_capture_t homing;
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
        dotr_seal_capture_t seal;
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
        dotr_field_glow_t field_glow;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
        dotr_practice_marker_t marker;
#endif
        dotr_practice_c605_flakes_t c605;
#ifdef DOTR_DREAMCAST_PRACTICE_C603
        dotr_practice_c603_t c603;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
        dotr_practice_c612_t c612;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
        struct {
            dotr_practice_c557_t c557;
#if defined(DOTR_DREAMCAST_PRACTICE_C523) && defined(DOTR_DREAMCAST_PRACTICE_C603)
            dotr_practice_c603_t breakup; /* live beside particles only in rule 023 */
#endif
        };
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
        dotr_practice_c500_t c500;
#endif
#if defined(DOTR_DREAMCAST_PRACTICE_C611) && defined(DOTR_DREAMCAST_PRACTICE_FIELD_GLOW)
        dotr_practice_c611_t c611;
#endif
    } capture;
} clash_frame_t;

static int bind_clash(const dotr_duel_panel_frame_t *media) {
    if(!media->windows.generation || !media->effects || !media->numerals || !media->sparks || !media->glow)
        return -ENODATA;
    if(room.clash_generation == media->windows.generation)
        return 0;
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
    dotr_practice_marker_bind(&room.marker);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
    dotr_field_glow_bind(&room.ring_add,&room.ring_replace);
#endif
    const pvr_txr_surface_t *surfaces[DOTR_C604_QUAD_COUNT] = {
        [DOTR_C604_QUAD_SPARK] = media->sparks,
        [DOTR_C604_QUAD_RADIAL1] = media->sparks,
        [DOTR_C604_QUAD_ROTATED] = &media->glow[DOTR_DUEL_GLOW_ROTATED],
        [DOTR_C604_QUAD_RING] = &media->glow[DOTR_DUEL_GLOW_RING],
        [DOTR_C604_QUAD_RADIAL0] = &media->glow[DOTR_DUEL_GLOW_RADIAL],
        [DOTR_C604_QUAD_SLASH] = &media->glow[DOTR_DUEL_GLOW_SLASH],
        [DOTR_C604_QUAD_ACTIVATION_RING] = media->activation_ring,
        [DOTR_C604_QUAD_CREST] = &media->glow[DOTR_DUEL_GLOW_CREST],
#ifdef DOTR_DREAMCAST_PRACTICE_BOARDS
        [DOTR_C604_QUAD_BOARD0] = &media->glow[DOTR_DUEL_GLOW_BOARD0],
        [DOTR_C604_QUAD_BOARD1] = &media->glow[DOTR_DUEL_GLOW_BOARD1],
#endif
    };
    int status = dotr_practice_c604_numeral_bind(&room.numeral, media->numerals);
    for(unsigned i = 0; !status && i < DOTR_C604_QUAD_COUNT; ++i) {
#ifndef DOTR_DREAMCAST_PRACTICE_BOARDS
        if(i == DOTR_C604_QUAD_BOARD0 || i == DOTR_C604_QUAD_BOARD1)
            continue;
#endif
        if(i != DOTR_C604_QUAD_ACTIVATION_RING || surfaces[i])
            status = dotr_practice_c604_glow_bind(&room.glow[i], i, surfaces[i]);
    }
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    if(!status)
        status = dotr_practice_glow_depth_spark_bind(&room.terrain_spark, media->sparks);
#endif
    if(!status)
        status = dotr_practice_c605_flakes_bind(&room.defeat, &media->effects[DOTR_DUEL_FX_SURFACE_DEFEAT]);
#ifdef DOTR_DREAMCAST_PRACTICE_C500
    if(!status)
        status = dotr_practice_c500_bind(&room.curse, media->curse, media->bolts);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
    if(!status)
        status = dotr_practice_c557_bind(&room.leader_hit, media->hit);
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(!status)
        status = dotr_practice_c523_bind(&room.leader_hit,&media->glow[DOTR_DUEL_GLOW_MOTES]);
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    if(!status) status=dotr_homing_bind(&room.homing,&media->glow[DOTR_DUEL_GLOW_HOMING],
                                        &room.numeral,&room.leader_hit);
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    if(!status) status=dotr_seal_bind(&room.seal,media);
#endif
#endif
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    if(!status)
        status = dotr_practice_c612_bind(&room.crush, media->sparks, media->hit);
#endif
    if(!status)
        room.clash_generation = media->windows.generation;
    return status;
}

#ifdef DOTR_DREAMCAST_PRACTICE_C557
static bool uses_hit_materials(unsigned card) {
#ifdef DOTR_DREAMCAST_PRACTICE_FLAMES
    if(card == 503 || card == 545)
        return true;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(card == 523) return true;
#endif
    return card == 557;
}
#endif

static int clash_before(void *context, unsigned slot, unsigned card) {
    clash_frame_t *frame = context;
    if(frame->active_card)
        return -ENOTSUP;
    /* Gravity only moves units. Bind the HUD materials on the first
     * actual draw, before that member can advance. */
    if(frame->unbound_media) {
        const int rc = bind_clash(frame->unbound_media);
        if(rc < 0) return rc;
        frame->unbound_media = NULL;
    }
    const bool clash = card == 604 || card == 605;
    if(clash && frame->clashes >= 2) return -ENOTSUP;
    unsigned family = clash ? 604 : card;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(card == 603) family = 523;
#endif
    /* Each C620 invocation opens and closes its own span over the same
     * prepared sheet. Preflight bounds the number of slots. */
    if(frame->single_card &&
       (family != frame->single_card ||
        (family != 500 && family != 612 && family != 523 && family != 604 && family != 620)))
        return -ENOTSUP;
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    if(card == 513 || card == 514 || card == 531 || card == 532 || card == 613) {
        if(frame->crest_invocations || frame->reveal_invocations || (card != 513 && frame->terrain_invocations) ||
           frame->terrain_invocations == 2)
            return -ENOTSUP;
        const int status = dotr_practice_c513_open(&frame->terrain);
        if(status < 0)
            return status;
        if(card == 514 || card == 531 || card == 532)
            ++frame->crest_invocations;
        else if(card == 613)
            ++frame->reveal_invocations;
        else
            ++frame->terrain_invocations;
        frame->slot = slot;
        frame->active_card = card;
        return 0;
    }
    if(frame->terrain_invocations || frame->reveal_invocations || frame->crest_invocations)
        return -ENOTSUP;
#endif
    int status;
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    const unsigned pool_mask=dotr_battle_pool_mask(card);
    if(pool_mask || card==20 || card==34) {
        if(dotr_c_scene_mask(card) || dotr_b_mesh_mask(card))
            status = dotr_c_scene_begin(frame->span, frame->x, frame->y, card, frame->cards);
        else if(card==20 || card==34 || dotr_battle_rain_mask(card))
            status = dotr_battle_weather_begin(frame->span, frame->x, frame->y, card);
        else if(dotr_battle_arc_mask(card))
            status = dotr_battle_arc_begin(frame->span, frame->x, frame->y, card);
        else if(dotr_battle_fountain_mask(card))
            status = dotr_battle_fountain_begin(frame->span, frame->x, frame->y, card);
        else if(dotr_battle_orbit_mask(card))
            status = dotr_battle_orbit_begin(frame->span, frame->x, frame->y, card);
        else if(dotr_battle_burst_mask(card))
            status = dotr_battle_burst_begin(frame->span, frame->x, frame->y, card);
        else if(pool_mask==DOTR_POOL_SWAY)
            status = dotr_battle_sway_begin(frame->span, frame->x, frame->y);
        else if(pool_mask==DOTR_POOL_BILLBOARD)
            status = dotr_battle_billboard_begin(frame->span, frame->x, frame->y);
        else if(dotr_battle_emitter_mask(card))
            status = dotr_battle_emitter_begin(frame->span, frame->x, frame->y, card);
        else if(dotr_battle_ripple_selector(card))
            status = dotr_battle_ripple_begin(frame->span, frame->x, frame->y);
        else if(card == DOTR_EFFECT_B096)
            status = dotr_battle_pool_begin(frame->span, frame->x, frame->y);
        else
            status = dotr_battle_jitter_begin(frame->span, frame->x, frame->y);
        if(!status) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    if(card==518 || card==533) {
        status=dotr_seal_begin(&frame->capture.seal,frame->span,&room.seal,card,frame->x,frame->y);
        if(!status) { frame->active_card=frame->single_card=card; frame->slot=slot; }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    if(card==509 || card==547) {
        status=dotr_homing_begin(&frame->capture.homing,frame->span,&room.homing,frame->x,frame->y);
        if(!status) { frame->active_card=frame->single_card=card; frame->slot=slot; }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
    if(card==501 || card==502) {
        status=dotr_field_glow_begin(&frame->capture.field_glow,frame->span,frame->x,frame->y,
                                     &room.ring_add,&room.invert,&room.ring_replace);
        if(!status) { frame->active_card=frame->single_card=card; frame->slot=slot; }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_AFTERIMAGES
    if(card == 538 || card == 615
#if defined(DOTR_DREAMCAST_PRACTICE_FLAMES) && defined(DOTR_DREAMCAST_PRACTICE_C557)
       || card == 540
#endif
    ) {
        /* The card anchor is inserted after the particles at key zero and
         * replays first. Remember this offset before recording any particles. */
        status = dotr_practice_afterimage_begin(&frame->afterimage, frame->cards, frame->span->bytes);
#if defined(DOTR_DREAMCAST_PRACTICE_FLAMES) && defined(DOTR_DREAMCAST_PRACTICE_C557)
        if(!status && card == 540) {
            status = dotr_practice_c557_begin(&frame->capture.c557, &room.leader_hit,
                                              frame->span, frame->x, frame->y);
            if(status < 0)
                return dotr_practice_afterimage_finish(&frame->afterimage, status);
        }
#endif
        if(!status) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
    if((card >= 606 && card <= 608) || card == DOTR_EFFECT_M000) {
        status = dotr_practice_marker_begin(&frame->capture.marker, frame->span, &room.marker, frame->x, frame->y);
        if(!status) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
    if(card == 500) {
        static const float viewport[] = {0, 16, 640, 464};
        status = dotr_practice_c500_begin(&frame->capture.c500, &room.curse,
                                         frame->span, frame->x, frame->y, viewport);
        if(status == 0) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(family == 523) {
        dotr_practice_c557_t *particles = &frame->capture.c557;
        if(!frame->single_card) {
            status = dotr_practice_c557_begin(particles, &room.leader_hit, frame->span, frame->x, frame->y);
            if(status) return status;
            frame->single_card = family;
        }
#ifdef DOTR_DREAMCAST_PRACTICE_C603
        if(card == 603) {
            status = dotr_practice_c523_anchor_begin(particles);
            if(status) return status;
            status = dotr_practice_c603_begin(&frame->capture.breakup, frame->span, frame->cards, frame->x, frame->y);
            if(status) return status;
        }
#endif
        frame->active_card = card;
        frame->slot = slot;
        return 0;
    }
#endif
    if(uses_hit_materials(card)) {
        status = dotr_practice_c557_begin(&frame->capture.c557, &room.leader_hit,
                                         frame->span, frame->x, frame->y);
        if(status == 0) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    if(card == 612) {
        status = 0;
        if(!frame->single_card)
            status = dotr_practice_c612_begin(&frame->capture.c612, &room.crush,
                                             frame->span, frame->x, frame->y);
        if(status == 0) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C603
    if(card == 603) {
        status = dotr_practice_c603_begin(&frame->capture.c603, frame->span, frame->cards, frame->x, frame->y);
        if(status == 0) {
            frame->active_card = frame->single_card = card;
            frame->slot = slot;
        }
        return status;
    }
#endif
#if defined(DOTR_DREAMCAST_PRACTICE_C611) && defined(DOTR_DREAMCAST_PRACTICE_FIELD_GLOW)
    if(card == 611) {
        status = dotr_practice_c611_begin(&frame->capture.c611,frame->span,
            &room.glow[DOTR_C604_QUAD_ROTATED],&room.glow[DOTR_C604_QUAD_SPARK],&room.ring_add,
            frame->x,frame->y);
        if(!status) { frame->active_card=frame->single_card=card; frame->slot=slot; }
        return status;
    }
#endif
    if(card != 604 && card != 605 && card != 601)
        return -ENOTSUP;
    if(clash && frame->clashes++)
        frame->cards = &room.card_work.second_clash;
    if(card == 604 || card == 601) {
        dotr_practice_c604_numeral_t *out = &frame->capture.c604;
        status = dotr_practice_c604_numeral_begin(out, &room.numeral, frame->span, frame->x, frame->y);
        if(status < 0)
            return status;
        for(unsigned i = 0; !status && i < DOTR_C604_QUAD_COUNT; ++i) {
            if(i != DOTR_C604_QUAD_ACTIVATION_RING || card == 601)
                status = dotr_practice_c604_attach_glow(out, i, &room.glow[i]);
        }
        if(!status)
            status = dotr_practice_c604_capture_cards(out, frame->cards);
        if(!status && card == 604)
            status = dotr_practice_c604_attach_slash_palette(out, frame->palette);
        if(status < 0)
            return dotr_practice_c604_numeral_finish(out, status);
    } else {
        dotr_practice_c605_flakes_t *out = &frame->capture.c605;
        status = dotr_practice_c605_flakes_begin(out, &room.defeat, frame->span, frame->x, frame->y);
        if(status < 0)
            return status;
        status = dotr_practice_c605_capture_cards(out, frame->cards);
        if(status < 0)
            return dotr_practice_c605_flakes_finish(out, status);
    }
    frame->active_card = card;
    frame->single_card = family;
    frame->slot = slot;
    return 0;
}

static int clash_after(void *context, unsigned slot, unsigned card, int invoke_status) {
    clash_frame_t *frame = context;
    if(!frame->active_card)
        return -ESTALE;
    if(card != frame->active_card || slot != frame->slot)
        invoke_status = -ESTALE;
    card = frame->active_card;
    frame->active_card = 0;
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    if(card==20 || card==34 || dotr_battle_pool_mask(card)) {
        int status = dotr_battle_pool_finish(invoke_status);
        if(!status) {
            dotr_field_history_t prior={.offset=frame->span->bytes, .level=6};
            if(dotr_c_scene_mask(card) || dotr_b_mesh_mask(card)) prior.argb=dotr_c_scene_history(prior.rect);
            if(prior.argb || dotr_battle_pool_has_history()) {
                if(!frame->history || frame->history->level) return -ENOTSUP;
                *frame->history=prior;
            }
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    if(card==518 || card==533) {
        int status=dotr_seal_finish(&frame->capture.seal,invoke_status);
        if(!status) frame->palette->seal=card==518?1:2;
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    if(card==509 || card==547) {
        const int status=dotr_homing_finish(&frame->capture.homing,invoke_status);
        if(!status) frame->palette->positive_numeral=frame->capture.homing.numeral_tint==2;
        return status;
    }
#endif
#if defined(DOTR_DREAMCAST_PRACTICE_C611) && defined(DOTR_DREAMCAST_PRACTICE_FIELD_GLOW)
    if(card == 611) return dotr_practice_c611_end(&frame->capture.c611,frame->palette,invoke_status);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
    if(card==501 || card==502) return dotr_field_glow_finish(&frame->capture.field_glow,invoke_status);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_AFTERIMAGES
#if defined(DOTR_DREAMCAST_PRACTICE_FLAMES) && defined(DOTR_DREAMCAST_PRACTICE_C557)
    if(card == 540) {
        const int particles = dotr_practice_c557_finish(&frame->capture.c557, invoke_status);
        return dotr_practice_afterimage_finish(&frame->afterimage, particles);
    }
#endif
    if(card == 538 || card == 615)
        return dotr_practice_afterimage_finish(&frame->afterimage, invoke_status);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
    if((card >= 606 && card <= 608) || card == DOTR_EFFECT_M000)
        return dotr_practice_marker_finish(&frame->capture.marker, invoke_status);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
    if(card == 500) {
        const int status = dotr_practice_c500_finish(&frame->capture.c500, invoke_status);
        if(status == 0) {
            frame->palette->curse = true;
            frame->palette->bolt_tint |= frame->capture.c500.bolt_tint;
        }
        return status;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    if(card == 513 || card == 514 || card == 531 || card == 532 || card == 613)
        return dotr_practice_c513_close(&frame->terrain, invoke_status);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(card == 523)
        return invoke_status ? invoke_status : frame->capture.c557.error;
#ifdef DOTR_DREAMCAST_PRACTICE_C603
    if(card == 603) {
        const int ended = dotr_practice_c603_finish(&frame->capture.breakup, invoke_status);
        return ended ? ended : dotr_practice_c523_anchor_end(&frame->capture.c557);
    }
#endif
#endif
    if(uses_hit_materials(card))
        return dotr_practice_c557_finish(&frame->capture.c557, invoke_status);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    if(card == 612)
        return invoke_status != 0 ? invoke_status : frame->capture.c612.error;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C603
    if(card == 603)
        return dotr_practice_c603_finish(&frame->capture.c603, invoke_status);
#endif
    /* Activation, damage and defeat use the same foreground layer. The
     * detail flag selects the texture cache independently of depth mode. */
    if((card == 601 || card == 604 || card == 605) && !invoke_status && frame->cards) {
        for(unsigned i = 0; i < frame->cards->count; ++i) {
            dotr_duel_card_draw_t *draw = &frame->cards->cards[i];
            const unsigned detail = draw->mode & DOTR_CLASH_DETAIL;
            if(draw->material.large && (draw->mode & ~DOTR_CLASH_DETAIL) == DOTR_CARD_EFFECT_DRAW)
                draw->mode = DOTR_CARD_HAND_FOREGROUND | detail;
        }
    }
    if(card == 605)
        return dotr_practice_c605_flakes_finish(&frame->capture.c605, invoke_status);
    const int status = dotr_practice_c604_numeral_finish(&frame->capture.c604, invoke_status);
    if(status == 0 && card == 601)
        frame->palette->activation_tint = frame->capture.c604.run != DOTR_C604_QUAD_COUNT;
    return status;
}
#endif

static int scene_effects(void *context, const dotr_practice_scene_frame_t *scene,
                         const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
                         dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS],
                         const uint8_t fog[4], dotr_duel_effect_cards_t *anchors,
                         dotr_duel_effect_palette_t *palette, dotr_field_history_t *history,
                         const dotr_duel_panel_frame_t *media) {
    (void)context; (void)scene; (void)view; (void)work; (void)fog;
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
    room.card_work.second_clash.count = 0;
    if(!SzEffect_IsUse2(-1, -1))
        return 0;
    int center_x, center_y;
    RhBase_GetScreenCenter(&center_x, &center_y);
    clash_frame_t frame = {
        .unbound_media = media, .history = history,
        .span = &spans[DOTR_WORLD_ORDERED_FIELD], .cards = anchors, .palette = palette,
        .x = center_x - 320, .y = center_y - 240,
    };
    const dotr_campaign_effect_capture_t capture = {
        .before = clash_before, .after = clash_after, .context = &frame,
    };
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    dotr_practice_c513_begin(&frame.terrain, frame.span, frame.x, frame.y);
#endif
    int draw = dotr_practice_effects_draw(&capture);
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(frame.single_card == 523) {
        draw = dotr_practice_c557_finish(&frame.capture.c557, draw);
        if(!draw && anchors->fragments) anchors->offset = frame.capture.c557.anchor_offset;
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    if(draw == 0 && (frame.terrain_invocations || frame.reveal_invocations || frame.crest_invocations)) {
        draw = dotr_practice_c513_finish(&frame.terrain, room.glow, &room.terrain_spark);
        if(draw == 0 && frame.terrain.count) {
            palette->terrain_tint = frame.terrain_invocations != 0;
            palette->reveal_tint = frame.reveal_invocations != 0;
        }
    }
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    if(frame.single_card == 612) {
        draw = dotr_practice_c612_finish(&frame.capture.c612, draw);
        if(draw == 0)
            palette->crush_tint = frame.capture.c612.waves != 0;
    }
#endif
    return draw;
#else
    (void)spans; (void)anchors; (void)palette; (void)history; (void)media;
    return SzEffect_IsUse2(-1, -1) ? -ENOTSUP : 0;
#endif
}

static int append_fade(dotr_field_packet_buffer_t *ui, unsigned fade, bool turn_reveal) {
    if(!fade)
        return 0;
    /* GS ALPHA 0x42 subtracts the scaled white source. PowerVR
     * implements the same saturated order as the board marks. */
    const size_t stride = sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t);
    const unsigned passes = turn_reveal ? 1 : 3;
    if(ui->capacity - ui->bytes < passes * stride)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)ui->packets + ui->bytes;
    const unsigned gain = (fade * 255 + 64) >> 7;
    const pvr_poly_hdr_t *headers[] = {&room.invert, &room.fade, &room.invert};
    for(unsigned draw = 0; draw < passes; ++draw) {
        memcpy(next, turn_reveal ? &room.turn_reveal : headers[draw], sizeof(*headers[draw]));
        pvr_vertex_t *vertices = (void *)(next + sizeof(*headers[draw]));
        const uint32_t color = turn_reveal ? ((fade * 255u / 128u) << 24) :
            draw == 1 ? 0xff000000 | gain * 0x010101 : 0xffffffff;
        for(unsigned i = 0; i < 4; ++i)
            vertices[i] = (pvr_vertex_t){
                .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = i & 1 ? 640.0f : 0.0f,
                .y = turn_reveal ? (i & 2 ? 480.0f : 0.0f) : (i & 2 ? 464.0f : 16.0f),
                .z = 0xfffffd * 0x1p-24f, .argb = color,
            };
        next += stride;
    }
    ui->bytes += passes * stride;
    return 0;
}

static int scene_after(const dotr_practice_dialog_bank_t *dialog,
                       dotr_field_packet_buffer_t *ui, const dotr_field_packet_buffer_t *join,
                       const dotr_duel_panel_materials_t *materials) {
    const dotr_practice_after_t *frame=&dialog->capture;
    int status = append_fade(ui, frame->fade, frame->turn_reveal);
    if(status == 0 && join->capacity) {
        /* The authored after layer is fade, joining cards, then dialog.
         * The join stays in its original tail until the fade is written,
         * even when the UI destination is a larger borrowed span. */
        ui->capacity += join->capacity;
        dotr_packet_move((uint8_t *)ui->packets + ui->bytes, join->packets, join->bytes);
        ui->bytes += join->bytes;
    }
    if(!status) status=dotr_duel_modal_append(materials,&frame->modal,&dialog->art,ui);
    if(!status && frame->detail_visible)
        status=dotr_duel_detail_append(materials,frame,&dialog->art,ui);
    const dotr_practice_card_frame_t *cards=dialog->scratch;
    if(!status && cards->popup_bytes) {
        if(cards->popup_bytes>ui->capacity-ui->bytes) return -ENOSPC;
        memcpy((uint8_t *)ui->packets+ui->bytes,cards->popup_packets,cards->popup_bytes);
        ui->bytes+=cards->popup_bytes;
    }
    if(!status && (frame->hand_visible || frame->dialog != DOTR_PRACTICE_NO_DIALOG))
        status = dotr_practice_lesson_append(&room.lesson,frame,ui,materials);
    return status;
}

static int finish_close(void) {
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
    if(dotr_shared_clash_drain()) return -EAGAIN;
#endif
    int status = dotr_practice_actor_game_close();
    if(status == 0 && room.cards.medium)
        status = dotr_duel_hand_media_close(&room.cards);
    if(status == 0 && room.windows.medium)
        status = dotr_duel_window_media_close(&room.windows);
    if(status == 0 && room.scene.assets.state)
        status = dotr_practice_scene_close(&room.scene);
    if(status == 0 && room.gallery && room.gallery->initialized) {
        status = dotr_gallery_close(room.gallery);
        if(status == -EBUSY)
            status = -EAGAIN;
    }
    if(status < 0)
        return status;
    if(room.listener_live && cdrom_media_event_handler_remove(room.listener) < 0)
        return errno ? -errno : -EIO;
    free(room.gallery);
    free(room.packets);
    free(room.math);
    memset(&room, 0, sizeof(room));
    return 0;
}

static int begin(const int leaders[2]) {
    if(!dotr_practice_assets_support_leaders(leaders))
        return -ENOENT;
    if(room.started || room.listener_live)
        return -EBUSY;
    room.listener = cdrom_media_event_handler_add(media_changed, NULL);
    if(room.listener < 0)
        return errno ? -errno : -EIO;
    room.listener_live = true;
    room.medium = medium();
    int status = dotr_practice_scene_begin(&room.scene, room.medium, NULL, leaders);
    if(status < 0)
        return status;
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_OP_POLY);
    base.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type = PVR_FOG_VERTEX;
    base.gen.specular = true;
    base.txr.env = PVR_TXRENV_MODULATE;
    status = dotr_practice_actor_game_begin(room.medium, NULL, &base);
    if(status == 0)
        room.started = true;
    return status;
}

static int configure_windows(void) {
    if(!room.windows.medium) {
        int16_t portrait_rows[2];
        dotr_duel_player_panel_portraits(portrait_rows);
        int status = dotr_duel_window_media_begin_practice(&room.windows, room.medium, FIRST_WINDOW_PALETTE,
                                                           DIGIT_PALETTE, BUTTON_PALETTE, portrait_rows,
                                                           dotr_practice_actor_game_palette());
        if(status == 0)
            status = dotr_duel_window_media_enable_bases(&room.windows, LEADER_PALETTE,
                                                        PVR_FILTER_BILINEAR, PVR_UVCLAMP_UV);
        if(status == 0)
            status = dotr_duel_window_media_enable_banner_font(&room.windows);
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
        if(status == 0)
            status = dotr_duel_window_media_enable_compact_effects(&room.windows);
        if(status == 0)
            status = dotr_duel_window_media_enable_numerals(&room.windows);
        if(status == 0)
            status = dotr_duel_window_media_enable_sparks(&room.windows);
        if(status == 0)
            status = dotr_duel_window_media_enable_glow(&room.windows);
#if defined(DOTR_DREAMCAST_PRACTICE_C557) || defined(DOTR_DREAMCAST_PRACTICE_C612)
        if(status == 0)
            status = dotr_duel_window_media_enable_hit(&room.windows);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
        if(status == 0)
            status = dotr_duel_window_media_enable_curse(&room.windows);
        if(status == 0)
            status = dotr_duel_window_media_enable_bolts(&room.windows);
#ifdef DOTR_DREAMCAST_PRACTICE_C601
        if(status == 0)
            status = dotr_duel_window_media_enable_activation(&room.windows);
#endif
#endif
#endif
        if(status < 0)
            return status;
    }
    return 0;
}

static int prepare_windows_and_cards(void) {
    if(!room.gallery) {
        room.gallery = aligned_alloc(32, sizeof(*room.gallery));
        if(!room.gallery)
            return -ENOMEM;
        /* The two 144 KiB picture windows are filled before publication. */
        room.gallery->issued = 0;
        room.gallery->initialized = 0;
        room.pictures.cache = room.gallery;
        const int status = dotr_gallery_init_duel(room.gallery, DOTR_GALLERY_FILE_BYTES,
                                                          DOTR_GALLERY_ROWS);
        if(status < 0)
            return status;
    }
    int status = dotr_duel_window_media_poll(&room.windows, room.medium, NULL);
    if(status < 0)
        return status;
    if(!room.cards.medium) {
        status = dotr_duel_hand_media_open(&room.cards, DOTR_PRACTICE_HAND_SLOTS, room.medium, &room.pictures, NULL);
        if(status == 0)
            status = dotr_duel_hand_media_enable_campaign_backs(&room.cards);
        if(status == 0)
            status = dotr_duel_hand_media_enable_field(&room.cards, DOTR_PRACTICE_FIELD_SLOTS);
    }
    return status;
}

static int arm(void) {
    dotr_duel_window_view_t windows;
    int status = dotr_duel_window_media_acquire(&room.windows, room.medium, &windows);
    if(status < 0)
        return status;
    status = dotr_practice_lesson_open(&room.lesson, &windows, &room.windows.lesson);
    const int released = dotr_duel_windows_release(&room.windows.assets, windows.generation);
    if(status < 0 || released < 0)
        return status < 0 ? status : released;
    const size_t math_sizes[] = {
        DOTR_BOARD_SAMPLES * sizeof(retained_sample_t),
        MAX_MODEL_MATERIALS * sizeof(dotr_model_material_t),
        2 * MAX_MODEL_NODES * sizeof(dotr_model_motion_tracks_t),
        MAX_MODEL_NODES * sizeof(dotr_model_pose_t),
        MAX_MODEL_JOINTS * sizeof(dotr_model_point_joint_t),
        MAX_MODEL_VERTICES * sizeof(dotr_model_vertex_t),
        MAX_MODEL_VERTICES * sizeof(bool),
    };
    size_t offsets[sizeof(math_sizes) / sizeof(*math_sizes)], bytes = 0;
    for(unsigned i = 0; i < sizeof(math_sizes) / sizeof(*math_sizes); ++i) {
        offsets[i] = bytes;
        bytes += (math_sizes[i] + 31) & ~(size_t)31;
    }
    room.math = aligned_alloc(32, bytes);
    room.packets = aligned_alloc(32, WORLD_BYTES + TINT_BYTES + PREVIEW_OP_BYTES +
                                       PREVIEW_PT_BYTES + 2 * ACTOR_COVERAGE_BYTES);
    if(!room.math || !room.packets)
        return -ENOMEM;

    uint8_t *math = room.math;
    room.model_work = (dotr_practice_model_work_t){
        .samples = (void *)(math + offsets[0]), .sample_capacity = DOTR_BOARD_SAMPLES,
        .materials = (void *)(math + offsets[1]), .material_capacity = MAX_MODEL_MATERIALS,
        .tracks = (void *)(math + offsets[2]), .track_capacity = 2 * MAX_MODEL_NODES,
        .project = {
            .pose = (void *)(math + offsets[3]), .pose_capacity = MAX_MODEL_NODES,
            .joint_storage = math + offsets[4], .joint_bytes = math_sizes[4],
            .vertices = (void *)(math + offsets[5]), .accepted = (void *)(math + offsets[6]),
            .vertex_capacity = MAX_MODEL_VERTICES,
        },
    };
    dotr_practice_frame_buffers_t scratch;
    dotr_practice_frame_buffer_t *ranges[] = {
        &scratch.lists[DOTR_WORLD_OPAQUE],
        &scratch.lists[DOTR_WORLD_SORTED_WORLD], &scratch.lists[DOTR_WORLD_ORDERED_FIELD],
        &scratch.lists[DOTR_WORLD_CUTOUT], &scratch.lists[DOTR_WORLD_ORDERED_UI],
        &scratch.preview_opaque, &scratch.preview_cutout,
        &scratch.actor_coverage[0], &scratch.actor_coverage[1], &scratch.tint,
    };
    const size_t sizes[] = { OPAQUE_BYTES, SORTED_BYTES, ORDERED_BYTES, CUTOUT_BYTES, UI_BYTES,
        PREVIEW_OP_BYTES, PREVIEW_PT_BYTES, ACTOR_COVERAGE_BYTES, ACTOR_COVERAGE_BYTES, TINT_BYTES };
    uint8_t *next = room.packets;
    for(unsigned i = 0; i < sizeof(sizes) / sizeof(*sizes); ++i) {
        *ranges[i] = (dotr_practice_frame_buffer_t){next, sizes[i]};
        next += sizes[i];
    }

    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_TR_POLY);
    base.gen.culling = PVR_CULLING_NONE;
    base.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    base.depth.write = PVR_DEPTHWRITE_DISABLE;
    base.blend.src = PVR_BLEND_ONE;
    base.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&room.fade, &base);
    base.blend.src = PVR_BLEND_INVDESTCOLOR;
    base.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&room.invert, &base);
    base.blend.src = PVR_BLEND_SRCALPHA;
    base.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(&room.turn_reveal, &base);

    const dotr_practice_frame_sources_t sources = {
        .scene = &room.scene, .windows = &room.windows, .cards = &room.cards,
        .card_scratch = &room.card_work, .model_scratch = &room.model_work, .effects = scene_effects,
        .after = scene_after, .medium = room.medium, .back_generation = 1,
    };
    return dotr_practice_world_arm_shared(&room.world, &sources, &scratch);
}

static int poll(void) {
    if(room.failure)
        return room.failure;
    if(room.world.armed)
        return medium() == room.medium ? 0 : -ESTALE;
    if(!room.started || medium() != room.medium)
        return -ESTALE;
    int status = 0;
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
    /* Overlap the single cold clash range with normal scene preparation. */
    if(!room.clash_ready) room.clash_ready = dotr_shared_clash_step() == 0;
#endif
    if(!room.stage_ready) {
        status = dotr_practice_scene_poll(&room.scene, room.medium);
        room.stage_ready = status == 0;
    }
    if(!status && !room.actors_ready) {
        status = dotr_practice_actor_game_poll(room.medium);
        room.actors_ready = status == 0;
        /* Once both bookings have selected their palette, the panel layout
         * depends only on the decks. Keep HUD I/O behind leader reads. */
        if((!status || status == -EAGAIN) && !room.windows.medium &&
           dotr_practice_actor_game_palette()) {
            int configured = configure_windows();
            if(configured < 0) status = configured;
        }
    }
    if(!status && !room.cards_ready) {
        status = prepare_windows_and_cards();
        room.cards_ready = status == 0;
    }
    if(status == 0)
        status = dotr_duel_hand_media_warm(&room.cards, &room.card_work.hand, dotr_duel_opening_hand);
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
    if(!status && !room.clash_ready) return -EAGAIN;
#endif
    if(status == 0)
        status = arm();
    return status < 0 && status != -EAGAIN ? (room.failure = status) : status;
}

static int close_mode(void) {
    return dotr_native_world_switch(NULL);
}

#ifdef DOTR_DREAMCAST_BATTLE_WORLD
static int enter_arena(unsigned stage) {
    return dotr_practice_world_battle_enter(stage, medium(), NULL);
}
#endif

int dotr_first_practice_enter(void) {
    static const dotr_practice_mode_t mode = {
        .begin = begin, .poll = poll, .close = close_mode,
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
        .battle_enter = enter_arena, .battle_leave = dotr_practice_world_battle_leave,
#endif
    };
    const int status = dotr_practice_world_select(&room.world, finish_close);
    if(status)
        return status;
    return dotr_practice_mode_install(&mode);
}

int dotr_first_practice_leave(void) {
    return dotr_practice_mode_close();
}
