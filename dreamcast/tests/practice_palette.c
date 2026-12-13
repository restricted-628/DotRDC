/* Real window owner and KOS surface layout, controlled PVR and transfers. */
#include "duel_window_icon.h"
#include "practice_palette.h"
#include "practice_actor_atlas.h"
#include "practice_palette.inc"
#include "../graphics/practice_actor_slot.c"
#include <errno.h>
#include <string.h>

#ifdef DOTR_STARTER_ACTORS
enum { PAIR_COUNT = 11, ATLAS_COUNT = 3 };
#else
enum { PAIR_COUNT = 4, ATLAS_COUNT = 0 };
#endif

static volatile unsigned checks, errors, first_failure;
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) first_failure=__LINE__; ++errors; } } while(0)
static dotr_duel_window_assets_t owner;
static _Alignas(32) uint32_t colors[512];
static unsigned reads, allocated, released, headers;
static bool practice;
static const dotr_indexed_actor_t *expected_actor;
static actor_texture_t texture;
static actor_pair_texture_t paired;
static actor_animation_t cursors[2];
static actor_state_t actors[2];
static const dotr_actor_pair_t *expected_pair;
static const dotr_actor_atlas_t *expected_atlas;
static unsigned cursor_count;
static bool pending;
static bool busy;
static unsigned transfers;

/* Private test ELF only. The simulator hashes the actual, aligned disc
 * bytes in place of a completed transfer to the PVR aperture. */
__asm__(".section .rodata.practice,\"a\"\n.balign 32\n_practice_pack:\n"
        ".incbin \"files/UI/PRACPAL.PVR\"\n.text");
extern uint8_t practice_pack[];

void *__wrap_calloc(size_t count, size_t size) {
    if((expected_pair || expected_atlas) && size == sizeof(actor_animation_t)) {
        CHECK(count == 1 && cursor_count < 2);
        memset(&cursors[cursor_count], 0, size);
        return &cursors[cursor_count++];
    }
    if(expected_pair) {
        CHECK(!busy && count == 1 && size == sizeof(paired));
        busy = true;
        memset(&paired, 0, sizeof(paired));
        return &paired;
    }
    CHECK(!busy && count == 1 && size == sizeof(texture));
    busy = true;
    memset(&texture, 0, sizeof(texture));
    return &texture;
}
void __wrap_free(void *p) {
    if(!p) return;
    if(p == &actors[0] || p == &actors[1]) return;
    if(p == &cursors[0] || p == &cursors[1]) {
        CHECK(cursor_count);
        --cursor_count;
        return;
    }
    CHECK(busy && (p == &texture || p == &paired));
    busy = false;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *read, const char *path, size_t file,
                               size_t off, void *dest, size_t bytes, size_t cap) {
    CHECK(!read->request && !strcmp(path, "/cd/UI/PRACPAL.PVR") && file == PRACTICE_PACK_BYTES);
    const dotr_model_extent_t *range = expected_pair ? &expected_pair->images :
        expected_atlas ? &expected_atlas->image : &expected_actor->indices;
    CHECK(off == range->offset && bytes == range->stored_bytes);
    CHECK(dest == (expected_pair ? paired.backing : texture.surface.vram) && cap == bytes && off + bytes <= file);
    *read = (dotr_vram_read_t){.request = dest, .destination = practice_pack + off, .bytes = bytes};
    ++transfers;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *read) { CHECK(read->request); read->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *read, dotr_vram_verify_t verify) {
    CHECK(read->request && !verify);
    if(pending) return -EAGAIN;
    const int rc = read->cancelled ? -ECANCELED : 0;
    *read = (dotr_vram_read_t){0};
    return rc;
}

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t size) {
    CHECK(size == (expected_pair ? expected_pair->images.stored_bytes :
                   expected_atlas ? expected_atlas->image.stored_bytes :
                   expected_actor ? expected_actor->indices.logical_bytes :
                   practice ? 67584u : 65536u));
    return (pvr_ptr_t)(0xa4010000u + 0x20000u * (allocated++ % 2));
}
void pvr_mem_free(pvr_ptr_t ptr) { CHECK(ptr != NULL); ++released; }
int __wrap_pvr_txr_surface_upload_part(const pvr_txr_surface_t *s, size_t pos,
        const void *src, size_t bytes, pvr_txr_transfer_t mode) {
    (void)s; (void)pos; (void)src; (void)bytes; (void)mode;
    ++errors;
    return -EIO;
}
int pvr_set_pal_entries(uint32_t first, const uint32_t *values, size_t count) {
    CHECK(!first && count == 512 && !memcmp(values, colors, sizeof(colors)));
    ++reads;
    return 0;
}
void pvr_set_pal_format(pvr_palfmt_t format) { CHECK(format == PVR_PAL_ARGB8888); }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *dst, pvr_list_t list, int format, int w, int h,
                      pvr_ptr_t address, pvr_filter_mode_t filter) {
    CHECK(address && list == PVR_LIST_TR_POLY && filter == PVR_FILTER_NONE);
    CHECK(w == h && w == (practice ? 512 : 256));
    unsigned expected = practice ? PVR_TXRFMT_VQ_ENABLE | PVR_TXRFMT_ARGB1555 :
                        PVR_TXRFMT_PAL8BPP | PVR_TXRFMT_8BPP_PAL(headers % 2);
    CHECK((unsigned)format == expected);
    ++headers;
    memset(dst, 0, sizeof(*dst));
}
void pvr_poly_compile(pvr_poly_hdr_t *dst, const pvr_poly_cxt_t *src) {
    (void)src;
    memset(dst, 0, sizeof(*dst));
}

