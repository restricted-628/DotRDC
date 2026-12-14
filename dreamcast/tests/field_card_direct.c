/* Exercise real field-card paths with the selected DUELFLD pack, controlled
 * DMA/slot endpoints and no rendering. The runner loads pack[] at entry. */
#include "duel_field_card_media.h"
#include "duel_field_card_ranges.inc"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

volatile unsigned checks, failures, first_failure;
#define CHECK(v) do { ++checks; if(!(v)) { if(!failures++) first_failure = __LINE__; } } while(0)
_Alignas(32) unsigned char pack[DUEL_FIELD_FILE_BYTES];
static _Alignas(32) uint16_t texture[DOTR_FIELD_CARD_WORDS], reference[DOTR_FIELD_CARD_WORDS];
static _Alignas(32) uint8_t scratch[65536], details[13792];
static size_t live, peak, target_bytes;
static unsigned refuse_growth;
static pvr_txr_surface_t surface;
static pvr_txr_residency_slot_t slot;
static dotr_duel_small_card_key_t key;
static dotr_duel_field_card_media_t owner;
static unsigned stalled, corrupt, deny, reads, uploads, aborts, staged;
static void *target;

int *__errno(void) { static int value; return &value; }
void *aligned_alloc(size_t align, size_t bytes) {
    CHECK(align == 32 && bytes <= sizeof(scratch));
    if(refuse_growth && bytes == sizeof(scratch)) return NULL;
    if(bytes == sizeof(details)) {
        live += bytes;
        if(live > peak) peak = live;
        return details;
    }
    CHECK(bytes == 18528 || bytes == sizeof(scratch));
    live += bytes;
    if(live > peak) peak = live;
    return scratch;
}
void free(void *p) {
    if(!p || p == &slot || p == &surface || p == &key) return;
    CHECK(p == scratch || p == details);
    live -= p == scratch ? owner.scratch_bytes : sizeof(details);
}

int pvr_txr_residency_destroy(pvr_txr_residency_t *cache) {
    CHECK(cache == &owner.cache && !owner.direct.request);
    if(slot.pin_count) { errno = EBUSY; return -1; }
    return 0;
}

int pvr_txr_residency_reserve(pvr_txr_residency_t *cache, uint32_t id,
                              pvr_txr_residency_handle_t *h, pvr_txr_surface_t **out) {
    CHECK(cache == &owner.cache);
    if(slot.pin_count) { errno = EBUSY; return -1; }
    slot.identifier = id;
    slot.state = PVR_TXR_RESIDENCY_LOADING;
    slot.pin_count = 1;
    *h = (pvr_txr_residency_handle_t){.generation = ++slot.generation};
    *out = &surface;
    return 0;
}
int pvr_txr_residency_publish(pvr_txr_residency_t *c, pvr_txr_residency_handle_t h) {
    CHECK(slot.state == PVR_TXR_RESIDENCY_LOADING && h.generation == slot.generation);
    CHECK(!owner.direct.request && c == &owner.cache);
    if(deny) { errno = EIO; return -1; }
    slot.state = PVR_TXR_RESIDENCY_READY;
    return 0;
}
int pvr_txr_residency_abort(pvr_txr_residency_t *c, pvr_txr_residency_handle_t h) {
    CHECK(slot.state == PVR_TXR_RESIDENCY_LOADING && h.generation == slot.generation);
    CHECK(!owner.direct.request && c == &owner.cache);
    ++aborts;
    slot.state = PVR_TXR_RESIDENCY_EMPTY;
    slot.pin_count = 0;
    return 0;
}
int pvr_txr_residency_unpin(pvr_txr_residency_t *c, pvr_txr_residency_handle_t h) {
    CHECK(c == &owner.cache && h.generation == slot.generation && slot.pin_count == 1);
    --slot.pin_count;
    return 0;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t bytes,
                               size_t offset, void *dest, size_t count, size_t capacity) {
    CHECK(!strcmp(path, "/cd/UI/DUELFLD.PVR") && bytes == sizeof(pack));
    CHECK(!r->request && dest == texture && count == sizeof(texture) && capacity == count);
    CHECK(slot.state == PVR_TXR_RESIDENCY_LOADING && slot.pin_count == 1);
    CHECK(offset <= sizeof(pack) - count && offset % count == 0);
    *r = (dotr_vram_read_t){.request = pack + offset, .destination = dest, .bytes = count};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(!verify && r->request && slot.pin_count == 1);
    if(stalled) return -EAGAIN;
    int result = r->cancelled ? -ECANCELED : 0;
    memcpy(texture, r->request, sizeof(texture));
    if(corrupt) texture[0] ^= 1;
    *r = (dotr_vram_read_t){0};
    return result;
}

