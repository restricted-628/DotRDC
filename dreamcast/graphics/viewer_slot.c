#include "viewer_slot.h"
#include "ready_texture_read.h"
#include "dreamcast/viewer_scene.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

extern int SzModel_IsModelDisp(int slot);
extern int SzModel_IsModelLoading(int slot);
extern int16_t SzModel_GetModelNo(int slot);

enum { EMPTY, LOADING, READY, FAILED, CLOSING };
enum { SURFACE_WIDTH = 256, SURFACE_HEIGHT = 128, SURFACE_BYTES = SURFACE_WIDTH * SURFACE_HEIGHT * 2 };

static int fail(dotr_viewer_slot_t *slot, int status) {
    slot->failure = status;
    slot->phase = FAILED;
    return status;
}

int dotr_viewer_slot_begin(dotr_viewer_slot_t *slot, unsigned xax, unsigned physical_id,
                           uint32_t medium, dotr_model_verify_t verify) {
    if(!slot || !verify || !medium)
        return -EINVAL;
    if(physical_id != 0 || !dotr_monster_viewer_member_bytes(physical_id, DOTR_MONSTER_VIEWER_VERTEX))
        return -ENOENT;
    if(slot->phase == READY && slot->assets.medium == medium &&
       slot->assets.physical_id == physical_id && slot->assets.xax == xax)
        return DOTR_VIEWER_WARM;
    if(slot->phase != EMPTY)
        return -EBUSY;
    slot->assets = (dotr_viewer_assets_t){.xax = xax, .physical_id = physical_id, .medium = medium};
    slot->verify = verify;
    slot->phase = LOADING;
    return 0;
}

static int begin_member(dotr_viewer_slot_t *slot) {
    size_t bytes = dotr_monster_viewer_member_bytes(slot->assets.physical_id, slot->member);
    if(!bytes || bytes > SIZE_MAX - 31u)
        return -EINVAL;
    slot->destination = aligned_alloc(32, (bytes + 31u) & ~(size_t)31u);
    if(!slot->destination)
        return -ENOMEM;
    return dotr_monster_viewer_begin(&slot->reader, slot->assets.physical_id, slot->member,
                                     slot->destination, bytes, slot->verify, &slot->read_generation);
}