static void run(const dotr_practice_palette_t *profile) {
    uint32_t gen;
    practice = profile != NULL;
    CHECK(!dotr_duel_windows_begin(&owner, 1, 0, &gen));
    CHECK(!owner.practice && !owner.active);
    owner.practice = profile;
    colors[511] = gen;
    CHECK(dotr_duel_windows_palette(&owner, gen + 1, 1, colors, sizeof(colors)) == -ESTALE);
    CHECK(dotr_duel_windows_palette(&owner, gen, 2, colors, sizeof(colors)) == -ESTALE);
    CHECK(dotr_duel_windows_palette(&owner, gen, 1, colors, sizeof(colors) - 1) == -EINVAL);
    CHECK(!dotr_duel_windows_palette(&owner, gen, 1, colors, sizeof(colors)));
    CHECK(dotr_duel_windows_palette(&owner, gen, 1, colors, sizeof(colors)) == -EINVAL);
    pvr_txr_surface_t *dst;
    CHECK(dotr_duel_windows_target(&owner, gen, 1, 1, 0, practice ? 32768 : 34816, &dst) == -EINVAL);
    for(unsigned n = 0; n < 4; ++n) {
        const dotr_duel_hud_chunk_t *part = practice ? &profile->hud[n] : NULL;
        unsigned member = part ? part->member : 1 + n / 2;
        size_t offset = part ? part->destination_offset : (n % 2) * 32768;
        size_t size = part ? part->extent.logical_bytes : 32768;
        CHECK(!dotr_duel_windows_target(&owner, gen, 1, member, offset, size, &dst));
        CHECK(dst && offset + size <= dst->byte_size);
        CHECK(!dotr_duel_windows_received(&owner, gen, 1, member, offset, size));
    }
    dotr_duel_window_view_t view;
    dotr_duel_icon_materials_t materials;
    CHECK(!dotr_duel_windows_acquire(&owner, 1, &view));
    CHECK(!dotr_duel_window_icon_bind(&materials, &view));
    CHECK(dotr_duel_windows_activate(&owner, 0) == -ESTALE);
    CHECK(!dotr_duel_windows_activate(&owner, view.generation));
    CHECK(!dotr_duel_windows_activate(&owner, view.generation) && reads == gen);
    CHECK(dotr_duel_windows_close(&owner) == -EAGAIN && released + 2 == allocated);
    CHECK(!dotr_duel_windows_release(&owner, view.generation));
    CHECK(!dotr_duel_windows_close(&owner) && released == allocated && !owner.practice);
}

