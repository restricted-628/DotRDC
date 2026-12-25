#include "viewer_room.h"
#include "dreamcast/viewer_models.h"
#include "ready_texture_read.h"
#include "model_texture_motion.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { VERTEX, POLYGON, SKIN, MATERIAL, SKELETON, MOTION, ROLES };
typedef struct { unsigned range, width, height; } room_image_t;
typedef struct {
    uint8_t range[ROLES], texture[3], surfaces, first, nodes, channels;
    uint16_t frames, strips;
    float factor;
} room_plan_t;

#include <viewer_room.inc>
#define COUNT(x) (sizeof(x) / sizeof((x)[0]))
_Static_assert(COUNT(plans) == DOTR_VIEWER_ROOM_MODELS, "viewer plan");

typedef struct {
    pvr_chunk_cache_draw_t geometry;
    void *cache;
    pvr_chunk_texture_binding_t textures[3];
    dotr_practice_model_asset_t asset;
    dotr_practice_model_draw_t draw;
    const pvr_poly_hdr_t **materials;
    pvr_poly_hdr_t *headers;
} room_model_t;

typedef struct {
    pvr_txr_surface_t views[4];
    _Alignas(32) pvr_poly_hdr_t headers[4];
    dotr_texture_cursor_t cursor;
} animation_t;

typedef struct dotr_viewer_room_state {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    dotr_model_verify_t verify;
    room_model_t models[COUNT(plans)];
    const dotr_practice_model_draw_t *draws[COUNT(plans)];
    pvr_txr_surface_t textures[COUNT(images)];
    animation_t animations[2];
    dotr_viewer_fade_materials_t materials;
    void *cpu[COUNT(ranges)];
    unsigned image, model, role;
    uint32_t medium, generation, leases[DOTR_VIEWER_LEASES];
    int failure;
    bool closing, cancel, acquired;
} room_t;

int dotr_viewer_room_begin(dotr_viewer_room_t *owner, uint32_t medium, dotr_model_verify_t verify) {
    if(!owner || !medium)
        return -EINVAL;
    if(owner->state)
        return -EBUSY;
    room_t *s = aligned_alloc(32, sizeof(*s));
    if(!s)
        return -ENOMEM;
    memset(s, 0, sizeof(*s));
    s->verify = verify;
    s->medium = medium;
    dotr_viewer_fade_materials(&s->materials);
    owner->state = s;
    return 0;
}

static int read_body(room_t *s, unsigned id) {
    const dotr_model_extent_t *range = DOTR_RANGE_PTR(ranges[id]);
    if(!s->generation) {
        if(s->cpu[id])
            return 0;
        size_t capacity = dotr_model_input_capacity(range, s->role <= POLYGON);
        s->cpu[id] = aligned_alloc(32, capacity);
        if(!s->cpu[id])
            return -ENOMEM;
        int rc = dotr_model_begin(&s->reader, "DATA/MODEL.AFS", ROOM_BYTES, range, s->cpu[id],
                                  capacity, s->verify, &s->generation);
        if(rc < 0)
            return rc == -EAGAIN ? -EIO : rc;
    }
    int rc = dotr_model_poll(&s->reader, s->generation);
    if(rc < 0)
        return rc;
    const void *data;
    size_t size;
    rc = dotr_model_acquire(&s->reader, s->generation, &data, &size);
    if(rc < 0)
        return rc;
    s->acquired = true;
    rc = dotr_model_release(&s->reader, s->generation);
    if(rc < 0)
        return rc == -EAGAIN ? -EIO : rc;
    s->generation = 0;
    s->acquired = false;
    return 0;
}

static dotr_practice_span_t span(room_t *s, unsigned id) {
    return (dotr_practice_span_t){s->cpu[id], ranges[id].logical_bytes};
}