static int poll_surface(dotr_viewer_slot_t *slot) {
    uint32_t bytes;
    const dotr_model_extent_t *extent = dotr_monster_viewer_surface(
        slot->assets.physical_id, slot->member, &bytes);
    if(!extent || extent->logical_bytes != SURFACE_BYTES || extent->stored_bytes != SURFACE_BYTES)
        return -EBADMSG;
    pvr_txr_surface_t *out = &slot->assets.surface[slot->member - DOTR_VIEWER_CPU_MEMBERS];
    if(!out->vram && pvr_txr_surface_alloc(out, SURFACE_WIDTH, SURFACE_HEIGHT,
                    PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    return dotr_ready_texture_step(&slot->direct, "/cd/DATA/MONSTER.AFS", bytes, extent, out, 0);
}

/* This sealed MOT0 uses position and rotation only. The cooker writes
 * count plus 16-byte keys per channel. Keep the keys in the verified span. */
static int prepare_idle(dotr_viewer_assets_t *assets) {
    _Static_assert(sizeof(dotr_model_pose_node_t) == 44, "Compact skeleton ABI");
    const dotr_viewer_cpu_span_t *skeleton = &assets->cpu[DOTR_MONSTER_VIEWER_SKELETON];
    const dotr_viewer_cpu_span_t *motion = &assets->cpu[DOTR_MONSTER_VIEWER_MOT0];
    const size_t count = skeleton->bytes / sizeof(dotr_model_pose_node_t);
    if(!count || skeleton->bytes % sizeof(dotr_model_pose_node_t) ||
       count > SIZE_MAX / sizeof(dotr_model_motion_tracks_t))
        return -EBADMSG;
    dotr_model_motion_tracks_t *tracks = malloc(count * sizeof(*tracks));
    if(!tracks)
        return -ENOMEM;

    const uint8_t *cursor = motion->data;
    size_t remaining = motion->bytes;
    for(size_t i = 0; i < count; ++i) {
        tracks[i].scale = (dotr_model_motion_track_t){0};
        dotr_model_motion_track_t *channels[] = {&tracks[i].position, &tracks[i].rotation};
        for(size_t channel = 0; channel < sizeof(channels)/sizeof(*channels); ++channel) {
            uint32_t keys;
            if(remaining < sizeof(keys))
                goto invalid;
            memcpy(&keys, cursor, sizeof(keys));
            cursor += sizeof(keys);
            remaining -= sizeof(keys);
            if(keys > remaining / 16u)
                goto invalid;
            *channels[channel] = (dotr_model_motion_track_t){.count = keys, .keys = keys ? cursor : NULL};
            const size_t key_bytes = (size_t)keys * 16u;
            cursor += key_bytes;
            remaining -= key_bytes;
        }
    }
    if(remaining)
        goto invalid;
    assets->skeleton = skeleton->data;
    assets->idle_tracks = tracks;
    assets->node_count = count;
    return 0;

invalid:
    free(tracks);
    return -EBADMSG;
}

/* viewer-bounds-v1 is a factor followed by the source-order float4 spheres.
 * The archive digest binds the rows to the selected Compact skeleton. */
static int prepare_bounds(dotr_viewer_assets_t *assets) {
    _Static_assert(sizeof(dotr_model_node_sphere_t) == 16, "viewer bounds ABI");
    const dotr_viewer_cpu_span_t *bounds = &assets->cpu[DOTR_MONSTER_VIEWER_BOUNDS];
    if(bounds->bytes < sizeof(float) || bounds->bytes - sizeof(float) !=
       assets->node_count * sizeof(dotr_model_node_sphere_t))
        return -EBADMSG;
    float factor;
    memcpy(&factor, bounds->data, sizeof(factor));
    if(!isfinite(factor) || factor <= 0.0f)
        return -EBADMSG;
    assets->translation_factor = factor;
    assets->node_bounds = (const void *)((const uint8_t *)bounds->data + sizeof(factor));
    return 0;
}

static int release_reader(dotr_viewer_slot_t *slot) {
    int status = dotr_model_release(&slot->reader, slot->read_generation);
    if(status == 0) {
        slot->reader_leased = false;
        slot->read_generation = 0;
    }
    return status;
}

static dotr_practice_span_t span(const dotr_viewer_assets_t *assets, unsigned member) {
    return (dotr_practice_span_t){assets->cpu[member].data, assets->cpu[member].bytes};
}

/* The archive orders skeleton/skin differently from the retained actor
 * view. Map by member identity, never by a model-file byte offset. */
static int bind_mesh(dotr_viewer_slot_t *slot) {
    dotr_viewer_assets_t *assets = &slot->assets;
    const unsigned frames = dotr_monster_viewer_idle_frames(assets->physical_id);
    if(!frames || assets->node_count > UINT16_MAX)
        return -EBADMSG;
    const dotr_practice_actor_plan_t plan = {
        .slot = 29, .kind = 4, .node_count = assets->node_count,
        .surface_count = DOTR_VIEWER_SURFACES,
    };
    dotr_practice_actor_view_t view = {
        .slot = plan.slot, .plan = &plan,
        .body = {
            [DOTR_ACTOR_VERTEX] = span(assets, DOTR_MONSTER_VIEWER_VERTEX),
            [DOTR_ACTOR_POLYGON] = span(assets, DOTR_MONSTER_VIEWER_POLYGON),
            [DOTR_ACTOR_SKELETON] = span(assets, DOTR_MONSTER_VIEWER_SKELETON),
            [DOTR_ACTOR_SKIN] = span(assets, DOTR_MONSTER_VIEWER_SKIN),
            [DOTR_ACTOR_MATERIAL] = span(assets, DOTR_MONSTER_VIEWER_MATERIAL),
            [DOTR_ACTOR_BOUNDS] = span(assets, DOTR_MONSTER_VIEWER_BOUNDS),
        },
        .motion[0] = {span(assets, DOTR_MONSTER_VIEWER_MOT0), 2, frames},
    };
    for(unsigned i = 0; i < DOTR_VIEWER_SURFACES; ++i)
        slot->bindings[i] = (pvr_chunk_texture_binding_t){.identifier=i, .surface=&assets->surface[i]};
    const pvr_chunk_texture_table_t table = {slot->bindings, DOTR_VIEWER_SURFACES};
    if(pvr_chunk_texture_table_open(&table, &view.textures) < 0)
        return errno ? -errno : -EBADMSG;
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_OP_POLY);
    base.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type = PVR_FOG_VERTEX;
    base.gen.specular = true;
    base.txr.env = PVR_TXRENV_MODULATE;
    int status = dotr_practice_actor_mesh_open(&slot->mesh, &view, &base);
    if(status < 0)
        return status;
    assets->draw = dotr_practice_actor_mesh_draw(slot->mesh);
    for(unsigned i = DOTR_MONSTER_VIEWER_VERTEX; i <= DOTR_MONSTER_VIEWER_POLYGON; ++i) {
        free((void *)assets->cpu[i].data);
        assets->cpu[i] = (dotr_viewer_cpu_span_t){0};
    }
    return 0;
}

static int poll_cpu(dotr_viewer_slot_t *slot) {
    if(!slot->read_generation) {
        int status = begin_member(slot);
        if(status < 0)
            return status == -EAGAIN ? -EBUSY : status;
    }
    int status = dotr_model_poll(&slot->reader, slot->read_generation);
    if(status < 0)
        return status;

    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&slot->reader, slot->read_generation, &data, &bytes);
    if(status < 0)
        return status;
    slot->reader_leased = true;
    status = release_reader(slot);
    if(status < 0)
        return status;
    slot->assets.cpu[slot->member] = (dotr_viewer_cpu_span_t){data, bytes};
    slot->destination = NULL;

    if(slot->member == DOTR_MONSTER_VIEWER_MOT0)
        return prepare_idle(&slot->assets);
    if(slot->member == DOTR_MONSTER_VIEWER_BOUNDS)
        return prepare_bounds(&slot->assets);
    return 0;
}

