#include "campaign_map_present.h"
#include "replay_copy.h"
#include "duel_dialog.h"
#include "campaign_map_world.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "campaign_map_effects.h"
#endif
#include "campaign_cinema_bars.h"
#include "dreamcast/campaign_continue_prompt.h"
#include "duel_card_draw_pvr.h"
#include "duel_field_card_media.h"
#include "ready_texture_read.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { MAP_TA_BYTES = 1052672, MAP_PACKET_BYTES = MAP_TA_BYTES - 4096 };

typedef struct {
    dotr_map_panel_t panel; /* First: the shared game UI callback context. */
    dotr_map_layer_sink_t sink;
    dotr_campaign_map_frame_t map;
    dotr_field_packet_buffer_t ui;
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT];
    void *snapshot;
    bool held, layers, ready;
} bank_t;

typedef struct {
    dotr_map_presenter_t host;
    uint32_t medium;
    dotr_map_hud_t hud;
    /* Only one pending capture. Sampled bases are immutable until every
     * replay has drained; the animation never reuses a live destination. */
    dotr_duel_card_draw_t reward;
    dotr_vram_read_t read;
    pvr_txr_surface_t bases[3];
    dotr_duel_card_binding_t bindings[3];
    bool loaded[3];
    bank_t banks[DOTR_MAP_BANKS], *pending, *scratch_frame;
    int fault;
    bool closing, effects_active;
} room_t;

static room_t *room;

static int event(void *user, int id) {
    return room->host.layers.event(&((bank_t *)user)->sink, id);
}

static int dialogue(void *user, const dotr_campaign_cinema_bar_t bars[2]) {
    bank_t *b = user;
    int rc = dotr_campaign_cinema_append_captured(bars, &b->ui);
    if(!rc) rc = room->host.layers.dialogue(&b->sink);
    if(rc) return rc;
    /* Keep the game's wait clock, speaker anchor and hidden pages. Center
     * the 22px Maple cell (20px glyph and inset) on the 16px prompt. */
    dotr_duel_window_icon_t prompt;
    rc = dotr_campaign_continue_capture(&prompt);
    if(rc || !prompt.width) return rc;
    return dotr_maple_glyph_append(b->panel.view.materials, DOTR_KEY_A,
        prompt.x-3, prompt.y-3, b->ui.packets, b->ui.capacity, &b->ui.bytes);
}

static int opponent(void *user, const dotr_map_opponent_t *actor) {
    return room->host.layers.opponent(&((bank_t *)user)->sink, actor);
}

static int reward(void *user, int side, int x, int rotation) {
    if(user != room->pending || room->reward.count) return -EBUSY;
    int rc = dotr_duel_capture_map_reward(side, x, rotation, &room->reward);
    return rc < 0 ? rc : 0;
}

