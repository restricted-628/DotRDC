/* Real window owner and KOS surface layout, controlled PVR and transfers. */
#include "duel_window_icon.h"
#include "practice_palette.h"
#include "practice_palette.inc"
#include "../graphics/practice_actor_slot.c"
#include <errno.h>
#include <string.h>

static volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static dotr_duel_window_assets_t owner;
static _Alignas(32) uint32_t colors[512];
static unsigned reads, allocated, released, headers;
static bool practice;
static const dotr_indexed_actor_t *expected_actor;
static actor_texture_t texture;
static bool busy;
static unsigned transfers;

/* Private test ELF only. The simulator hashes the actual, aligned disc
 * bytes in place of a completed transfer to the PVR aperture. */
__asm__(".section .rodata.practice,\"a\"\n.balign 32\n_practice_pack:\n"
        ".incbin \"files/UI/PRACPAL.PVR\"\n.text");
extern uint8_t practice_pack[];

void *__wrap_calloc(size_t count, size_t size) {
    CHECK(!busy && count == 1 && size == sizeof(texture));
    busy = true;
    memset(&texture, 0, sizeof(texture));
    return &texture;
}
void __wrap_free(void *p) { CHECK(busy && p == &texture); busy = false; }
int dotr_vram_read_range_begin(dotr_vram_read_t *read, const char *path, size_t file,
                               size_t off, void *dest, size_t bytes, size_t cap) {
    CHECK(!read->request && !strcmp(path, "/cd/UI/PRACPAL.PVR") && file == PRACTICE_PACK_BYTES);
    CHECK(off == expected_actor->indices.offset && bytes == expected_actor->indices.stored_bytes);
    CHECK(dest == texture.surface.vram && cap >= bytes && off + bytes <= file);
    *read = (dotr_vram_read_t){.request = dest, .destination = practice_pack + off, .bytes = bytes};
    ++transfers;
    return 0;
}
int dotr_vram_read_poll(dotr_vram_read_t *read, dotr_vram_verify_t verify) {
    CHECK(read->request && !verify);
    *read = (dotr_vram_read_t){0};
    return 0;
}

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t size) {
    CHECK(size == (expected_actor ? expected_actor->indices.logical_bytes :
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
    CHECK(!dotr_duel_windows_write(&owner, gen, 1, 0, 0, colors, sizeof(colors)));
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
            CHECK(load_static_texture(&a, i, original) == -EAGAIN && !a.surfaces[i]);
            CHECK(load_static_texture(&a, i, original) == -EAGAIN && a.surfaces[i] == &texture);
            CHECK(a.bindings[i].palette == image->bank && texture.surface.format == PVR_TXR_SURFACE_PAL8BPP);
            CHECK(texture.surface.byte_size * 2 == original->logical_bytes);
            CHECK(load_static_texture(&b, i, original) == -EAGAIN && b.surfaces[i] == &texture);
            drop_texture(a.surfaces[i]);
            CHECK(busy && texture.references == 1);
            drop_texture(b.surfaces[i]);
            CHECK(!busy && !resident_textures && released == allocated);
            return;
        }
    }
    ++errors;
}

__attribute__((noinline)) void palette_result(void) { __asm__ volatile(""); }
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
    palette_result();
    return errors != 0;
}
