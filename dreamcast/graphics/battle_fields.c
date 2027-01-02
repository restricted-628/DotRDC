#include "battle_fields.h"
#include "dreamcast/practice_model_groups.h"
#include "ready_texture_read.h"
#include <stdlib.h>

enum { VERTEX, POLYGON, SKIN, MATERIAL, SKELETON, MOTION, ROLES };
typedef struct {
    uint16_t width, height, entries, first, bands, palette;
    uint32_t storage;
} battle_image_t;
typedef struct {
    uint16_t range[ROLES];
    uint8_t image[14];
    uint16_t textures, first, nodes, channels, frames, strips, number;
    float factor;
} battle_plan_t;
typedef struct { unsigned first, count, banks; } battle_group_t;
#include <battle_fields.inc>
#include <battle_surfaces.inc>
#define COUNT(a) (sizeof(a)/sizeof(*(a)))
_Static_assert(COUNT(arena_spans) == 75 && COUNT(arena_runs) <= UINT16_MAX, "arena schedules");
_Static_assert(COUNT(stages) == 10, "battle catalogue");
#ifdef DOTR_MAP_PLAN_FIRST
_Static_assert(DOTR_STONE_PLAN_FIRST == 75 &&
               DOTR_MAP_PLAN_FIRST == DOTR_STONE_PLAN_FIRST + DOTR_LATE_STONE_COUNT &&
               COUNT(plans) == DOTR_MAP_PLAN_FIRST + DOTR_MAP_COUNT, "campaign catalogue");
#else
_Static_assert(COUNT(plans) == 75, "battle plans");
#endif

typedef struct {
    pvr_chunk_cache_draw_t geometry;
    void *cache;
    dotr_practice_model_asset_t asset;
    dotr_practice_model_draw_t draw;
    pvr_chunk_texture_binding_t bindings[14];
    const pvr_poly_hdr_t **materials;
    pvr_poly_hdr_t *headers;
} field_model_t;

typedef struct {
    pvr_txr_surface_t surface;
    pvr_ptr_t backing;
    unsigned bank;
    bool ready;
} field_image_t;

typedef struct dotr_battle_fields_state {
    dotr_model_reader_t reader;
    dotr_model_verify_t verify;
    dotr_vram_read_t direct;
    field_image_t textures[COUNT(images)];
    void *cpu[COUNT(ranges)];
    unsigned stage, model, role, texture, band, first_bank, palettes, colors[3];
    uint32_t medium, generation, leases[3];
    int failure;
    bool closing, cancel, acquired, published;
    unsigned first_slot, count, banks, plan_base;
    dotr_battle_contacts_t contacts;
    field_model_t models[];
} field_t;

int dotr_battle_field_palettes(unsigned stage) {
    return stage < COUNT(stages) ? (int)stages[stage].banks : -EINVAL;
}

static field_t *allocate_fields(unsigned count, unsigned first_bank, uint32_t medium,
                                dotr_model_verify_t verify) {
    size_t size = sizeof(field_t) + count * sizeof(field_model_t);
    field_t *s = aligned_alloc(32, (size+31u)&~31u);
    if(s) {
        memset(s, 0, size);
        s->verify = verify;
        s->medium = medium;
        s->first_bank = first_bank;
        s->count = count;
    }
    return s;
}

int dotr_battle_fields_begin(dotr_battle_fields_t *owner, unsigned stage, unsigned first_bank,
                             unsigned banks, uint32_t medium, dotr_model_verify_t verify) {
    if(!owner || !medium || stage >= COUNT(stages) || first_bank > 4 || banks > 4-first_bank)
        return -EINVAL;
    if(owner->state) return -EBUSY;
    if(banks < stages[stage].banks) return -ENOSPC;
    field_t *s = allocate_fields(stages[stage].count+1, first_bank, medium, verify);
    if(!s) return -ENOMEM;
    s->stage = stage;
    s->first_slot = DOTR_BATTLE_FIRST;
    s->banks = stages[stage].banks;
    owner->state = s;
    return 0;
}

#ifdef DOTR_MAP_PLAN_FIRST
int dotr_map_fields_begin(dotr_battle_fields_t *owner, unsigned bank, uint32_t medium,
                          dotr_model_verify_t verify) {
    return dotr_campaign_fields_begin(owner, 2, bank, medium, verify);
}