static int finish_reward(dotr_field_packet_buffer_t *ui) {
    const dotr_duel_card_material_t *m = &room->reward.material;
    unsigned index;
    if(m->face == DOTR_CARD_BLANK && m->skin == 7) index = 0;
    else if(m->face == DOTR_CARD_BACK && (m->skin == 8 || m->skin == 9)) index = m->skin - 7;
    else return -EBADMSG;
    if(!room->loaded[index]) {
        pvr_txr_surface_t *surface = &room->bases[index];
        if(!surface->vram && pvr_txr_surface_alloc(surface, DOTR_FIELD_CARD_WIDTH, DOTR_FIELD_CARD_HEIGHT,
                PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -ENOMEM;
        int rc = dotr_duel_field_base_step(&room->read, surface, index ? index + 9 : 7);
        if(!rc) rc = dotr_duel_card_bind_reward(&room->bindings[index], surface);
        if(rc) return rc;
        room->loaded[index] = true;
    }
    int rc = dotr_duel_card_append(&room->reward, &room->bindings[index],
                                    ui->packets, ui->capacity, &ui->bytes);
    if(!rc) room->reward.count = 0;
    return rc;
}

static dotr_field_packet_buffer_t empty(dotr_practice_frame_buffer_t buf) {
    return (dotr_field_packet_buffer_t){buf.packets, buf.capacity, 0};
}

static int begin(bank_t *b) {
    const dotr_practice_frame_buffers_t *s = &room->host.scratch;
    b->map.scene.opaque = empty(s->lists[DOTR_WORLD_OPAQUE]);
    b->map.scene.ordered = empty(s->lists[DOTR_WORLD_ORDERED_FIELD]);
    b->map.scene.cutout = empty(s->lists[DOTR_WORLD_CUTOUT]);
    b->map.sorted = empty(s->lists[DOTR_WORLD_SORTED_WORLD]);
    b->ui = empty(s->lists[DOTR_WORLD_ORDERED_UI]);
    dotr_campaign_map_ui_t ui = {
        .event = event, .dialogue = dialogue, .opponent = opponent, .reward = reward
    };
    int rc = dotr_map_hud_capture(&room->hud, room->medium, &b->panel, &b->ui, &ui);
    if(rc) return rc;
    b->sink = (dotr_map_layer_sink_t){b - room->banks, &b->panel, &b->ui};
    b->layers = true;
    const dotr_field_packet_buffer_t coverage[] = {
        empty(s->actor_coverage[0]), empty(s->actor_coverage[1])
    };
    rc = dotr_campaign_map_capture(&b->map, room->medium, room->host.work,
                                      coverage, s->tint.packets, s->tint.capacity, &ui);
    if(rc) return rc;
    dotr_duel_modal_t popup;
    rc=dotr_map_popup_capture(&popup);
    return rc ? rc : dotr_duel_modal_append(b->panel.view.materials,&popup,NULL,&b->ui);
}

static bool accepts(int mode) {
    return mode == 11 && room && !room->closing;
}

/* A non-steady handoff (e.g. Save) can retain a replayable bank. Preserve
 * exactly its occupied spans before touching scratch, never recapture UI. */
static int snapshot(bank_t *b, const dotr_field_packet_buffer_t *fx) {
    size_t bytes = fx ? fx->bytes : 0;
    for(unsigned i=0; i<DOTR_WORLD_LIST_COUNT; ++i) bytes += b->spans[i].bytes;
    if(!bytes) return 0;
    uint8_t *next = aligned_alloc(32, bytes);
    if(!next) return -ENOMEM;
    b->snapshot = next;
    for(unsigned i=0; i<DOTR_WORLD_LIST_COUNT; ++i) {
        dotr_world_span_t *span = &b->spans[i];
        size_t suffix = fx && i==DOTR_WORLD_ORDERED_FIELD ? fx->bytes : 0;
        if(!span->bytes && !suffix) continue;
        dotr_replay_copy(next, span->packets, span->bytes);
        if(suffix) dotr_replay_copy(next+span->bytes, fx->packets, suffix);
        *span = (dotr_world_span_t){next, span->bytes+suffix};
        next += span->bytes;
    }
    return 0;
}

static int prepare(int mode) {
    if(!accepts(mode)) return -ENOTSUP;
    if(room->fault) return room->fault;
    if(room->medium != room->host.medium()) return -ESTALE;
    pvr_render_ticket_t previous;
    int rc = dotr_native_world_preceding_ticket(&previous);
    if(rc) return rc;
    bank_t *b = room->pending;
    if(!b) {
        rc = dotr_map_hud_poll(&room->hud, room->medium, room->host.verify);
        if(rc) return rc;
        unsigned i = 0;
        while(i < DOTR_MAP_BANKS && room->banks[i].held) ++i;
        if(i == DOTR_MAP_BANKS) return -EBUSY;
        if(room->scratch_frame) {
            int queued = dotr_native_world_submit_ahead(room->scratch_frame);
            if(queued < 0) return queued;
            if(!queued && (rc = snapshot(room->scratch_frame, NULL))) return rc;
            room->scratch_frame = NULL;
            if(queued && (rc = dotr_native_world_preceding_ticket(&previous))) return rc;
        }
        room->pending = b = &room->banks[i];
        rc = begin(b);
        /* A capture can have advanced motion or mutated the roster. */
        if(rc) return room->fault = rc == -EAGAIN ? -EBUSY : rc;
    }
    if(b->ready) return 0;
    const pvr_render_ticket_t *prior = previous.id ? &previous : NULL;
    if(!b->map.complete) rc = dotr_campaign_map_finish(&b->map, prior);
    if(!rc && room->reward.count) rc = finish_reward(&b->ui);
    if(!rc) rc = room->host.layers.finish(&b->sink, prior);
    if(rc && rc != -EAGAIN) room->fault = rc;
    b->ready = !rc;
    return rc;
}

static int capture(int mode, const void **out) {
    if(!accepts(mode) || !out) return -EINVAL;
    bank_t *b = room->pending;
    if(!b || !b->ready) return -EBUSY;
    if(room->medium != room->host.medium()) return -ESTALE;
    /* The actor and crop may have moved the internal boundaries since
     * begin(). Publish the final spans, not the original reservations. */
    const dotr_field_packet_buffer_t *src[DOTR_WORLD_LIST_COUNT] = {
        [DOTR_WORLD_OPAQUE] = &b->map.scene.opaque,
        [DOTR_WORLD_CUTOUT] = &b->map.scene.cutout,
        [DOTR_WORLD_ORDERED_FIELD] = &b->map.scene.ordered,
        [DOTR_WORLD_SORTED_WORLD] = &b->map.sorted,
        [DOTR_WORLD_ORDERED_UI] = &b->ui
    };
    const dotr_field_packet_buffer_t *fx=&b->map.effects;
    size_t bytes=fx->bytes;
    if(bytes>fx->capacity || bytes>MAP_PACKET_BYTES || (bytes&31u)) return -ENOSPC;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        if(src[i]->bytes > src[i]->capacity || src[i]->bytes > MAP_PACKET_BYTES - bytes)
            return -ENOSPC;
        if(((uintptr_t)src[i]->packets | src[i]->bytes) & 31u) return -EINVAL;
        bytes += src[i]->bytes;
    }
    for(unsigned i=0; i<DOTR_WORLD_LIST_COUNT; ++i)
        b->spans[i] = (dotr_world_span_t){src[i]->packets, src[i]->bytes};
    /* FX borrowed another list's unused tail. Append after the last
     * deferred crop, or pack the whole frame if that list is full. */
    const dotr_field_packet_buffer_t *ordered = &b->map.scene.ordered;
    if(fx->bytes <= ordered->capacity - ordered->bytes) {
        if(fx->bytes) dotr_replay_copy((uint8_t *)ordered->packets+ordered->bytes,
                                       fx->packets, fx->bytes);
        b->spans[DOTR_WORLD_ORDERED_FIELD].bytes += fx->bytes;
        room->scratch_frame = b;
    } else {
        int rc = snapshot(b, fx);
        if(rc) return rc;
    }
    b->held = true;
    room->pending = NULL;
    *out = b;
    return 0;
}

static int submit(const void *handle, const dotr_fade_color_t *fades, size_t count,
                  pvr_render_ticket_t *ticket) {
    bank_t *b = (bank_t *)handle;
    if(!room || !b || !b->held || room->medium != room->host.medium()) return -ESTALE;
    if(room->fault) return room->fault;
    int rc = dotr_campaign_map_activate(&b->map);
    const bool retained = dotr_native_world_palette_retained();
    if(!rc) rc = dotr_map_hud_activate(&b->panel, retained);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    /* A modal can invalidate the CLUT even on a frame without effects. */
    if(!retained) room->effects_active = false;
    if(!rc && b->map.effects.bytes && !room->effects_active) {
        rc = dotr_map_fx_activate();
        room->effects_active = !rc;
    }
#endif
    if(!rc) rc = room->host.layers.activate(b->sink.index);
    if(rc) return rc;
    if(b->map.scene.has_fog) {
        const uint8_t *fog = b->map.scene.fog_rgba;
        pvr_fog_vertex_color(fog[0]/255.f, fog[1]/255.f, fog[2]/255.f);
    }
    return dotr_native_world_submit_letterboxed(b->spans, fades, count, ticket);
}

static int retire(bank_t *b) {
    if(b->layers) {
        int rc = room->host.layers.retire(b->sink.index);
        if(rc) return rc;
        b->layers = false;
    }
    int rc = dotr_campaign_map_retire(&b->map);
    if(!rc) rc = dotr_map_hud_release(&b->panel);
    if(rc) return rc;
    if(room->scratch_frame == b) room->scratch_frame = NULL;
    free(b->snapshot);
    memset(b, 0, sizeof *b);
    return 0;
}

static void release(const void *handle) {
    bank_t *b = (bank_t *)handle;
    if(!b || !b->held) return;
    b->held = false;
    int rc = retire(b);
    if(rc) room->fault = rc == -EAGAIN ? -EBUSY : rc;
}

static int close_world(void) {
    if(!room) return 0;
    room->closing = true;
    int drain = dotr_ready_texture_drain(&room->read);
    if(drain) return drain;
    for(unsigned i = 0; i < DOTR_MAP_BANKS; ++i) {
        bank_t *b = &room->banks[i];
        if(b->held) return -EAGAIN;
        if(b == room->pending || b->snapshot || b->panel.owner || b->layers) {
            int rc = retire(b);
            if(rc) return rc;
            if(room->pending == b) room->pending = NULL;
        }
    }
    /* The layer owner provides the media listener and the route's active
     * flag. Retain both across delayed scene and HUD teardown. */
    int rc = dotr_campaign_map_close();
#ifdef DOTR_SCENE_BANKS
    if(!rc) dotr_menu_windows_offer(&room->hud.windows,room->host.medium());
#endif
    if(!rc) rc = dotr_map_hud_close(&room->hud);
    if(!rc) rc = room->host.layers.close();
    if(!rc) {
        for(unsigned i = 0; i < 3; ++i)
            if(room->bases[i].vram) pvr_txr_surface_release(&room->bases[i]);
        free(room);
        room = NULL;
    }
    return rc;
}

static const dotr_native_world_renderer_t renderer = {
    .accepts = accepts, .prepare = prepare, .capture = capture,
    .submit = submit, .release = release, .close = close_world,
    /* As in the opening and Practice, DISPLAYED is the last use of
     * the outgoing packet snapshot and its sampled assets. */
    .tile_major = true, .retire_on_flip = true, .vertex_buffer_bytes = MAP_TA_BYTES
};

int dotr_map_present_drain(uint32_t medium) {
    if(!room || room->closing || room->pending) return -EBUSY;
    if(room->fault) return room->fault;
    if(room->medium != medium || room->host.medium() != medium) return -ESTALE;
    int rc = dotr_native_world_drain(&renderer);
    return rc ? rc : room->fault;
}

static bool valid_scratch(const dotr_practice_frame_buffers_t *s) {
    const dotr_practice_frame_buffer_t ranges[] = {
        s->lists[DOTR_WORLD_OPAQUE], s->lists[DOTR_WORLD_SORTED_WORLD],
        s->lists[DOTR_WORLD_ORDERED_FIELD], s->lists[DOTR_WORLD_CUTOUT],
        s->lists[DOTR_WORLD_ORDERED_UI], s->actor_coverage[0], s->actor_coverage[1], s->tint
    };
    for(unsigned i = 0; i < sizeof ranges / sizeof *ranges; ++i) {
        uintptr_t start = (uintptr_t)ranges[i].packets;
        size_t n = ranges[i].capacity;
        if(!start || !n || ((start | n) & 31u) || n > UINTPTR_MAX-start) return false;
        if(i && i < 4 && start != (uintptr_t)ranges[i-1].packets + ranges[i-1].capacity)
            return false;
        for(unsigned j = 0; j < i; ++j) {
            uintptr_t other = (uintptr_t)ranges[j].packets;
            if(other < start+n && start < other+ranges[j].capacity) return false;
        }
    }
    return true;
}

int dotr_map_present_enter(const dotr_map_presenter_t *p) {
    if(room) return -EBUSY;
    if(!p || !p->medium || !p->work || !valid_scratch(&p->scratch))
        return -EINVAL;
    const dotr_map_layers_t *l = &p->layers;
    if(!l->event || !l->dialogue || !l->opponent ||
       !l->finish || !l->activate || !l->retire || !l->close) return -EINVAL;
    uint32_t medium = p->medium();
    if(!medium) return -ENODEV;
    int rc = dotr_native_world_switch(&renderer);
    if(rc) return rc;
    room = aligned_alloc(32, (sizeof *room + 31u) & ~31u);
    if(!room) return -ENOMEM;
    memset(room, 0, sizeof *room);
    room->host = *p;
    room->medium = medium;
    rc = dotr_campaign_map_arm(3, medium, p->verify);
#ifdef DOTR_SCENE_BANKS
    if(!rc) dotr_menu_windows_take(&room->hud.windows,medium);
#endif
    if(rc) {
        free(room);
        room = NULL;
    }
    return rc;
}