static void actor(const dotr_practice_palette_t *profile, const dotr_indexed_actor_t *image) {
    expected_actor = image;
    for(size_t p = 0; p < sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans); ++p) {
        const dotr_practice_actor_plan_t *plan = &dotr_actor_plans[p];
        for(unsigned i = 0; i < plan->surface_count; ++i) {
            if(plan->surface[i].extent != image->extent)
                continue;
            CHECK(!plan->animation || plan->animation->surface != i);
            actor_state_t a = {.palette = profile, .view.plan = plan, .medium = 1}, b = a;
            const dotr_model_extent_t *original = &dotr_actor_extents[image->extent];
            CHECK(load_texture(&a, i, original) == -EAGAIN && !a.surfaces[i]);
            CHECK(load_texture(&a, i, original) == -EAGAIN && a.surfaces[i] == &texture);
            CHECK(a.bindings[i].palette == image->bank && texture.surface.format == PVR_TXR_SURFACE_PAL8BPP);
            CHECK(texture.surface.byte_size * 2 == original->logical_bytes);
            CHECK(load_texture(&b, i, original) == -EAGAIN && b.surfaces[i] == &texture);
            drop_texture(a.surfaces[i]);
            CHECK(busy && texture.references == 1);
            drop_texture(b.surfaces[i]);
            CHECK(!busy && !resident_textures && released == allocated);
            return;
        }
    }
    ++errors;
}

/* Start after the CPU spans have been consumed. The only live writer
 * must be the combined VRAM read, not the staged model reader. */
void dotr_practice_actor_mesh_close(dotr_practice_actor_mesh_t *mesh) { CHECK(!mesh); }
int dotr_model_cancel(dotr_model_reader_t *r, uint32_t g) { (void)r; (void)g; CHECK(0); return -EINVAL; }
int dotr_model_release(dotr_model_reader_t *r, uint32_t g) { return dotr_model_cancel(r, g); }
int dotr_model_discard(dotr_model_reader_t *r, uint32_t g) { return dotr_model_cancel(r, g); }

