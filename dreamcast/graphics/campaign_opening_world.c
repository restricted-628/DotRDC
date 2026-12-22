#include "campaign_opening_world.h"
#include "replay_copy.h"

#include "campaign_cinema_bars.h"
#include "campaign_choice_media.h"
#include "campaign_opening_effects.h"
#include "campaign_name_media.h"
#include "campaign_narration.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
#include "campaign_starter_media.h"
#endif
#include "duel_window_media.h"
#include "dreamcast/campaign_draw.h"
#include "dreamcast/campaign_effect_draw.h"
#include "dreamcast/campaign_opening_after.h"
#include "model_digest.h"

#include <dc/cdrom.h>
#include <errno.h>
#include <malloc.h>
#include <string.h>
#include <stdlib.h>
#ifdef DOTR_OPENING_PACKET_TRACE
#include <stdio.h>
#endif

enum {
    OPENING_BANKS = DOTR_FLIP_WORLD_BANKS,
    STONE_BANK = 0, FIRST_WINDOW_BANK = 1, RIBBON_BANK = 3,
    DIALOGUE_BANK = 63, NAME_BANK = 62, START_BANK = 61,
    OPAQUE_BYTES = 768 * 1024, CUTOUT_BYTES = 32,
    FIELD_BYTES = 192 * 1024, UI_BYTES = 64 * 1024,
    PACKET_BYTES = OPAQUE_BYTES + CUTOUT_BYTES + FIELD_BYTES + UI_BYTES,
    /* One vertex area spans every pass. The page beyond the packet caps
     * holds the fade geometry, TA list markers and background records. */
    VERTEX_BUFFER_BYTES = (PACKET_BYTES + 4095) & ~4095,
    MAX_FACE_PARTS = 64,
};
#include "campaign_opening_palettes.inc"

_Static_assert(OPENING_SPARK_FIRST >= 174 && OPENING_SPARK_FIRST + OPENING_SPARK_COUNT <= 256,
               "spark colors must follow the stone indices in bank zero");
_Static_assert(OPENING_RIBBON_FIRST == 0 && RIBBON_BANK * 256 + OPENING_RIBBON_COUNT <= DIALOGUE_BANK * 16,
               "ribbon must leave the shared dialogue font intact");

typedef struct {
    uint32_t medium, name, choice, dialogue, windows;
    dotr_campaign_opening_view_t assets;
    dotr_campaign_opening_frame_t base;
    dotr_campaign_opening_after_t after;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    dotr_campaign_starter_frame_t starter;
#endif
    dotr_campaign_face_part_t faces[MAX_FACE_PARTS];
    size_t face_count;
    const dotr_campaign_choice_materials_t *choices;
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT];
    unsigned effects;
    uint8_t *replay_packets;
    bool held;
} opening_frame_t;

typedef struct {
    dotr_campaign_stone_entry_t stone;
    dotr_stone_cache_t geometry;
    dotr_duel_window_media_t windows;
    dotr_campaign_window_materials_t window_materials;
    dotr_campaign_name_media_t name;
    dotr_campaign_dialogue_media_t dialogue;
    dotr_campaign_narration_t narration;
    dotr_campaign_choice_media_t choice;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    dotr_campaign_starter_media_t starter;
    dotr_campaign_narration_t departure_panels;
#endif
    dotr_practice_model_work_t work;
    void *model_scratch;
    uint8_t *packet_scratch;
    opening_frame_t frames[OPENING_BANKS];
    opening_frame_t *pending, *scratch_frame;
    unsigned preparation;
    uint32_t observed;
    int listener, failure;
    bool listener_live, narration_requested, narration_finished;
    bool sparks_active, ribbon_active;
    _Alignas(32) uint8_t staging[DOTR_MODEL_READ_BYTES];
} opening_world_t;
static opening_world_t world;

#ifdef DOTR_OPENING_PACKET_TRACE
static void trace_packets(const char *phase, size_t bytes) {
    static unsigned receipts;
    if(receipts++ >= 12)
        return;
    const struct mallinfo heap = mallinfo();
    printf("DotR opening packets: %s bytes=%u heap=%u used=%u free=%u\n", phase,
           (unsigned)bytes, (unsigned)heap.arena, (unsigned)heap.uordblks,
           (unsigned)heap.fordblks);
}
#endif