int dotr_viewer_slot_poll(dotr_viewer_slot_t *slot, uint32_t medium) {
    if(!slot)
        return -EINVAL;
    if(slot->phase == FAILED)
        return slot->failure;
    if(slot->phase != LOADING && slot->phase != READY)
        return -ENOENT;
    if(slot->assets.medium != medium)
        return fail(slot, -ESTALE);
    if(slot->phase == READY)
        return 0;

    int status = slot->member < DOTR_VIEWER_CPU_MEMBERS ? poll_cpu(slot) : poll_surface(slot);
    if(status < 0)
        return status == -EAGAIN ? status : fail(slot, status);
    if(++slot->member < DOTR_MONSTER_VIEWER_MEMBER_COUNT)
        return -EAGAIN;
    status = bind_mesh(slot);
    if(status < 0)
        return fail(slot, status);
    slot->phase = READY;
    return 0;
}

int dotr_viewer_slot_acquire(dotr_viewer_slot_t *slot, uint32_t medium,
                             const dotr_viewer_assets_t **assets, uint32_t *lease) {
    if(!slot || !assets || !lease)
        return -EINVAL;
    if(slot->phase == FAILED)
        return slot->failure;
    if(slot->phase == EMPTY || slot->phase == CLOSING)
        return -ENOENT;
    if(slot->assets.medium != medium)
        return -ESTALE;
    if(slot->phase != READY)
        return -EAGAIN;
    if(slot->next_lease == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < DOTR_VIEWER_LEASES; ++i) {
        if(!slot->leases[i]) {
            slot->leases[i] = ++slot->next_lease;
            *lease = slot->leases[i];
            *assets = &slot->assets;
            return 0;
        }
    }
    return -ENOSPC;
}

int dotr_viewer_slot_release(dotr_viewer_slot_t *slot, uint32_t lease) {
    if(!slot || !lease)
        return -EINVAL;
    for(unsigned i = 0; i < DOTR_VIEWER_LEASES; ++i) {
        if(slot->leases[i] == lease) {
            slot->leases[i] = 0;
            return 0;
        }
    }
    return -ESTALE;
}

static int drain_reader(dotr_viewer_slot_t *slot) {
    if(slot->reader_leased)
        return release_reader(slot);
    if(!slot->read_generation)
        return 0;
    if(!slot->cancel_requested) {
        int status = dotr_model_cancel(&slot->reader, slot->read_generation);
        if(status < 0 && status != -EALREADY)
            return status;
        slot->cancel_requested = true;
    }
    int status = dotr_model_discard(&slot->reader, slot->read_generation);
    if(status == -EBUSY)
        return -EAGAIN;
    if(status == 0)
        slot->read_generation = 0;
    return status;
}

int dotr_viewer_slot_close(dotr_viewer_slot_t *slot) {
    if(!slot)
        return -EINVAL;
    if(slot->phase == EMPTY)
        return 0;
    slot->phase = CLOSING;
    int status = dotr_ready_texture_drain(&slot->direct);
    if(!status)
        status = drain_reader(slot);
    if(status < 0)
        return status;
    for(unsigned i = 0; i < DOTR_VIEWER_LEASES; ++i)
        if(slot->leases[i])
            return -EAGAIN;
    dotr_practice_actor_mesh_close(slot->mesh);
    slot->mesh = NULL;
    free(slot->destination);
    free((void *)slot->assets.idle_tracks);
    slot->destination = NULL;
    for(unsigned i = 0; i < DOTR_VIEWER_CPU_MEMBERS; ++i)
        free((void *)slot->assets.cpu[i].data);
    for(unsigned i = 0; i < DOTR_VIEWER_SURFACES; ++i)
        if(slot->assets.surface[i].vram)
            pvr_txr_surface_release(&slot->assets.surface[i]);
    slot->assets = (dotr_viewer_assets_t){0};
    slot->member = 0;
    slot->failure = 0;
    slot->verify = NULL;
    slot->cancel_requested = false;
    slot->phase = EMPTY;
    return 0;
}

