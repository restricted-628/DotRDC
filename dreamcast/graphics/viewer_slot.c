#include "viewer_slot.h"
#include "viewer_room.h"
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

/* Each animated model has one contiguous run of translucent strips.
 * Keep the ordinary emitter unchanged: submit each same-list run as a
 * subview of the projected cache, never project an instance twice. */
static int record_mixed(viewer_capture_t *capture, const float *pos, const int *rot) {
    const dotr_practice_model_draw_t *draw = capture->state.model;
    dotr_viewer_frame_t *frame = &capture->frame;
    unsigned id = draw->asset->slot;
    if((id != 36 && id != 37) || frame->cell[id - 36] >= 4)
        return -EINVAL;
    int status = dotr_practice_model_project(&capture->state, capture->view, pos, rot, capture->work);
    if(status <= 0)
        return status;
    const retained_model_work_t *work = &capture->work->project;
    const pvr_poly_hdr_t *cells[6];
    for(unsigned i = 0; i < 6; ++i)
        cells[i] = &draw->animated_cells[frame->cell[id - 36]];
    for(size_t first = 0; first < draw->mesh.cache->strip_count;) {
        bool tr = draw->materials[first]->m0.list_type == PVR_LIST_TR_POLY;
        size_t end = first + 1;
        while(end < draw->mesh.cache->strip_count &&
              (draw->materials[end]->m0.list_type == PVR_LIST_TR_POLY) == tr)
            ++end;
        pvr_chunk_model_cache_t cache = *draw->mesh.cache;
        cache.strips += first;
        cache.strip_count = end - first;
        if(tr && cache.strip_count > 6)
            return -EBADMSG;
        dotr_retained_field_mesh_t mesh = {&cache, draw->mesh.projected_count,NULL};
        const size_t before = frame->translucent.bytes;
        status = dotr_retained_field_emit_split(&mesh, work->vertices, work->accepted,
            tr ? cells : draw->materials + first, 16.0f,
            tr ? &frame->translucent : &frame->opaque, tr ? NULL : &frame->cutout);
        if(status < 0)
            return status;
        /* One header, then only vertices. The 64-wide clamped view spans
         * the first quarter of the authored 256-wide atlas UV domain. */
        if(tr) {
            uint8_t *base = frame->translucent.packets;
            for(size_t at = before + sizeof(pvr_poly_hdr_t); at < frame->translucent.bytes;
                at += sizeof(pvr_vertex_t))
                ((pvr_vertex_t *)(base + at))->u *= 4.0f;
        }
        first = end;
    }
    return 0;
}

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
    if(model->animated_cells)
        return record_mixed(capture, pos, rot);
    int result = dotr_practice_opaque_append_split(&capture->state, capture->view, pos, rot,
        capture->work, 16.0f, &capture->frame.opaque, &capture->frame.cutout);
    /* MOT0 bounds already built node 1 in view space. Consume it before
     * scratch reuse. A rest draw can instead contain a projected pose,
     * and a suppressed draw didn't populate scratch at all. */
    if(result < 0 || id != 29 || capture->state.lighting.suppress_base_draw ||
       capture->state.motion.kind == DOTR_MODEL_REST)
        return result;
    if(model->asset->node_count < 2 || !capture->work->project.pose ||
       capture->work->project.pose_capacity < 2)
        return -ENODATA;
    const float *p = capture->work->project.pose[1].position_basis + 12;
    const dotr_model_view_t *camera = &capture->view->view;
    const float (*m)[4] = camera->view_to_screen;
    const float *row = camera->screen_to_world_y;
    /* Same undivided projection and inverse row as retained height fog. */
    float x = m[0][0]*p[0] + m[2][0]*p[2];
    float y = m[1][1]*p[1] + m[2][1]*p[2];
    float world_y = ((row[0]*x + row[1]*y) + row[2]) + row[3]*p[2];
    if(!isfinite(world_y))
        return -EBADMSG;
    capture->frame.center_y = world_y;
    capture->frame.has_center = true;
    return 0;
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