void dotr_campaign_opening_request_narration(void) {
    world.narration_requested = true;
}

static void media_changed(const cdrom_media_event_t *event, void *context) {
    opening_world_t *owner = context;
    __atomic_store_n(&owner->observed, event->current.sequence, __ATOMIC_RELEASE);
}

static uint32_t current_medium(void *context) {
    opening_world_t *owner = context;
    /* The listener initially reports zero before the first media change. */
    return __atomic_load_n(&owner->observed, __ATOMIC_ACQUIRE) + 1;
}

static int prepare_geometry(opening_world_t *owner, uint32_t medium);

/* The original phase-3 gate pumps these asset owners in series. Stone
 * staging has already retired before name media or dialogue borrows it. */
static int prepare_ui(void *context, uint32_t medium) {
    opening_world_t *owner = context;
    int status;
    for(;;) {
        switch(owner->preparation) {
        case 0: status = dotr_duel_window_media_begin(&owner->windows, medium, FIRST_WINDOW_BANK); break;
        case 1: status = dotr_duel_window_media_poll(&owner->windows, medium, dotr_model_sha256); break;
        case 2: status = dotr_campaign_name_media_begin(&owner->name, medium, NAME_BANK,
                                                       RIBBON_BANK, owner->staging); break;
        case 3: status = dotr_campaign_name_media_poll(&owner->name, medium, dotr_model_sha256); break;
        case 4: status = dotr_campaign_choice_media_begin(&owner->choice, 0x2742, medium,
                    DIALOGUE_BANK, START_BANK); break;
        case 5: status = dotr_campaign_choice_media_poll(&owner->choice, medium); break;
        case 6: status = dotr_campaign_dialogue_begin(&owner->dialogue, medium, &owner->choice.font,
                    owner->staging, sizeof(owner->staging), dotr_model_sha256); break;
        case 7: status = owner->narration_requested ?
                    dotr_campaign_narration_poll(&owner->narration, medium) : 0;
                break;
        case 8: status = prepare_geometry(owner, medium); break;
        default: return 0;
        }
        if(status)
            return status;
        ++owner->preparation;
    }
}

static int model_work(opening_world_t *owner, const dotr_campaign_stone_scene_view_t *view) {
    size_t vertices = 0, nodes = 0, joints = 0, materials = 0;
    for(unsigned i = 0; i < DOTR_CAMPAIGN_STONE_COUNT; ++i) {
        const dotr_practice_model_draw_t *model = view->models[i];
        if(!model || !model->asset)
            return -ENODATA;
        const size_t count = model->mesh.projected_count;
        const size_t material_count = model->asset->materials.bytes / sizeof(dotr_model_material_record_t);
        if(count > vertices) vertices = count;
        if(model->asset->node_count > nodes) nodes = model->asset->node_count;
        if(model->joint_count > joints) joints = model->joint_count;
        if(material_count > materials) materials = material_count;
    }
    size_t counts[] = {
        materials * sizeof(dotr_model_material_t),
        2 * nodes * sizeof(dotr_model_motion_tracks_t), nodes * sizeof(dotr_model_pose_t),
        joints * sizeof(dotr_model_point_joint_t), vertices * sizeof(dotr_model_vertex_t),
        vertices * sizeof(bool),
    };
    size_t offsets[sizeof(counts) / sizeof(counts[0])], bytes = 0;
    for(unsigned i = 0; i < sizeof(counts) / sizeof(counts[0]); ++i) {
        offsets[i] = bytes;
        bytes += (counts[i] + 31) & ~(size_t)31;
    }
    uint8_t *scratch = memalign(32, bytes);
    if(!scratch)
        return -ENOMEM;
    owner->work = (dotr_practice_model_work_t){
        .materials = (void *)(scratch + offsets[0]), .material_capacity = materials,
        .tracks = (void *)(scratch + offsets[1]), .track_capacity = 2 * nodes,
        .project = {
            .pose = (void *)(scratch + offsets[2]), .pose_capacity = nodes,
            .joint_storage = scratch + offsets[3], .joint_bytes = counts[3],
            .vertices = (void *)(scratch + offsets[4]), .accepted = (void *)(scratch + offsets[5]),
            .vertex_capacity = vertices,
        },
    };
    owner->model_scratch = scratch;
    return 0;
}