static void animate(const dotr_practice_actor_plan_t *plan) {
    unsigned i = plan->animation->surface;
    const dotr_model_extent_t *original = &dotr_actor_extents[plan->surface[i].extent];
    dotr_practice_palette_t profile = practice_profiles[0];
    expected_actor = NULL;
    expected_pair = NULL;
    for(size_t k = 0; k < profile.pair_count; ++k)
        if(profile.pairs[k].extent == plan->surface[i].extent)
            expected_pair = profile.pairs + k;
    CHECK(expected_pair && expected_pair->images.stored_bytes == 2 * original->logical_bytes);
    actor_state_t *a = &actors[0], *b = &actors[1];
    *a = *b = (actor_state_t){.palette=&profile, .medium=1, .view.plan=plan, .member=SURFACE_START+i};
    dotr_practice_actor_slot_t one = {.state=a}, two = {.state=b};
    unsigned before = transfers;
    CHECK(load_texture(a, i, original) == -EAGAIN && a->direct.request);
    CHECK(!a->staging && !a->surfaces[i] && !resident_textures);
    CHECK(paired.base.surface.vram == paired.backing);
    CHECK((uint8_t *)paired.alternate.vram == (uint8_t *)paired.backing + original->logical_bytes);
    CHECK(paired.base.surface.byte_size == original->logical_bytes &&
          paired.alternate.byte_size == original->logical_bytes);
    CHECK(load_texture(a, i, original) == -EAGAIN && a->surfaces[i] == &paired.base);
    CHECK(load_texture(b, i, original) == -EAGAIN && b->surfaces[i] == a->surfaces[i]);
    CHECK(transfers == before+1 && a->animation != b->animation && paired.base.references == 2);
    if(plan->xax >= 754 && plan->xax <= 770) {
        a->mesh = (void *)a;
        a->leases[0] = 1;
        for(unsigned turn = 0; turn < 3*320; ++turn) {
            const unsigned tick = turn%320;
            uint8_t views[2] = {0};
            unsigned clip = turn < 320 ? 4 : turn < 640 ? 5 : 2;
            bool active = true;
            CHECK(!dotr_practice_actor_slot_texture_draw(&one, 1, clip, tick, true, &active, views) && !active);
            CHECK(!dotr_practice_actor_slot_texture_draw(&one, 1, clip, tick, false, &active, views));
            const unsigned id = plan->physical_id;
            bool hold = (id == 291 && clip == 4 && tick >= 60 && tick <= 85) ||
                        (id == 392 && clip == 4 && tick >= 8 && tick <= 60) ||
                        (id == 539 && clip == 4 && tick >= 8 && tick <= 45) ||
                        (id == 539 && clip == 2 && tick >= 20 && tick <= 90) ||
                        (id == 612 && clip == 4 && tick >= 10 && tick <= 300) ||
                        (id == 612 && clip == 5 && tick >= 15 && tick <= 135) ||
                        (id == 612 && clip == 2 && tick >= 135 && tick <= 245);
            CHECK(active == (tick%80 < 4 || hold));
            if(plan->secondary) CHECK(views[0] == tick/2%8);
        }
        CHECK(transfers == before+1);
        a->mesh = NULL;
    }
    a->animation->cursors[0].counter = 7;
    CHECK(!b->animation->cursors[0].counter);
    a->leases[0] = 1;
    CHECK(!dotr_practice_actor_slot_close(&two) && paired.base.references == 1);
    CHECK(dotr_practice_actor_slot_close(&one) == -EAGAIN && allocated == released+1);
    CHECK(!dotr_practice_actor_slot_release(&one, 1));
    CHECK(!dotr_practice_actor_slot_close(&one) && !busy && allocated == released);

    *a = (actor_state_t){.palette=&profile, .medium=1, .view.plan=plan};
    one.state = a;
    CHECK(load_texture(a, i, original) == -EAGAIN);
    pending = true;
    CHECK(dotr_practice_actor_slot_close(&one) == -EAGAIN && a->direct.cancelled && busy);
    pending = false;
    CHECK(!dotr_practice_actor_slot_close(&one) && !busy && allocated == released);

    dotr_actor_pair_t bad = *expected_pair;
    bad.images.sha256[31] ^= 1;
    profile.pairs = &bad;
    profile.pair_count = 1;
    *a = (actor_state_t){.palette=&profile, .medium=1, .view.plan=plan};
    one.state = a;
    CHECK(load_texture(a, i, original) == -EAGAIN);
    CHECK(load_texture(a, i, original) == -EBADMSG && !resident_textures && !a->surfaces[i]);
    CHECK(!dotr_practice_actor_slot_close(&one) && !busy && allocated == released && !cursor_count);
}

__attribute__((noinline)) void palette_result(void) { __asm__ volatile(""); }
static unsigned next_state;
void *aligned_alloc(size_t alignment, size_t bytes) {
    CHECK(alignment == _Alignof(actor_state_t) && bytes == sizeof(actor_state_t));
    CHECK(next_state < 2);
    return next_state < 2 ? &actors[next_state++] : NULL;
}

static int no_read(const void *data, size_t n, const uint8_t digest[32]) {
    (void)data; (void)n; (void)digest;
    CHECK(0);
    return -EIO;
}

