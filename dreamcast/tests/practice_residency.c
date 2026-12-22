/* Use the SDK slot allocator, layout and pin checks. No pixels or device
 * transfers: this test only models simultaneously live texture identities. */
#include "practice_world.h"
#include <errno.h>

static volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static size_t bytes;
static unsigned released;
int *__errno(void) { static int error; return &error; }
int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t size) {
    uintptr_t base = PVR_RAM_INT_BASE + bytes;
    bytes += size;
    return (pvr_ptr_t)base;
}
void pvr_mem_free(pvr_ptr_t p) { CHECK(p); ++released; }
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(!s->owns_vram); }

static void fill(pvr_txr_residency_t *cache, unsigned first, unsigned count,
                 pvr_txr_residency_handle_t *handles) {
    for(unsigned i=0; i<count; ++i) {
        pvr_txr_surface_t *surface;
        CHECK(!pvr_txr_residency_reserve(cache, first+i, handles+i, &surface));
        CHECK(!pvr_txr_residency_publish(cache, handles[i]));
    }
}

__attribute__((noinline)) void residency_done(void) { __asm__ volatile(""); }
int main(void) {
    static dotr_duel_small_card_cache_t hand;
    static pvr_txr_residency_t field;
    static pvr_txr_residency_slot_t slots[DOTR_PRACTICE_FIELD_SLOTS];
    static pvr_txr_surface_t surfaces[DOTR_PRACTICE_FIELD_SLOTS];
    pvr_txr_surface_t prototype, *surface;
    pvr_txr_residency_handle_t small[16], old[20], next[20], extra;
    CHECK(!dotr_duel_small_card_cache_open(&hand, DOTR_PRACTICE_HAND_SLOTS));
    CHECK(!pvr_txr_surface_init(&prototype, DOTR_FIELD_CARD_WIDTH, DOTR_FIELD_CARD_HEIGHT,
                                PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false));
    CHECK(!pvr_txr_residency_init(&field, slots, surfaces, DOTR_PRACTICE_FIELD_SLOTS, &prototype));
    CHECK(bytes == 1376 * 1024);
    fill(&hand.cache, 1, 16, small);
    fill(&field, 1, 20, old);
    /* Two replacements, eighteen hits and no eviction of the old frame. */
    for(unsigned i=0; i<18; ++i) {
        CHECK(!pvr_txr_residency_acquire(&field, i+3, next+i, &surface));
        CHECK(surface == surfaces+old[i+2].slot);
    }
    fill(&field, 21, 2, next+18);
    CHECK(pvr_txr_residency_reserve(&field, 23, &extra, &surface)<0 && errno==EBUSY);
    CHECK(pvr_txr_residency_destroy(&field)<0 && errno==EBUSY);
    for(unsigned i=0; i<20; ++i)
        CHECK(!pvr_txr_residency_unpin(&field, old[i]));
    fill(&field, 23, 1, &extra);
    CHECK(pvr_txr_residency_unpin(&field, old[0])<0 && errno==ESTALE);
    CHECK(!pvr_txr_residency_unpin(&field, extra));
    for(unsigned i=0; i<20; ++i)
        CHECK(!pvr_txr_residency_unpin(&field, next[i]));
    for(unsigned i=0; i<16; ++i)
        CHECK(!pvr_txr_residency_unpin(&hand.cache, small[i]));
    CHECK(!pvr_txr_residency_destroy(&field));
    CHECK(!dotr_duel_small_card_cache_close(&hand) && released==2);
    residency_done();
    return errors != 0;
}