/* Reserve the full draw workspace before narration starts. Take a short
 * scene lease for sizing only; frame leases still belong to the display. */
static int prepare_geometry(opening_world_t *owner, uint32_t medium) {
    dotr_campaign_opening_view_t assets;
    int status = dotr_campaign_stone_entry_acquire(&owner->stone, medium, &assets);
    if(status)
        return status;
    uint8_t *packets = memalign(32, PACKET_BYTES);
    status = packets ? model_work(owner, &assets.stone) : -ENOMEM;
    const int released = dotr_campaign_stone_entry_release(&owner->stone, assets.stone.lease);
    if(status || released) {
        free(packets);
        free(owner->model_scratch);
        owner->model_scratch = NULL;
        owner->work = (dotr_practice_model_work_t){0};
        return status ? status : released;
    }
    owner->packet_scratch = packets;
#ifdef DOTR_OPENING_PACKET_TRACE
    trace_packets("preloaded", PACKET_BYTES);
#endif
    return 0;
}

static bool accepts(int mode) {
    return mode == 11 && world.stone.requested && !world.stone.closing;
}

static int face_ready(void *context, unsigned resource) {
    const dotr_campaign_opening_view_t *assets = context;
    return resource >= 1 && resource <= 2 && assets->faces[resource-1].resource == resource ? 0 : -ENOTSUP;
}

/* Only the newest frame uses the full capture workspace. Before its next
 * write, move any still-replayable frame to an exact, 32-byte-aligned
 * snapshot. The display owner keeps that frame (and its media loans) until
 * it releases the bank; neither scene ticks nor display tickets are changed. */
static int preserve_scratch_frame(void) {
    opening_frame_t *frame = world.scratch_frame;
    if(!frame)
        return 0;
    size_t bytes = 0;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        const dotr_world_span_t *span = &frame->spans[i];
        if(!span->bytes)
            continue;
        const uintptr_t offset = (uintptr_t)span->packets - (uintptr_t)world.packet_scratch;
        if(((offset | span->bytes) & 31u) || offset > PACKET_BYTES ||
           span->bytes > PACKET_BYTES - offset || span->bytes > PACKET_BYTES - bytes)
            return -EPROTO;
        bytes += span->bytes;
    }
    uint8_t *snapshot = bytes ? memalign(32, bytes) : NULL;
#ifdef DOTR_OPENING_PACKET_TRACE
    trace_packets(bytes && !snapshot ? "replay refused" : "replay", bytes);
#endif
    if(bytes && !snapshot)
        return -ENOMEM;
    uint8_t *dest = snapshot;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        dotr_world_span_t *span = &frame->spans[i];
        if(!span->bytes) {
            span->packets = NULL;
            continue;
        }
        dotr_replay_copy(dest, span->packets, span->bytes);
        span->packets = dest;
        dest += span->bytes;
    }
    frame->replay_packets = snapshot;
    world.scratch_frame = NULL;
    return 0;
}

static void release(const void *handle) {
    opening_frame_t *frame = (opening_frame_t *)handle;
    if(frame->choice) (void)dotr_campaign_choice_media_release(&world.choice, frame->choice);
    if(frame->name) (void)dotr_campaign_name_media_release(&world.name, frame->name);
    if(frame->dialogue) (void)dotr_campaign_dialogue_release(&world.dialogue, frame->dialogue);
    if(frame->windows) (void)dotr_duel_windows_release(&world.windows.assets, frame->windows);
    if(frame->assets.stone.lease) (void)dotr_campaign_stone_entry_release(&world.stone, frame->assets.stone.lease);
    if(world.scratch_frame == frame)
        world.scratch_frame = NULL;
    free(frame->replay_packets);
    frame->replay_packets = NULL;
    frame->held = false;
}