static void test_packets(const dotr_actor_surface_extent_t *surface, const uint8_t views[2]) {
    static pvr_chunk_cached_strip_t strips[830];
    static const pvr_poly_hdr_t *materials[830];
    static _Alignas(32) pvr_poly_hdr_t header;
    static _Alignas(32) pvr_vertex_t packets[6*36];
    static const pvr_vertex_t base[5] = {
        {.u=.5f, .v=.25f}, {.u=.75f, .v=.125f}, {.u=.75f, .v=.125f},
        {.u=.75f, .v=.125f}, {.u=.75f, .v=.125f}};
    static const uint16_t indices[] = {0,1,1,1,1};
    static const bool visible[] = {false,true};
    static const dotr_model_vertex_t projected[2] = {0};
    const dotr_actor_atlas_t *atlas = expected_atlas;
    const unsigned count = atlas->spans[atlas->span_count-1].end + 1;
    CHECK(count <= 830);
    memset(strips, 0, sizeof(strips));
    for(unsigned i = 0; i < count; i++)
        materials[i] = &header;
    strips[0].vertex_count = strips[count-1].vertex_count = 5;
    for(unsigned i = 0; i < atlas->span_count; ++i)
        for(unsigned j = atlas->spans[i].first; j < atlas->spans[i].end; ++j)
            strips[j].vertex_count = 5;
    const pvr_chunk_model_cache_t cache = {.strips=strips, .strip_count=count,
        .vertices=base, .vertex_count=5, .source_indices=indices};
    const dotr_retained_field_mesh_t mesh = {&cache,2};
    dotr_field_packet_buffer_t out = {packets,sizeof(packets),32};
    CHECK(!dotr_actor_atlas_emit(atlas, views, surface, &mesh, projected, visible, materials, 16, &out));
    unsigned packet = 1;
    for(unsigned i = 0; i < count; ++i) {
        if(!strips[i].vertex_count) continue;
        float u = .75f, v = .125f;
        for(unsigned j = 0; j < atlas->span_count; ++j) {
            const dotr_actor_uv_span_t *s = atlas->spans+j;
            if(i < s->first || i >= s->end) continue;
            const unsigned k = views[s->group];
            if(surface->width == 256) {
                u += (k%8)*.125f;
                v += (1+81*(k/8))/256.0f;
            } else if(!s->group) {
                const unsigned cell = k == 11 ? 3 : k;
                u = (96.0f-68+60*(cell%2))/128;
                v = (8.0f+1+33*(cell/2))/128;
            } else {
                u = (8.0f-31+33*((k-3)%3))/128;
                v = (96.0f+67+18*((k-3)/3))/128;
            }
        }
        if(!packets[packet].flags) ++packet;
        for(unsigned n = 0; n < 5; ++n, ++packet) {
            CHECK(packets[packet].flags == (n == 4 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX));
            CHECK(packets[packet].u == u && packets[packet].v == v && packets[packet].y == 16);
        }
    }
    CHECK(packet * 32 == out.bytes);
    out.capacity = out.bytes-32;
    out.bytes = 32;
    CHECK(dotr_actor_atlas_emit(atlas, views, surface, &mesh, projected, visible, materials, 16, &out) == -ENOSPC);
    CHECK(out.bytes == 32);
}