static int verify(const void *ptr, size_t bytes, const uint8_t digest[32]) { return 1; }
int dotr_model_begin(dotr_model_reader_t *r, const char *path, uint32_t bytes,
                     const dotr_model_extent_t *extent, void *dest, size_t size,
                     dotr_model_verify_t check, uint32_t *ticket) {
    target_bytes = extent->logical_bytes;
    CHECK(target_bytes <= size);
    if(!strcmp(path, "UI/DUELFLD.PVR")) {
        CHECK(size == sizeof(texture));
        memcpy(dest, pack + extent->offset, size);
    } else {
        CHECK(!strcmp(path, "UI/DUELLARG.PVR"));
        memset(dest, 0x42, target_bytes);
    }
    target = dest;
    *ticket = ++staged;
    return 0;
}
int dotr_model_poll(dotr_model_reader_t *r, uint32_t id) { return 0; }
int dotr_model_acquire(dotr_model_reader_t *r, uint32_t id, const void **data, size_t *n) {
    *data = target; *n = target_bytes; return 0;
}
int dotr_model_release(dotr_model_reader_t *r, uint32_t id) { return 0; }
int dotr_model_cancel(dotr_model_reader_t *r, uint32_t id) { return 0; }
int dotr_model_discard(dotr_model_reader_t *r, uint32_t id) { return 0; }
int pvr_txr_surface_upload(const pvr_txr_surface_t *s, const void *data, size_t size, pvr_txr_transfer_t type) {
    CHECK(type == PVR_TXR_TRANSFER_DMA && s == &surface && size == sizeof(texture));
    memcpy(texture, data, size);
    ++uploads;
    return 0;
}