static int first_capture(opening_frame_t *frame) {
    int status = dotr_campaign_effects_check();
    if(status < 0)
        return status;
    opening_frame_t *previous = world.scratch_frame;
    /* The held narration curtain covers the game viewport before
     * the effect and UI passes. The final pass masks the borders and
     * draws any screen fade. Capture the 2D layers to keep their clocks. */
    const bool draw_models = !dotr_fade_covers_screen() && !dotr_campaign_opening_cloud_holds();
    /* The same synchronous span consumption applies to dialogue, name and
     * narration. The display verifies bank identity and holds all texture
     * and palette loans until the committed flip, even across media retries. */
    int queued = previous ? dotr_native_world_submit_ahead(previous) : 0;
    if(queued < 0)
        return queued;
    if(!queued) {
        status = preserve_scratch_frame();
        if(status < 0)
            return status;
    }
    const size_t opaque_bytes = draw_models ? OPAQUE_BYTES : 0;
    const size_t cutout_bytes = draw_models ? CUTOUT_BYTES : 0;
    if(!world.packet_scratch)
        return -EPROTO;
    uint8_t *packets = world.packet_scratch;
    *frame = (opening_frame_t){
        .medium = current_medium(&world), .held = true,
        .base = {
            .opaque = {packets, opaque_bytes, 0},
            .cutout = {packets + opaque_bytes, cutout_bytes, 0},
            .ordered = {packets + opaque_bytes + cutout_bytes, FIELD_BYTES, 0},
        },
    };
    world.scratch_frame = frame;
    status = dotr_campaign_stone_entry_acquire(&world.stone, frame->medium, &frame->assets);
    if(status || !previous || !draw_models || previous->medium != frame->medium ||
       previous->assets.stone.models != frame->assets.stone.models)
        world.geometry.valid = 0;
    if(status == 0) status = dotr_campaign_opening_capture(&frame->base, frame->assets.stone.models,
                                                           &world.work, draw_models, &world.geometry);
    if(status == 0) status = dotr_campaign_opening_effects(&frame->assets,
        frame->base.gs_origin_x, frame->base.gs_origin_y, &frame->base.ordered, &frame->effects);
    if(status == 0) status = dotr_game_opening_after(&frame->after);
    if(status == 0 && frame->after.narration.finished)
        world.narration_finished = true;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    if(status == 0 && frame->after.active) {
        status = dotr_campaign_starter_capture(&frame->starter);
        if(status == -ENOTSUP)
            status = 0;
    }
#endif
    if(status == 0 && frame->after.draw_faces)
        status = dotr_campaign_face_capture(frame->faces, MAX_FACE_PARTS, &frame->face_count,
                                            face_ready, &frame->assets);
    return status;
}

static bool uses_windows(const dotr_campaign_opening_after_t *after) {
    return after->name.visible || after->choice.visible ||
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
           after->starter_stats.visible ||
#endif
           after->continue_icon.width ||
           after->speakers[0].visible || after->speakers[1].visible;
}

static bool uses_start(const dotr_campaign_opening_after_t *after) {
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    if(after->starter_stats.visible)
        return true;
#endif
    return after->choice.visible || after->name.visible;
}