static void atlas_test(const dotr_practice_actor_plan_t *plan) {
    expected_actor = NULL;
    expected_pair = NULL;
    const dotr_actor_texture_plan_t *motion = plan->secondary ? plan->secondary : plan->animation;
    expected_atlas = motion->atlas;
    const unsigned i = motion->surface;
    const dotr_actor_surface_extent_t *surface = plan->surface+i;
    const dotr_model_extent_t *original = dotr_actor_extents + surface->extent;
    actor_state_t *a = actors, *b = actors+1;
    *a = *b = (actor_state_t){.palette=practice_profiles, .medium=1, .view.plan=plan};
    dotr_practice_actor_slot_t one = {.state=a}, two = {.state=b};
    unsigned before = transfers;
    CHECK(load_texture(a, i, original) == -EAGAIN && a->direct.request);
    pending = true;
    CHECK(load_texture(a, i, original) == -EAGAIN && !a->surfaces[i]);
    pending = false;
    CHECK(load_texture(a, i, original) == -EAGAIN && a->surfaces[i] == &texture);
    CHECK(load_texture(b, i, original) == -EAGAIN && b->surfaces[i] == &texture);
    CHECK(!a->staging && !b->staging && a->animation != b->animation && texture.references == 2);
    CHECK(texture.surface.width == expected_atlas->side && texture.surface.height == expected_atlas->side);
    a->mesh = (void *)a;
    a->leases[0] = 1;
    unsigned seen = 0;
    for(unsigned t = 0; t < 180; ++t) {
        uint8_t views[2];
        bool alt = true;
        dotr_texture_cursor_t saved[4];
        memcpy(saved, a->animation->cursors, sizeof(saved));
        CHECK(!dotr_practice_actor_slot_texture_draw(&one, 1, 0, t, true, &alt, views) && !alt);
        CHECK(!memcmp(saved, a->animation->cursors, sizeof(saved)));
        CHECK(!memcmp(views, expected_atlas->base, 2));
        CHECK(!dotr_practice_actor_slot_texture_draw(&one, 1, 0, t, false, &alt, views));
        CHECK(alt == (plan->secondary && t%80 < 4));
        seen |= 1u << views[0];
        if(plan->secondary) {
            CHECK(views[0] == t/2%8 && texture.surface.byte_size == 6144);
            continue;
        }
        if(plan->physical_id == 510) {
            CHECK(views[0] == (t/3%4 <= 2 ? t/3%4 : 1));
            CHECK(views[1] >= 3 && views[1] <= 10);
            seen |= 1u << views[1];
        } else {
            CHECK(views[0] < 16);
        }
        if(t == 0 || t == 45) test_packets(surface, views);
    }
    CHECK(seen == (plan->secondary ? 0xff : plan->physical_id == 510 ? 0x7ff : 0xffff));
    if(plan->physical_id == 510) {
        uint8_t views[2];
        bool alt;
        CHECK(!dotr_practice_actor_slot_texture_draw(&one, 1, 4, 20, false, &alt, views));
        CHECK(views[0] == 11 && views[1] == 10 && !alt);
        test_packets(surface, views);
    }
    CHECK(!b->animation->cursors[0].counter && !b->animation->cursors[0].cell);
    CHECK(transfers == before+1);
    a->mesh = NULL;
    CHECK(!dotr_practice_actor_slot_close(&two) && texture.references == 1);
    CHECK(dotr_practice_actor_slot_close(&one) == -EAGAIN && allocated == released+1);
    CHECK(!dotr_practice_actor_slot_release(&one, 1));
    CHECK(!dotr_practice_actor_slot_close(&one) && !busy && allocated == released);
    expected_atlas = NULL;
}

static void roster(void) {
    const dotr_practice_actor_plan_t *unique[sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans)];
    unsigned count = 0, lessons = 0;
    for(unsigned i = 0; i < sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans); ++i) {
        const dotr_practice_actor_plan_t *p = dotr_actor_plans+i;
        const dotr_practice_actor_plan_t *leader = actor_plan(30,5,p->xax,p->physical_id);
        CHECK(leader && leader == actor_plan(31,5,p->xax,p->physical_id));
        CHECK(leader && leader->xax == p->xax && leader->physical_id == p->physical_id);
        if(p->kind == 5)
            CHECK(leader == p);
        else
            CHECK(actor_plan(20,4,p->xax,p->physical_id) == p);
        CHECK(!actor_plan(29,5,p->xax,p->physical_id) && !actor_plan(32,5,p->xax,p->physical_id));
        CHECK(!actor_plan(30,4,p->xax,p->physical_id) && !actor_plan(30,5,p->xax,999));
        CHECK(!actor_plan(31,5,999,p->physical_id));
        unsigned k = 0;
        while(k < count && unique[k] != leader) ++k;
        if(k == count && leader) unique[count++] = leader;
    }