static int bind_cells(room_model_t *model, animation_t *anim, pvr_poly_cxt_t base) {
    pvr_ptr_t atlas = model->textures[0].surface->vram;
    const pvr_chunk_model_cache_t *cache = &model->geometry.cache;
    size_t first = cache->strip_count;
    for(size_t i = 0; i < cache->strip_count; ++i) {
        if(model->materials[i]->m0.list_type != PVR_LIST_TR_POLY)
            continue;
        if(first == cache->strip_count)
            first = i;
        else if(memcmp(model->materials[i], model->materials[first], sizeof(pvr_poly_hdr_t)))
            return -EBADMSG;
    }
    if(first == cache->strip_count)
        return -EBADMSG;
    base.depth.write = PVR_DEPTHWRITE_DISABLE;
    for(unsigned i = 0; i < 4; ++i) {
        if(pvr_txr_surface_bind(&anim->views[i], (pvr_ptr_t)((uintptr_t)atlas + i*16384u),
            16384, 64, 128, PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -EIO;
        pvr_chunk_texture_binding_t binding = {.identifier=0, .surface=&anim->views[i]};
        const pvr_chunk_texture_table_t table = {&binding, 1};
        dotr_practice_model_asset_t asset = model->asset;
        if(pvr_chunk_texture_table_open(&table, &asset.textures) < 0)
            return errno ? -errno : -EIO;
        pvr_material_t material;
        int rc = dotr_practice_compile_material(&material, &asset, first, &base);
        if(rc < 0)
            return rc;
        anim->headers[i] = material.header;
    }
    return 0;
}

static int bind_room_model(room_t *s, const room_plan_t *p) {
    room_model_t *m = &s->models[s->model];
    const unsigned slot = 34 + s->model;
    const uint8_t *r = p->range;
    int rc = dotr_practice_build_geometry(&m->geometry, &m->cache, span(s, r[VERTEX]),
                                          span(s, r[POLYGON]), spheres + p->first);
    if(rc < 0)
        return rc;
    for(unsigned i = VERTEX; i <= POLYGON; ++i) {
        free(s->cpu[r[i]]);
        s->cpu[r[i]] = NULL;
    }
    if(m->geometry.cache.strip_count != p->strips)
        return -EBADMSG;
    m->asset = (dotr_practice_model_asset_t){
        .geometry=&m->geometry, .skin=span(s, r[SKIN]), .materials=span(s, r[MATERIAL]),
        .skeleton=s->cpu[r[SKELETON]], .root=spheres + p->first, .slot=slot,
        .node_count=p->nodes, .translation_factor=p->factor,
    };
    if(p->frames)
        m->asset.motion[0] = (dotr_practice_motion_asset_t){span(s, r[MOTION]), p->channels, p->frames};
    for(unsigned i = 0; i < p->surfaces; ++i)
        m->textures[i] = (pvr_chunk_texture_binding_t){.identifier=i, .surface=&s->textures[p->texture[i]]};
    const pvr_chunk_texture_table_t table = {m->textures, p->surfaces};
    if(pvr_chunk_texture_table_open(&table, &m->asset.textures) < 0)
        return errno ? -errno : -EIO;

    m->headers = aligned_alloc(32, p->strips * sizeof(*m->headers));
    m->materials = malloc(p->strips * sizeof(*m->materials));
    if(!m->headers || !m->materials)
        return -ENOMEM;
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_OP_POLY);
    base.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type = PVR_FOG_VERTEX;
    base.gen.specular = true;
    base.txr.env = PVR_TXRENV_MODULATE;
    if(slot == 36 || slot == 37) {
        animation_t *anim = &s->animations[slot - 36];
        rc = dotr_viewer_mixed_bind(&m->draw, &m->asset, &base, m->headers, m->materials,
                                    p->strips, anim->headers);
        if(!rc)
            rc = bind_cells(m, anim, base);
    } else {
        rc = dotr_practice_opaque_bind_with_spheres(&m->draw, &m->asset, m->asset.root,
            p->nodes, &base, m->headers, m->materials, p->strips);
    }
    if(!rc)
        s->draws[s->model] = &m->draw;
    return rc;
}

static int progress(room_t *s) {
    if(s->image < COUNT(images)) {
        const room_image_t *image = &images[s->image];
        pvr_txr_surface_t *out = &s->textures[s->image];
        if(!out->vram && pvr_txr_surface_alloc(out, image->width, image->height,
            PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -EIO;
        int rc = dotr_ready_texture_step(&s->direct, "/cd/DATA/MODEL.AFS", ROOM_BYTES,
                                         DOTR_RANGE_PTR(ranges[image->range]), out, 0);
        if(rc < 0)
            return rc;
        ++s->image;
        return -EAGAIN;
    }
    const room_plan_t *plan = &plans[s->model];
    for(; s->role < ROLES; ++s->role) {
        unsigned id = plan->range[s->role];
        if(id == UINT8_MAX)
            continue;
        int rc = read_body(s, id);
        if(rc < 0)
            return rc;
    }
    int rc = bind_room_model(s, plan);
    if(rc < 0)
        return rc == -EAGAIN ? -EIO : rc;
    s->role = 0;
    return ++s->model == COUNT(plans) ? 0 : -EAGAIN;
}

static int available(room_t *s, uint32_t medium) {
    if(!s || s->closing)
        return -ENOENT;
    if(medium != s->medium)
        return -ESTALE;
    if(s->failure)
        return s->failure;
    return s->model == COUNT(plans) ? 0 : -EAGAIN;
}

int dotr_viewer_room_poll(dotr_viewer_room_t *owner, uint32_t medium) {
    room_t *s = owner ? owner->state : NULL;
    int rc = available(s, medium);
    if(rc != -EAGAIN)
        return rc;
    const unsigned image = s->image, model = s->model;
    rc = progress(s);
    if(rc == -EAGAIN && (s->image != image || s->model != model))
        rc = progress(s);
    if(rc < 0 && rc != -EAGAIN)
        s->failure = rc;
    return rc;
}

int dotr_viewer_room_acquire(dotr_viewer_room_t *owner, uint32_t medium, dotr_viewer_room_view_t *out) {
    if(!owner || !out)
        return -EINVAL;
    room_t *s = owner->state;
    int rc = available(s, medium);
    if(rc < 0)
        return rc;
    if(owner->last_lease == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < COUNT(s->leases); ++i) {
        if(!s->leases[i]) {
            s->leases[i] = ++owner->last_lease;
            *out = (dotr_viewer_room_view_t){s->draws, s->leases[i], &s->materials};
            return 0;
        }
    }
    return -ENOSPC;
}

int dotr_viewer_room_release(dotr_viewer_room_t *owner, uint32_t lease) {
    room_t *s = owner ? owner->state : NULL;
    if(!s || !lease)
        return -EINVAL;
    for(unsigned i = 0; i < COUNT(s->leases); ++i) {
        if(s->leases[i] == lease) {
            s->leases[i] = 0;
            return 0;
        }
    }
    return -ESTALE;
}

int dotr_viewer_room_texture_load(dotr_viewer_room_t *owner, unsigned slot, unsigned animation,
                                  int paused, unsigned *cell) {
    static const dotr_texture_track_t track = {1,1,255,4,1,4101,0,64,128,0,0};
    static const dotr_atlas_point_t cells[] = {{0,0},{64,0},{128,0},{192,0}};
    if(!owner || !owner->state || !cell || (slot != 36 && slot != 37))
        return -EINVAL;
    room_t *s = owner->state;
    int rc = available(s, s->medium);
    if(rc < 0)
        return rc;
    dotr_texture_copy_t copy;
    rc = dotr_texture_motion_load(&track, 1, cells, &s->animations[slot - 36].cursor,
                                  animation, 0, paused, &copy, 1);
    if(rc < 0)
        return -errno;
    *cell = rc ? copy.src_x / 64 : 0;
    return 0;
}

int dotr_viewer_room_close(dotr_viewer_room_t *owner) {
    if(!owner)
        return -EINVAL;
    room_t *s = owner->state;
    if(!s)
        return 0;
    s->closing = true;
    int rc = dotr_ready_texture_drain(&s->direct);
    if(rc < 0)
        return rc;
    if(s->generation) {
        if(!s->acquired && !s->cancel) {
            rc = dotr_model_cancel(&s->reader, s->generation);
            if(rc < 0 && rc != -EALREADY)
                return rc;
            s->cancel = true;
        }
        rc = s->acquired ? dotr_model_release(&s->reader, s->generation)
                         : dotr_model_discard(&s->reader, s->generation);
        if(rc < 0)
            return rc == -EBUSY ? -EAGAIN : rc;
        s->generation = 0;
    }
    for(unsigned i = 0; i < COUNT(s->leases); ++i)
        if(s->leases[i])
            return -EAGAIN;
    for(unsigned i = 0; i < COUNT(s->models); ++i) {
        free(s->models[i].cache);
        free(s->models[i].headers);
        free(s->models[i].materials);
    }
    for(unsigned i = 0; i < COUNT(s->animations); ++i)
        for(unsigned j = 0; j < 4; ++j)
            if(s->animations[i].views[j].vram)
                pvr_txr_surface_release(&s->animations[i].views[j]);
    for(unsigned i = 0; i < COUNT(s->textures); ++i)
        if(s->textures[i].vram)
            pvr_txr_surface_release(&s->textures[i]);
    for(unsigned i = 0; i < COUNT(s->cpu); ++i)
        free(s->cpu[i]);
    free(s);
    owner->state = NULL;
    return 0;
}

int dotr_viewer_mode_begin(dotr_viewer_mode_t *mode, dotr_viewer_room_t *room,
                           dotr_viewer_slot_t *monster, unsigned xax, uint32_t medium,
                           dotr_model_verify_t verify) {
    if(!mode || !room || !monster || !medium)
        return -EINVAL;
    if(mode->monster || room->state)
        return -EBUSY;
    /* No I/O before the game confirms the XAX -> physical zero mapping. */
    int rc = dotr_viewer_slot_begin(monster, xax, 0, medium, verify);
    if(rc)
        return rc < 0 ? rc : -EBUSY;
    rc = dotr_szmodel_viewer_reserve(xax);
    if(rc < 0) {
        dotr_viewer_slot_close(monster);
        return rc;
    }
    *mode = (dotr_viewer_mode_t){.room=room, .monster=monster, .xax=xax, .medium=medium};
    return 0;
}

static int prepare_viewer(dotr_viewer_mode_t *mode) {
    /* Serialize through one named reader. Drop the raw monster mesh
     * before allocating room scratch or admitting a second GD owner. */
    int rc;
    if(!mode->room->state) {
        rc = dotr_viewer_slot_poll(mode->monster, mode->medium);
        if(rc < 0)
            return rc;
        rc = dotr_viewer_room_begin(mode->room, mode->medium, mode->monster->verify);
        return rc < 0 ? rc : -EAGAIN;
    }
    rc = dotr_viewer_room_poll(mode->room, mode->medium);
    if(rc < 0)
        return rc;
    const dotr_viewer_assets_t *actor = &mode->monster->assets;
    const room_t *room = mode->room->state;
    const dotr_model_node_sphere_t *roots[DOTR_VIEWER_VISIBLE] = {actor->node_bounds};
    uint32_t nodes[DOTR_VIEWER_VISIBLE] = {actor->node_count};
    uint32_t frames[DOTR_VIEWER_VISIBLE] = {actor->draw->asset->motion[0].frames};
    _Static_assert(DOTR_VIEWER_VISIBLE == COUNT(plans) + 1, "viewer publication order");
    for(unsigned i = 0; i < COUNT(plans); ++i) {
        roots[i+1] = room->draws[i]->spheres;
        nodes[i+1] = room->draws[i]->asset->node_count;
        frames[i+1] = room->draws[i]->asset->motion[0].frames;
    }
    return dotr_szmodel_viewer_publish(mode->xax, actor->draw->source.center_offset, roots, nodes, frames);
}

int dotr_viewer_mode_poll(dotr_viewer_mode_t *mode, uint32_t medium) {
    if(!mode || !mode->monster || mode->closing)
        return -EINVAL;
    if(mode->failure)
        return mode->failure;
    if(mode->medium != medium)
        return mode->failure = -ESTALE;
    if(mode->published)
        return 0;
    int rc = prepare_viewer(mode);
    if(!rc)
        mode->published = true;
    else if(rc != -EAGAIN)
        mode->failure = rc;
    return rc;
}

int dotr_viewer_mode_close(dotr_viewer_mode_t *mode) {
    if(!mode)
        return -EINVAL;
    if(!mode->monster)
        return 0;
    mode->closing = true;
    int rc = dotr_viewer_room_close(mode->room);
    if(!rc)
        rc = dotr_viewer_slot_close(mode->monster);
    if(!rc)
        rc = dotr_szmodel_viewer_retire(mode->xax);
    if(!rc)
        *mode = (dotr_viewer_mode_t){0};
    return rc;
}