static int finish_capture(opening_frame_t *frame) {
    const dotr_campaign_opening_after_t *after = &frame->after;
    if(frame->medium != current_medium(&world))
        return -ESTALE;
    if((frame->effects & DOTR_OPENING_SAMPLES_RIBBON) &&
       (after->name.visible || uses_start(after)))
        return -ENOTSUP;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    /* Retry only the held snapshot. Do not tick the dialogue or camera
       again while the first visible picture is still arriving. */
    if(after->choice.event == 0x276a) {
        int ready = dotr_campaign_allegiance_prepare(&world.starter, frame->medium, DIALOGUE_BANK);
        if(ready) return ready;
    }
    if(after->draw_portraits && after->portrait_zoom) {
        int ready = dotr_campaign_departure_panels_poll(&world.departure_panels, frame->medium,
                                                        after->portrait_zoom < 0);
        if(ready < 0)
            return ready;
    }
#endif
    int status = dotr_campaign_dialogue_acquire(&world.dialogue, frame->medium, &after->dialogue, &frame->dialogue);
    if(status < 0)
        return status;
    if(uses_windows(after)) {
        dotr_duel_window_view_t view;
        status = dotr_duel_window_media_acquire(&world.windows, frame->medium, &view);
        if(status < 0)
            return status;
        frame->windows = view.generation;
        if(!world.window_materials.icons.images[0].cmd) {
            status = dotr_campaign_window_bind(&world.window_materials, &view);
            if(status < 0)
                return status;
        }
    }
    uint8_t *packets = (uint8_t *)frame->base.ordered.packets + frame->base.ordered.capacity;
    dotr_field_packet_buffer_t ui = {packets, UI_BYTES, 0};
    if(uses_start(after) || after->continue_icon.width || after->speakers[0].visible || after->speakers[1].visible) {
        status = dotr_campaign_choice_media_acquire(&world.choice, frame->medium, &frame->choices, &frame->choice);
        if(status < 0) return status;
    }
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    status = dotr_campaign_departure_panels_append(&world.departure_panels, frame->medium, after, &ui);
#endif
    if(status == 0 && after->name.visible) {
        status = dotr_campaign_name_media_acquire(&world.name, frame->medium, &frame->name);
        if(status == 0) {
            dotr_campaign_window_materials_t panel = world.window_materials;
            panel.buttons = &frame->choices->buttons;
            panel.start = &frame->choices->start;
            status = dotr_campaign_name_append(&panel, &world.name.font_header,
                                                &world.name.tile_header, &after->name, &ui);
        }
    }
    if(status == 0 && after->choice.visible) {
        const dotr_campaign_choice_materials_t *choices = frame->choices;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
        dotr_campaign_choice_materials_t allegiance;
        if(after->choice.event == 0x276a) {
            status = dotr_campaign_allegiance_materials(&world.starter, choices, &allegiance);
            choices = &allegiance;
        }
#endif
        if(status == 0)
            status = dotr_campaign_choice_append(&world.window_materials, choices, &after->choice, &ui);
    }
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    if(status == 0 && after->starter_stats.visible) {
        dotr_campaign_starter_stats_materials_t stats;
        status = dotr_campaign_starter_stats_materials(&world.starter, frame->choices, &after->starter_stats, &stats);
        if(status == 0)
            status = dotr_campaign_starter_stats_append(&world.window_materials, &stats, &after->starter_stats, &ui);
    }
#endif
    if(status == 0)
        status = dotr_campaign_narration_append(&world.narration, frame->medium, &after->narration, &ui);
    if(status == 0)
        status = dotr_campaign_cinema_append_captured(after->bars, &ui);
    if(status == 0 && frame->dialogue)
        status = dotr_campaign_dialogue_append(&world.dialogue, frame->dialogue, &after->dialogue, &ui);
    /* Face animation is captured last, but the ordered UI has no depth
     * writes. Paint both portraits below their transparent frame interiors,
     * gold edges and emblems, without advancing ShFace a second time. */
    if(status == 0 && frame->face_count)
        status = dotr_campaign_face_append(frame->faces, frame->face_count, frame->assets.faces, &ui);
    if(status == 0 && (after->speakers[0].visible || after->speakers[1].visible))
        status = dotr_campaign_speaker_append(&world.window_materials, world.choice.speakers, after->speakers, &ui);
    if(status == 0 && after->continue_icon.width)
        status = dotr_campaign_prompt_append(frame->choices, &after->continue_icon, &ui);
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    if(status == 0 && frame->starter.count)
        status = dotr_campaign_starter_append(&frame->starter, world.starter.bindings, &ui);
#endif
    if(status < 0)
        return status;
    frame->spans[DOTR_WORLD_OPAQUE] = (dotr_world_span_t){frame->base.opaque.packets, frame->base.opaque.bytes};
    frame->spans[DOTR_WORLD_CUTOUT] = (dotr_world_span_t){frame->base.cutout.packets, frame->base.cutout.bytes};
    frame->spans[DOTR_WORLD_ORDERED_FIELD] = (dotr_world_span_t){frame->base.ordered.packets, frame->base.ordered.bytes};
    frame->spans[DOTR_WORLD_ORDERED_UI] = (dotr_world_span_t){ui.packets, ui.bytes};
    return 0;
}