static int prepare(const dotr_duel_card_material_t *m) {
    dotr_duel_small_card_key_t k = dotr_duel_card_make_key(m, 4, m->picture);
    return dotr_duel_field_card_prepare(&owner, &k, m, true, verify);
}
__attribute__((noinline,used)) void field_card_result(void) { __asm__ volatile(""); }
int main(void) {
    surface.vram = (void *)texture;
    surface.width = DOTR_FIELD_CARD_WIDTH;
    surface.height = DOTR_FIELD_CARD_HEIGHT;
    surface.format = PVR_TXR_SURFACE_ARGB1555;
    surface.byte_size = surface.capacity = sizeof(texture);
    CHECK(dotr_duel_field_base_step(&owner.direct, &surface, 12) == -EINVAL && !owner.direct.request);
    owner.open = true;
    owner.session = 1;
    owner.cache.slots = &slot;
    owner.cache.surfaces = &surface;
    owner.cache.slot_count = 1;
    owner.keys = &key;
    dotr_duel_card_material_t m = {.large = true};
    dotr_duel_small_card_loan_t loan = {0};
    for(unsigned role = 7; role <= 11; ++role) {
        m.face = role == 7 ? DOTR_CARD_BLANK : role < 10 ? DOTR_CARD_CONCEALED : DOTR_CARD_BACK;
        m.skin = role < 10 ? role : role - 2;
        memcpy(reference, pack + duel_field_ranges[duel_field_roles[role]].offset, sizeof(reference));
        CHECK(!dotr_duel_field_card_finish(reference, DOTR_FIELD_CARD_WORDS, &m, NULL, NULL));
        CHECK(prepare(&m) == -EAGAIN && !owner.buffers && !owner.scratch && owner.direct.request);
        CHECK(dotr_duel_field_card_hand_canvas(&owner) == -EBUSY);
        CHECK(dotr_duel_field_card_publish(&owner, &m, NULL, &loan) < 0 && !loan.surface);
        stalled = 1;
        CHECK(prepare(&m) == -EAGAIN && !owner.base_ready);
        stalled = 0;
        CHECK(!prepare(&m) && !prepare(&m));
        CHECK(!dotr_duel_field_card_publish(&owner, &m, NULL, &loan));
        CHECK(!memcmp(reference, texture, sizeof(reference)));
        CHECK(loan.surface == &surface && slot.pin_count && !owner.reserved);
        CHECK(prepare(&m) == -EBUSY && !owner.direct.request);
        CHECK(!dotr_duel_field_card_discard(&owner) && slot.pin_count);
        CHECK(!dotr_duel_field_card_release(&owner, &loan));
    }
    CHECK(!uploads && !staged && reads == 5);
    CHECK(prepare(&m) == -EAGAIN);
    m.skin = 8;
    CHECK(prepare(&m) == -EBUSY);
    stalled = 1;
    CHECK(dotr_duel_field_card_discard(&owner) == -EAGAIN && owner.direct.cancelled);
    CHECK(!aborts && slot.pin_count);
    stalled = 0;
    CHECK(!dotr_duel_field_card_discard(&owner) && aborts == 1 && !slot.pin_count);
    corrupt = 1;
    CHECK(prepare(&m) == -EAGAIN && prepare(&m) == -EBADMSG);
    CHECK(aborts == 2 && !slot.pin_count && !owner.base_ready);
    corrupt = 0;
    deny = 1;
    CHECK(prepare(&m) == -EAGAIN && !prepare(&m));
    CHECK(dotr_duel_field_card_publish(&owner, &m, NULL, &loan) == -EIO);
    CHECK(aborts == 3 && !slot.pin_count && !loan.surface);
    CHECK(!dotr_duel_field_card_discard(&owner));
    deny = 0;
    m.tint_mode = 1;
    m.tint[3] = 128;
    memcpy(reference, pack + duel_field_ranges[duel_field_roles[10]].offset, sizeof(reference));
    CHECK(!dotr_duel_field_card_finish(reference, DOTR_FIELD_CARD_WORDS, &m, NULL, NULL));
    CHECK(!prepare(&m) && !owner.buffers && !owner.direct.request && live == 18528);
    CHECK(!dotr_duel_field_card_publish(&owner, &m, NULL, &loan));
    CHECK(!memcmp(reference, texture, sizeof(reference)) && staged == 1 && uploads == 1 && reads == 8);
    CHECK(!dotr_duel_field_card_release(&owner, &loan));
    m = (dotr_duel_card_material_t){.large=true, .face=DOTR_CARD_FACE, .skin=0,
                                   .name=320, .show_stats=true, .level=1};
    const dotr_duel_card_art_view_t art = {pack, DOTR_CARD_ART_BYTES, 0};
    CHECK(!prepare(&m) && staged == 5 && live == 32320);
    CHECK(dotr_duel_field_card_hand_canvas(&owner) == -EBUSY);
    CHECK(!dotr_duel_field_card_publish(&owner, &m, &art, &loan));
    memcpy(reference, texture, sizeof(reference));
    refuse_growth = 1;
    CHECK(dotr_duel_field_card_hand_canvas(&owner) == -ENOMEM && !owner.scratch);
    CHECK(owner.badges_ready && owner.digits_ready && live == sizeof(details));
    refuse_growth = 0;
    CHECK(!dotr_duel_field_card_hand_canvas(&owner) && owner.scratch_bytes == sizeof(scratch));
    const dotr_duel_card_material_t small = {.face=DOTR_CARD_CONCEALED, .skin=8};
    static const uint16_t palette[256] = {[0xab]=0x8234};
    const dotr_duel_card_skin_view_t skin = {owner.scratch, palette, small.face, small.skin};
    memset(owner.scratch, 0xab, DOTR_CARD_SKIN_BYTES);
    CHECK(!dotr_duel_small_card_canvas((uint16_t *)owner.scratch, DOTR_SMALL_CARD_WORDS,
                                      &small, &skin, NULL));
    CHECK(((uint16_t *)owner.scratch)[DOTR_SMALL_CARD_WORDS-1] == 0x8234);
    CHECK(!memcmp(texture, reference, sizeof(texture)) && slot.pin_count == 1);
    CHECK(!dotr_duel_field_card_release(&owner, &loan));
    CHECK(!prepare(&m) && staged == 7 && peak == 79328);
    CHECK(!dotr_duel_field_card_publish(&owner, &m, &art, &loan));
    CHECK(!memcmp(texture, reference, sizeof(texture)) && uploads == 3);
    CHECK(dotr_duel_field_card_close(&owner) == -EAGAIN && owner.open && !owner.scratch);
    CHECK(!dotr_duel_field_card_release(&owner, &loan));
    CHECK(!dotr_duel_field_card_close(&owner) && !owner.open && !live);
    CHECK(!dotr_duel_field_card_hand_canvas(&owner) && live == sizeof(scratch));
    CHECK(!dotr_duel_field_card_close(&owner) && !live);
    field_card_result();
    return !!failures;
}