static int capture_pinned(dotr_viewer_frame_t *frame, const dotr_viewer_assets_t *assets,
                        unsigned xax, uint32_t lease,
                        const dotr_practice_model_draw_t *const room[DOTR_VIEWER_ROOM_MODELS],
                        const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work) {
    if(!frame || !assets || !room || !view || !work)
        return -EINVAL;
    if(frame->lease)
        return -EBUSY;
    const dotr_field_packet_buffer_t *lists[] = {&frame->opaque, &frame->cutout, &frame->translucent};
    for(unsigned i = 0; i < 3; ++i) {
        const uintptr_t p = (uintptr_t)lists[i]->packets;
        if(!p || ((p | lists[i]->bytes) & 31u) || lists[i]->bytes > lists[i]->capacity ||
           lists[i]->capacity > UINTPTR_MAX - p)
            return -EINVAL;
        for(unsigned j = 0; j < i; ++j) {
            const uintptr_t q = (uintptr_t)lists[j]->packets;
            if(p < q + lists[j]->capacity && q < p + lists[i]->capacity)
                return -EINVAL;
        }
    }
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
        .frame = {.opaque=frame->opaque, .cutout=frame->cutout, .translucent=frame->translucent,
                  .cell={frame->cell[0], frame->cell[1]}},
        .room=room, .view=view, .work=work,
    };
    capture.frame.lease = lease;
    capture.monster = assets->draw;
    const dotr_viewer_scene_sink_t sink = {record_model, record_fade, &capture};
    int status = assets->xax == xax ? dotr_viewer_visit_scene(&sink) : -ESTALE;
    if(!status && capture.fades != DOTR_VIEWER_FADE_BOARDS)
        status = -EBADMSG;
    if(status < 0)
        return status;
    *frame = capture.frame;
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
    const dotr_viewer_assets_t *assets;
    uint32_t lease;
    int rc = dotr_viewer_slot_acquire(slot, medium, &assets, &lease);
    if(rc < 0)
        return rc;
    rc = capture_pinned(frame, assets, xax, lease, room, view, work);
    if(rc < 0)
        dotr_viewer_slot_release(slot, lease);
    return rc;
}

int dotr_viewer_bank_release(dotr_viewer_bank_t *bank) {
    if(!bank || !bank->view.lease)
        return -EINVAL;
    if(bank->monster_lease) {
        int rc = dotr_viewer_slot_release(bank->slot, bank->monster_lease);
        if(rc < 0)
            return rc;
        bank->monster_lease = 0;
    }
    int rc = dotr_viewer_room_release(bank->room, bank->view.lease);
    if(!rc)
        *bank = (dotr_viewer_bank_t){0};
    return rc;
}

int dotr_viewer_bank_begin(dotr_viewer_bank_t *bank, dotr_viewer_room_t *room,
                           dotr_viewer_slot_t *slot, unsigned xax, uint32_t medium,
                           const unsigned cells[2], const dotr_viewer_bank_t *previous) {
    if(!bank || !room || !slot || !medium || !cells || cells[0] >= 4 || cells[1] >= 4)
        return -EINVAL;
    if(bank->view.lease)
        return -EBUSY;
    if(previous && (!previous->monster_lease || previous->frame.lease != previous->monster_lease ||
                    previous->room != room || previous->slot != slot))
        return -ESTALE;
    for(int i = 34; i <= 38; ++i)
        if(SzModel_IsModelLoading(i) || !SzModel_IsModelDisp(i))
            return -EAGAIN;
    dotr_viewer_bank_t next = {.room=room, .slot=slot, .cells={cells[0],cells[1]}};
    int rc = dotr_viewer_room_acquire(room, medium, &next.view);
    if(rc < 0)
        return rc;
    rc = dotr_viewer_slot_acquire(slot, medium, &next.assets, &next.monster_lease);
    if(!rc && next.assets->xax != xax)
        rc = -ESTALE;
    if(!rc) {
        const float *y = previous && previous->frame.has_center ? &previous->frame.center_y : NULL;
        rc = dotr_viewer_apply_camera(xax, next.assets->draw->source.center_offset, y);
    }
    if(rc < 0) {
        dotr_viewer_bank_release(&next);
        return rc;
    }
    *bank = next;
    return 0;
}

int dotr_viewer_bank_record(dotr_viewer_bank_t *bank, uint32_t medium,
                            const dotr_field_packet_buffer_t lists[3],
                            const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work) {
    if(!bank || !bank->monster_lease || !lists)
        return -EINVAL;
    if(bank->frame.lease)
        return -EBUSY;
    if(bank->slot->phase != READY || bank->assets->medium != medium)
        return -ESTALE;
    int rc = dotr_viewer_room_poll(bank->room, medium);
    if(rc < 0)
        return rc;
    dotr_viewer_frame_t frame = {.opaque=lists[0], .cutout=lists[1], .translucent=lists[2],
                                 .cell={bank->cells[0],bank->cells[1]}};
    rc = capture_pinned(&frame, bank->assets, bank->assets->xax, bank->monster_lease,
                        bank->view.models, view, work);
    if(!rc)
        rc = dotr_viewer_append_fades(bank->view.materials, &view->view, &frame);
    if(!rc)
        bank->frame = frame;
    return rc;
}