static int retire_narration(void) {
    if(!world.narration.medium || !world.narration_finished)
        return 0;
    for(unsigned i = 0; i < OPENING_BANKS; ++i)
        if(world.frames[i].held && world.frames[i].after.narration.visible)
            return 0;
    return dotr_campaign_narration_close(&world.narration);
}

static int prepare(int mode) {
    if(world.failure)
        return world.failure;
    if(!accepts(mode))
        return -ENOTSUP;
    const int retired = retire_narration();
    if(retired < 0)
        return retired;
    if(!world.pending) {
        opening_frame_t *frame = NULL;
        for(unsigned i = 0; i < OPENING_BANKS; ++i)
            if(!world.frames[i].held) {
                frame = &world.frames[i];
                break;
            }
        if(!frame)
            return -EBUSY;
        int status;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
        dotr_campaign_starter_offer_t offer;
        status = dotr_campaign_starter_offer(&offer);
        if(status == 0)
            status = dotr_campaign_starter_media_prepare(&world.starter, &offer, current_medium(&world),
                                                         world.staging, sizeof(world.staging), DIALOGUE_BANK, dotr_model_sha256);
        else if(status == -ENOTSUP)
            status = 0;
        if(status < 0)
            return status == -EAGAIN ? status : (world.failure = status);
#endif
        status = first_capture(frame);
        if(status < 0) {
            if(frame->held) release(frame);
            return world.failure = status == -EAGAIN ? -EPROTO : status;
        }
        world.pending = frame;
    }
    int status = finish_capture(world.pending);
    if(status < 0 && status != -EAGAIN) {
        release(world.pending);
        world.pending = NULL;
        world.failure = status;
    }
    return status;
}

static int capture(int mode, const void **frame) {
    if(!frame || !accepts(mode) || !world.pending)
        return -EINVAL;
    *frame = world.pending;
    world.pending = NULL;
    return 0;
}

static int activate_palettes(const opening_frame_t *frame) {
    const bool retained = dotr_native_world_palette_retained();
    if(!retained) {
        world.sparks_active = world.ribbon_active = false;
        world.windows.assets.active = world.name.active = false;
        world.choice.start_active = world.choice.font.active = false;
    }
    int status = dotr_campaign_stone_scene_activate(&world.stone.scene,
        frame->assets.stone.lease, retained);
    if(status < 0)
        return status;
    if((frame->effects & DOTR_OPENING_SAMPLES_SPARKS) && !world.sparks_active) {
        if(pvr_set_pal_entries(OPENING_SPARK_FIRST, frame->assets.sparks->palette + OPENING_SPARK_FIRST,
                               OPENING_SPARK_COUNT) < 0)
            return -EIO;
        world.sparks_active = true;
    }
    /* Ribbon, name tiles and Start overlap. Only an actual sampling
     * frame displaces the previous colors, including during bank replay. */
    if((frame->effects & DOTR_OPENING_SAMPLES_RIBBON) && !world.ribbon_active) {
        world.name.active = false;
        world.choice.start_active = false;
        if(pvr_set_pal_entries(RIBBON_BANK * 256, frame->assets.ribbon->palette,
                               OPENING_RIBBON_COUNT) < 0)
            return -EIO;
        world.ribbon_active = true;
    }
    if(frame->windows)
        status = dotr_duel_windows_activate(&world.windows.assets, frame->windows);
    if(frame->name || (frame->choice && uses_start(&frame->after)))
        world.ribbon_active = false;
    if(status == 0 && frame->name)
        status = dotr_campaign_name_media_activate(&world.name, frame->name);
    if(status == 0 && frame->choice)
        status = dotr_campaign_choice_media_activate(&world.choice, frame->choice, uses_start(&frame->after));
    if(status == 0 && frame->dialogue)
        status = dotr_campaign_dialogue_activate(&world.dialogue, frame->dialogue);
    return status;
}