#ifdef DOTR_STARTER_ACTORS
    CHECK(DOTR_STARTER_ACTORS == 17 && count == 44);
    static const uint16_t starter[DOTR_STARTER_ACTORS][2] = {
        {769,34}, {758,86}, {759,132}, {754,136}, {757,223}, {755,266},
        {760,291}, {762,392}, {764,458}, {766,510}, {768,622},
        {770,95}, {756,152}, {761,365}, {767,539}, {765,612}, {763,670}
    };
    for(unsigned i = 0; i < DOTR_STARTER_ACTORS; ++i) {
        const unsigned card = starter[i][0], physical = starter[i][1];
        CHECK(actor_plan(30,5,card,physical) && actor_plan(20,4,card,physical));
        CHECK(!actor_plan(30,5,card,starter[(i+1)%DOTR_STARTER_ACTORS][1]));
    }
#else
    CHECK(count == 27);
#endif
    for(unsigned i = 0; i < count; ++i) {
        for(unsigned j = 0; j < count; ++j) {
            dotr_practice_actor_slot_t slots[2] = {0};
            next_state = 0;
            for(unsigned side = 0; side < 2; ++side) {
                const dotr_practice_actor_plan_t *p = unique[side ? j : i];
                CHECK(!dotr_practice_actor_slot_begin(slots+side,30+side,5,p->xax,p->physical_id,1,no_read));
                CHECK(actors[side].view.plan == p && actors[side].view.slot == 30+side);
            }
            const dotr_practice_palette_t *profile =
                dotr_practice_actor_select_palette(slots,slots+1,practice_profiles,3);
            CHECK(profile && profile->hud && profile->pair_count == PAIR_COUNT);
            /* A side swap must retain the indexed coverage of the pair.
               Both copies of physical 21 also prefer its indexed base. */
            if(unique[i]->physical_id == 21 &&
               (unique[j]->physical_id == 60 || unique[j]->physical_id == 21))
                CHECK(profile == practice_profiles+2);
            for(unsigned k = 0; k < 3; ++k) {
                if(practice_profiles[k].leaders[0] == unique[i]->physical_id &&
                   practice_profiles[k].leaders[1] == unique[j]->physical_id) {
                    CHECK(profile == practice_profiles+k);
                    ++lessons;
                }
            }
            CHECK(!dotr_practice_actor_slot_close(slots) && !slots[0].state);
            CHECK(!dotr_practice_actor_slot_close(slots+1) && !slots[1].state);
        }
    }
    CHECK(lessons == 3);
}

int main(void) {
    run(NULL);
    for(unsigned i = 0; i < 3; i++)
        run(&practice_profiles[i]);
    run(NULL);
    CHECK(headers == 10 && reads == 5 && released == 10);
    for(unsigned i = 0; i < 3; i++)
        for(size_t j = 0; j < practice_profiles[i].count; ++j)
            actor(&practice_profiles[i], practice_profiles[i].actors + j);
    CHECK(transfers == 11 && released == 21);
    for(size_t i = 0; i < sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans); ++i) {
        if(dotr_actor_plans[i].secondary || (dotr_actor_plans[i].animation && dotr_actor_plans[i].animation->atlas))
            atlas_test(&dotr_actor_plans[i]);
        if(dotr_actor_plans[i].animation && !dotr_actor_plans[i].animation->atlas)
            animate(&dotr_actor_plans[i]);
    }
    CHECK(transfers == 11 + 3*PAIR_COUNT + ATLAS_COUNT && released == 21 + 3*PAIR_COUNT + ATLAS_COUNT);
    roster();
    palette_result();
    return errors != 0;
}