typedef struct {
    dotr_viewer_frame_t frame;
    const dotr_practice_model_draw_t *const *room;
    const dotr_practice_model_draw_t *monster;
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    dotr_practice_model_state_t state;
    unsigned fades;
} viewer_capture_t;

static int record_model(void *context, unsigned id, const float pos[4], const int rot[4]) {
    viewer_capture_t *capture = context;
    if(id != 29 && (id < 34 || id > 38))
        return -ENOTSUP;
    const dotr_practice_model_draw_t *model = id == 29 ? capture->monster : capture->room[id - 34];
    /* Slots are contiguous runs. Only the placement changes inside a run;
     * the current material and motion scratch stays valid until the next. */
    if(capture->state.model != model) {
        int status = dotr_practice_model_capture(&capture->state, model, capture->view, capture->work);
        if(status < 0)
            return status;
    }
    return dotr_practice_opaque_append_split(&capture->state, capture->view, pos, rot,
        capture->work, 16.0f, &capture->frame.opaque, &capture->frame.cutout);
}

static int record_fade(void *context, const float pos[4], unsigned alpha, float width, float depth) {
    viewer_capture_t *capture = context;
    if(capture->fades == DOTR_VIEWER_FADE_BOARDS)
        return -EOVERFLOW;
    dotr_viewer_fade_t *fade = &capture->frame.fades[capture->fades++];
    *fade = (dotr_viewer_fade_t){.alpha=alpha, .width=width, .depth=depth};
    memcpy(fade->position, pos, sizeof(fade->position));
    return 0;
}

int dotr_viewer_capture(dotr_viewer_frame_t *frame, dotr_viewer_slot_t *slot,
                        unsigned xax, uint32_t medium,
                        const dotr_practice_model_draw_t *const room[DOTR_VIEWER_ROOM_MODELS],
                        const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work) {
    if(!frame || !slot || !room || !view || !work)
        return -EINVAL;
    if(frame->lease)
        return -EBUSY;
    const uintptr_t op = (uintptr_t)frame->opaque.packets, pt = (uintptr_t)frame->cutout.packets;
    if(!op || !pt || ((op | pt | frame->opaque.bytes | frame->cutout.bytes) & 31u) ||
       frame->opaque.bytes > frame->opaque.capacity || frame->cutout.bytes > frame->cutout.capacity ||
       frame->opaque.capacity > UINTPTR_MAX - op || frame->cutout.capacity > UINTPTR_MAX - pt ||
       (op < pt + frame->cutout.capacity && pt < op + frame->opaque.capacity))
        return -EINVAL;
    for(unsigned i = 0; i < DOTR_VIEWER_ROOM_MODELS; ++i) {
        if(!room[i] || !room[i]->asset || room[i]->asset->slot != 34 + i)
            return -ENODATA;
        if(SzModel_IsModelLoading(34 + i) || !SzModel_IsModelDisp(34 + i))
            return -EAGAIN;
    }
    if(SzModel_IsModelLoading(29) || !SzModel_IsModelDisp(29))
        return -EAGAIN;
    const int selected = SzModel_GetModelNo(29);
    if(selected < 0 || (unsigned)selected != xax)
        return -ESTALE;
    viewer_capture_t capture = {
        .frame = {.opaque=frame->opaque, .cutout=frame->cutout},
        .room=room, .view=view, .work=work,
    };
    const dotr_viewer_assets_t *assets;
    int status = dotr_viewer_slot_acquire(slot, medium, &assets, &capture.frame.lease);
    if(status < 0)
        return status;
    capture.monster = assets->draw;
    const dotr_viewer_scene_sink_t sink = {record_model, record_fade, &capture};
    status = assets->xax == xax ? dotr_viewer_visit_scene(&sink) : -ESTALE;
    if(!status && capture.fades != DOTR_VIEWER_FADE_BOARDS)
        status = -EBADMSG;
    if(status < 0) {
        dotr_viewer_slot_release(slot, capture.frame.lease);
        return status;
    }
    *frame = capture.frame;
    return 0;
}