static int submit(const void *handle, const dotr_fade_color_t *fades, size_t fade_count,
                  pvr_render_ticket_t *ticket) {
    const opening_frame_t *frame = handle;
    if(!frame || !frame->held || frame->medium != current_medium(&world))
        return -ESTALE;
    int status = activate_palettes(frame);
    if(status < 0)
        return status;
    if(frame->base.has_fog)
        pvr_fog_vertex_color(frame->base.fog_rgba[0] / 255.0f,
                             frame->base.fog_rgba[1] / 255.0f, frame->base.fog_rgba[2] / 255.0f);
    return dotr_native_world_submit_letterboxed(frame->spans, fades, fade_count, ticket);
}

static int close_world(void) {
    if(world.pending) {
        release(world.pending);
        world.pending = NULL;
    }
    for(unsigned i = 0; i < OPENING_BANKS; ++i)
        if(world.frames[i].held)
            return -EAGAIN;
    int status = 0;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    status = dotr_campaign_starter_media_close(&world.starter);
    if(status == 0) status = dotr_campaign_narration_close(&world.departure_panels);
#endif
    if(status == 0) status = dotr_campaign_narration_close(&world.narration);
    if(status == 0) status = dotr_campaign_dialogue_close(&world.dialogue);
    if(status == 0 && world.choice.medium) status = dotr_campaign_choice_media_close(&world.choice);
    if(status == 0 && world.name.medium) status = dotr_campaign_name_media_close(&world.name);
    if(status == 0 && world.windows.medium) status = dotr_duel_window_media_close(&world.windows);
    if(status == 0 && world.stone.requested) status = dotr_campaign_stone_entry_close(&world.stone);
    if(status < 0)
        return status;
    if(world.listener_live && cdrom_media_event_handler_remove(world.listener) < 0)
        return errno ? -errno : -EIO;
    free(world.packet_scratch);
    free(world.model_scratch);
    memset(&world, 0, sizeof(world));
    (void)dotr_campaign_opening_mode_install(NULL);
    return 0;
}

static int install(bool returning) {
    static const dotr_native_world_renderer_t renderer = {
        .accepts = accepts, .prepare = prepare, .capture = capture,
        .submit = submit, .release = release, .close = close_world, .tile_major = true,
        .retire_on_flip = true, .vertex_buffer_bytes = VERTEX_BUFFER_BYTES,
        .reopen = dotr_campaign_opening_world_install,
    };
    static const dotr_campaign_stone_mode_t opening = {
        .entry = &world.stone, .medium = current_medium, .context = &world,
        .scratch = world.staging, .capacity = sizeof(world.staging),
        .palette = STONE_BANK, .spark_palette = STONE_BANK, .ribbon_palette = RIBBON_BANK,
        .verify = dotr_model_sha256, .prepare_ui = prepare_ui,
    };
    if(!world.listener_live) {
        const int status = dotr_campaign_opening_mode_install(&opening);
        if(status < 0)
            return status;
        world.listener = cdrom_media_event_handler_add(media_changed, &world);
        if(world.listener < 0) {
            const int error = errno ? -errno : -EIO;
            (void)dotr_campaign_opening_mode_install(NULL);
            return error;
        }
        world.listener_live = true;
    }
    const int status = returning ? dotr_native_world_switch(&renderer) :
        (dotr_native_world_install(&renderer) < 0 ? (errno ? -errno : -EIO) : 0);
    if(status == 0 || (returning && status == -EAGAIN))
        return status;
    if(cdrom_media_event_handler_remove(world.listener) < 0)
        return errno ? -errno : -EIO;
    world.listener_live = false;
    (void)dotr_campaign_opening_mode_install(NULL);
    return status;
}

int dotr_campaign_opening_world_install(void) {
    return install(false);
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
int dotr_campaign_opening_world_resume(void) {
    return install(true);
}
#endif