int dotr_campaign_fields_begin(dotr_battle_fields_t *owner, unsigned set, unsigned bank,
                               uint32_t medium, dotr_model_verify_t verify) {
    if(!owner || !medium || bank >= 4 || (set != 0 && set != 2)) return -EINVAL;
    if(owner->state) return -EBUSY;
    field_t *s = allocate_fields(set ? DOTR_MAP_COUNT : DOTR_LATE_STONE_COUNT, bank, medium, verify);
    if(!s) return -ENOMEM;
    s->first_slot = DOTR_MAP_FIRST;
    s->plan_base = set ? DOTR_MAP_PLAN_FIRST : DOTR_STONE_PLAN_FIRST;
    s->banks = 1;
    int rc = dotr_szmodel_event_reserve(s, set);
    if(rc) {
        free(s);
        return rc;
    }
    owner->state = s;
    return 0;
}
#endif

static int read_body(field_t *s, unsigned id) {
    const dotr_model_extent_t *range = DOTR_RANGE_PTR(ranges[id]);
    if(!s->generation) {
        if(s->cpu[id])
            return 0;
        const bool pack = id >= BATTLE_PACK_FIRST;
        size_t capacity = dotr_model_input_capacity(range, !pack && s->role <= POLYGON);
        s->cpu[id] = aligned_alloc(32, capacity);
        if(!s->cpu[id])
            return -ENOMEM;
        int rc = dotr_model_begin(&s->reader, pack ? "UI/BATPAL.PVR" : "DATA/MODEL.AFS",
                                  pack ? BATTLE_PACK_BYTES : BATTLE_BYTES, range, s->cpu[id],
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

static dotr_practice_span_t span(field_t *s, unsigned id) {
    return (dotr_practice_span_t){s->cpu[id], ranges[id].logical_bytes};
}

static int texture_step(field_t *s, unsigned id) {
    field_image_t *out = &s->textures[id];
    if(out->ready) return 0;
    const battle_image_t *im = images+id;
    const bool indexed = im->palette != UINT16_MAX;
    if(!out->backing) {
        out->backing = pvr_mem_malloc(im->storage);
        if(!out->backing) return -ENOMEM;
        int rc = im->entries ?
            pvr_txr_surface_bind_vq(&out->surface, out->backing, im->storage,
                im->width, im->height, PVR_TXR_SURFACE_ARGB1555, im->entries, false) :
            pvr_txr_surface_bind(&out->surface, out->backing, im->storage, im->width, im->height,
                indexed ? PVR_TXR_SURFACE_PAL8BPP : PVR_TXR_SURFACE_ARGB1555,
                PVR_TXR_SURFACE_TWIDDLED, false);
        if(rc < 0) return errno ? -errno : -EIO;
    }
    if(s->band < im->bands) {
        const dotr_model_extent_t *e = DOTR_RANGE_PTR(ranges[im->first+s->band]);
        unsigned offset = s->band*32768u;
        const bool pack = im->first >= BATTLE_PACK_FIRST;
#ifdef DOTR_SCENE_BANKS
        int rc = dotr_ready_texture_whole(&s->direct, pack ? "/cd/UI/BATPAL.PVR" : "/cd/DATA/MODEL.AFS",
#else
        int rc = dotr_ready_texture_step(&s->direct, pack ? "/cd/UI/BATPAL.PVR" : "/cd/DATA/MODEL.AFS",
#endif
            pack ? BATTLE_PACK_BYTES : BATTLE_BYTES, e, &out->surface, offset);
        if(rc) return rc;
        if(++s->band < im->bands) return -EAGAIN;
        if(offset+e->logical_bytes != out->surface.byte_size) return -EBADMSG;
    }
    if(indexed) {
        for(unsigned i=0; i<s->palettes; ++i) {
            if(s->colors[i] == im->palette) {
                out->bank = s->first_bank+i;
                s->band = 0;
                out->ready = true;
                return 0;
            }
        }
        if(s->palettes >= s->banks || s->palettes >= COUNT(s->colors))
            return -EBADMSG;
        int rc = read_body(s, im->palette);
        if(rc) return rc;
        out->bank = s->first_bank + s->palettes;
        s->colors[s->palettes++] = im->palette;
    }
    s->band = 0;
    out->ready = true;
    return 0;
}

static int bind_model(field_t *s, const battle_plan_t *p) {
    field_model_t *m = &s->models[s->model];
    const uint16_t *r = p->range;
    int rc = dotr_practice_build_geometry(&m->geometry, &m->cache, span(s, r[VERTEX]),
                                          span(s, r[POLYGON]), spheres + p->first);
    if(rc) return rc;
    for(unsigned i = VERTEX; i <= POLYGON; ++i) {
        free(s->cpu[r[i]]);
        s->cpu[r[i]] = NULL;
    }
    if(m->geometry.cache.strip_count != p->strips) return -EBADMSG;
    m->asset = (dotr_practice_model_asset_t){
        .geometry=&m->geometry, .skin=span(s, r[SKIN]), .materials=span(s, r[MATERIAL]),
        .skeleton=s->cpu[r[SKELETON]], .root=spheres + p->first, .slot=s->first_slot+s->model,
        .node_count=p->nodes, .translation_factor=p->factor,
    };
    if(p->frames)
        m->asset.motion[0] = (dotr_practice_motion_asset_t){span(s, r[MOTION]), p->channels, p->frames};
    for(unsigned i = 0; i < p->textures; ++i) {
        field_image_t *image = &s->textures[p->image[i]];
        m->bindings[i] = (pvr_chunk_texture_binding_t){
            .identifier=i, .surface=&image->surface, .palette=image->bank,
        };
    }
    const pvr_chunk_texture_table_t table = {m->bindings, p->textures};
    if(pvr_chunk_texture_table_open(&table, &m->asset.textures) < 0)
        return errno ? -errno : -EIO;
    unsigned capacity = p->strips < 64 ? p->strips : 64;
    m->headers = aligned_alloc(32, capacity*sizeof(*m->headers));
    m->materials = malloc(p->strips*sizeof(*m->materials));
    if(!m->headers || !m->materials) return -ENOMEM;
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_OP_POLY);
    base.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type = PVR_FOG_VERTEX;
    base.gen.specular = true;
    base.txr.env = PVR_TXRENV_MODULATE;
    rc = dotr_battle_field_bind(&m->draw, &m->asset, &base, m->headers, m->materials,
                                p->strips, capacity);
    if(rc) return rc;
    const size_t index = p - plans;
    /* Campaign maps share this loader but have no arena schedule. */
    if(index < COUNT(arena_spans)) {
        m->draw.field_runs = arena_runs + arena_spans[index].first;
        m->draw.field_run_count = arena_spans[index].count;
    }
    return 0;
}

static int progress(field_t *s) {
    unsigned index = s->model ? stages[s->stage].first+s->model-1 : 0;
#ifdef DOTR_MAP_PLAN_FIRST
    if(s->first_slot == DOTR_MAP_FIRST) index = s->plan_base+s->model;
#endif
    const battle_plan_t *p = plans+index;
    for(; s->texture < p->textures; ++s->texture) {
        int rc = texture_step(s, p->image[s->texture]);
        if(rc) return rc;
    }
    for(; s->role < ROLES; ++s->role) {
        unsigned id = p->range[s->role];
        if(id == UINT16_MAX) continue;
        int rc = read_body(s, id);
        if(rc) return rc;
    }
    int rc = bind_model(s, p);
    if(rc) return rc == -EAGAIN ? -EIO : rc;
    s->texture = s->role = 0;
    if(++s->model < s->count) return -EAGAIN;
    return s->palettes == s->banks ? 0 : -EBADMSG;
}

static int available(field_t *s, uint32_t medium) {
    if(!s || s->closing) return -ENOENT;
    if(s->medium != medium) return -ESTALE;
    if(s->failure) return s->failure;
    return s->model == s->count ? 0 : -EAGAIN;
}

int dotr_battle_fields_poll(dotr_battle_fields_t *owner, uint32_t medium) {
    field_t *s = owner ? owner->state : NULL;
    int rc = available(s, medium);
    if(rc != -EAGAIN) return rc;
    const unsigned model = s->model, band = s->band;
    rc = progress(s);
    if(rc == -EAGAIN && (s->model != model || s->band > band))
        rc = progress(s);
    if(rc < 0 && rc != -EAGAIN) s->failure = rc;
    return rc;
}

#ifdef DOTR_MAP_PLAN_FIRST
static int publish_map(field_t *s) {
    dotr_battle_slot_t slots[DOTR_MAP_COUNT];
    for(unsigned j=0; j<s->count; ++j) {
        const dotr_practice_model_asset_t *asset = &s->models[j].asset;
        if(asset->slot != DOTR_MAP_FIRST+j) return -ESTALE;
        slots[j] = (dotr_battle_slot_t){asset->root, plans[s->plan_base+j].number,
                                        asset->node_count, asset->motion[0].frames};
    }
    int rc = dotr_szmodel_map_publish(s, slots);
    if(!rc) s->published = true;
    return rc;
}

int dotr_map_fields_acquire(dotr_battle_fields_t *owner, uint32_t medium, uint32_t *lease,
                            dotr_scene_models_t *scene) {
    extern int16_t SzModel_GetModelNo(int slot);
    if(!owner || !scene || !lease) return -EINVAL;
    field_t *s = owner->state;
    int rc = available(s, medium);
    if(rc) return rc;
    if(s->first_slot != DOTR_MAP_FIRST || !s->published) return -ESTALE;
    if(owner->serial == UINT32_MAX) return -EOVERFLOW;
    for(unsigned j=0; j<s->count; ++j)
        if(SzModel_GetModelNo(DOTR_MAP_FIRST+j) != plans[s->plan_base+j].number)
            return -ESTALE;
    for(unsigned i=0; i<COUNT(s->leases); ++i) {
        if(s->leases[i]) continue;
        *lease = s->leases[i] = ++owner->serial;
        *scene = (dotr_scene_models_t){0};
        for(unsigned j=0; j<s->count; ++j)
            scene->slots[DOTR_MAP_FIRST+j] = &s->models[j].draw;
        return 0;
    }
    return -ENOSPC;
}
#endif

int dotr_battle_fields_publish(dotr_battle_fields_t *owner, uint32_t medium) {
    field_t *s = owner ? owner->state : NULL;
    int rc = available(s, medium);
    if(rc || s->published) return rc;
#ifdef DOTR_MAP_PLAN_FIRST
    if(s->first_slot == DOTR_MAP_FIRST) return publish_map(s);
#endif
    dotr_battle_slot_t slots[DOTR_BATTLE_COUNT] = {0};
    for(unsigned j=0; j<COUNT(slots); ++j) {
        if(j >= s->model) {
            slots[j].number = 999;
            continue;
        }
        const dotr_practice_model_asset_t *asset = &s->models[j].asset;
        const unsigned index = j ? stages[s->stage].first+j-1 : 0;
        if(asset->slot != DOTR_BATTLE_FIRST+j) return -ESTALE;
        slots[j] = (dotr_battle_slot_t){asset->root, plans[index].number,
                                        asset->node_count, asset->motion[0].frames};
    }
    rc = dotr_szmodel_publish_battle(s, s->stage, slots);
    if(!rc) s->published = true;
    return rc;
}

int dotr_battle_fields_acquire(dotr_battle_fields_t *owner, uint32_t medium,
                               dotr_battle_field_view_t *view) {
    if(!owner || !view) return -EINVAL;
    field_t *s = owner->state;
    if(s && s->first_slot != DOTR_BATTLE_FIRST) return -EINVAL;
    int rc = available(s, medium);
    if(rc) return rc;
    if(owner->serial == UINT32_MAX) return -EOVERFLOW;
    for(unsigned i=0; i<COUNT(s->leases); ++i) {
        if(s->leases[i]) continue;
        s->leases[i] = ++owner->serial;
        *view = (dotr_battle_field_view_t){.stage=s->stage, .lease=s->leases[i]};
        for(unsigned j=0; j<s->model; ++j) view->slots[j] = &s->models[j].draw;
        for(unsigned j=0; j<COUNT(view->numbers); ++j)
            view->numbers[j] = j >= s->model ? 999 : plans[j ? stages[s->stage].first+j-1 : 0].number;
        return 0;
    }
    return -ENOSPC;
}

dotr_battle_contacts_t *dotr_battle_contacts(dotr_battle_fields_t *owner, uint32_t lease) {
    field_t *s = owner ? owner->state : NULL;
    if(!s || !lease || s->closing || !s->published || s->first_slot != DOTR_BATTLE_FIRST ||
       (s->stage != 3 && s->stage != 7)) return NULL;
    for(unsigned i=0; i<COUNT(s->leases); ++i)
        if(s->leases[i] == lease) return &s->contacts;
    return NULL;
}

int dotr_battle_fields_scene(const dotr_battle_fields_t *owner, uint32_t lease,
                            dotr_scene_models_t *out) {
    extern int battleLoadedStage;
    extern int16_t SzModel_GetModelNo(int slot);
    field_t *s = owner ? owner->state : NULL;
    if(!out || !s || !lease || s->closing || s->first_slot != DOTR_BATTLE_FIRST) return -EINVAL;
    if(!s->published || (unsigned)battleLoadedStage != s->stage) return -ESTALE;
    for(unsigned i=0; i<COUNT(s->leases); ++i) {
        if(s->leases[i] != lease) continue;
        dotr_scene_models_t scene = {0};
        scene.arena = arena_surfaces[s->stage];
        for(unsigned j=0; j<DOTR_BATTLE_COUNT; ++j) {
            int number = j >= s->model ? 999 : plans[j ? stages[s->stage].first+j-1 : 0].number;
            if(SzModel_GetModelNo(7+j) != number) return -ESTALE;
            if(j < s->model) scene.slots[7+j] = &s->models[j].draw;
        }
        *out = scene;
        return 0;
    }
    return -ESTALE;
}

int dotr_battle_fields_capture(const dotr_battle_fields_t *owner, uint32_t lease,
    dotr_scene_model_frame_t *frame, dotr_practice_model_work_t *work,
    dotr_scene_special_t special, void *context) {
    dotr_scene_models_t scene;
    int rc = dotr_battle_fields_scene(owner, lease, &scene);
    if(rc) return rc;
    scene.work = work;
    scene.special = special;
    scene.context = context;
    return dotr_scene_capture_battle(frame, &scene);
}

int dotr_battle_fields_activate(const dotr_battle_fields_t *owner, uint32_t lease) {
    field_t *s = owner ? owner->state : NULL;
    if(!s || !lease) return -EINVAL;
    for(unsigned i=0; i<COUNT(s->leases); ++i) {
        if(s->leases[i] != lease) continue;
        for(unsigned j=0; j<s->palettes; ++j)
            if(pvr_set_pal_entries((s->first_bank+j)*256, s->cpu[s->colors[j]], 256) < 0)
                return errno ? -errno : -EIO;
        return 0;
    }
    return -ESTALE;
}

int dotr_battle_fields_release(dotr_battle_fields_t *owner, uint32_t lease) {
    field_t *s = owner ? owner->state : NULL;
    if(!s || !lease) return -EINVAL;
    for(unsigned i=0; i<COUNT(s->leases); ++i) {
        if(s->leases[i] == lease) {
            s->leases[i] = 0;
            return 0;
        }
    }
    return -ESTALE;
}

int dotr_battle_fields_close(dotr_battle_fields_t *owner) {
    if(!owner)
        return -EINVAL;
    field_t *s = owner->state;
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
#ifdef DOTR_MAP_PLAN_FIRST
    if(s->first_slot == DOTR_MAP_FIRST) {
        rc = dotr_szmodel_map_retire(s);
        if(rc) return rc;
    } else
#endif
    if(s->published) {
        rc = dotr_szmodel_retire_battle(s);
        if(rc) return rc;
    }
    if(s->contacts.surface.vram) pvr_txr_surface_release(&s->contacts.surface);
    for(unsigned i = 0; i < s->count; ++i) {
        free(s->models[i].cache);
        free(s->models[i].headers);
        free(s->models[i].materials);
    }
    for(unsigned i = 0; i < COUNT(s->textures); ++i)
        dotr_ready_texture_release(&s->textures[i].surface, &s->textures[i].backing);
    for(unsigned i = 0; i < COUNT(s->cpu); ++i)
        free(s->cpu[i]);
    free(s);
    owner->state = NULL;
    return 0;
}
