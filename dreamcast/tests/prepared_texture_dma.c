/* Exercise the production band uploader and publication boundary. Only the
 * composer, PVR transfer and residency endpoints are controlled. */
#include "../graphics/duel_large_card_upload.h"
#include <errno.h>

volatile unsigned checks, failures;
#define CHECK(v) do { ++checks; if (!(v)) ++failures; } while (0)
static _Alignas(32) uint16_t tiles[DOTR_LARGE_CARD_BAND_WORDS];
static pvr_txr_residency_t cache;
static pvr_txr_surface_t surface;
static unsigned writes, band_index, part, refuse, published;
int *__errno(void) { static int value; return &value; }

int dotr_duel_large_card_band(uint16_t *dst, size_t words, unsigned band, const uint8_t *indices,
                              size_t bytes, const uint16_t palette[256], const dotr_duel_card_material_t *material,
                              const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail,
                              size_t offsets[2]) {
    (void)indices; (void)bytes; (void)palette; (void)material; (void)art; (void)detail;
    CHECK(dst == tiles && words == DOTR_LARGE_CARD_BAND_WORDS && band == band_index);
    part = 0;
    offsets[0] = 2 * band * DOTR_LARGE_CARD_TILE_BYTES;
    offsets[1] = offsets[0] + DOTR_LARGE_CARD_TILE_BYTES;
    return 0;
}
int pvr_txr_surface_upload_part(const pvr_txr_surface_t *target, size_t offset, const void *src,
                                size_t bytes, pvr_txr_transfer_t method) {
    CHECK(target == &surface && method == PVR_TXR_TRANSFER_DMA);
    CHECK(bytes == DOTR_LARGE_CARD_TILE_BYTES && src == (const uint8_t *)tiles + part * bytes);
    CHECK(offset == (2 * band_index + part) * bytes && !((offset | bytes | (uintptr_t)src) & 31));
    ++part; ++writes;
    if (part == 2 && refuse) { errno = EIO; return -1; }
    return 0;
}
int pvr_txr_residency_publish(pvr_txr_residency_t *r, pvr_txr_residency_handle_t h) {
    CHECK(r == &cache && h.generation == 7 && band_index == DOTR_LARGE_CARD_BANDS);
    ++published; return 0;
}
__attribute__((noinline,used)) void dma_result(void) { __asm__ volatile(""); }
int main(void) {
    dotr_duel_large_card_upload_t u = {.cache = &cache, .surface = &surface, .handle = {.generation = 7}};
    pvr_txr_residency_handle_t h = {0};
    const pvr_txr_surface_t *out = NULL;
    CHECK(dotr_duel_large_card_upload_band(&u, 0, tiles + 1, DOTR_LARGE_CARD_BAND_WORDS, NULL, 0, NULL, NULL, NULL) == -EINVAL && !writes);
    refuse = 1;
    CHECK(dotr_duel_large_card_upload_band(&u, 0, tiles, DOTR_LARGE_CARD_BAND_WORDS, NULL, 0, NULL, NULL, NULL) == -EIO);
    CHECK(writes == 2 && u.next_band == 0 && u.surface == &surface);
    refuse = 0;
    for (; band_index < DOTR_LARGE_CARD_BANDS; ++band_index) {
        CHECK(dotr_duel_large_card_upload_publish(&u, &h, &out) == -EAGAIN && !out && !published);
        CHECK(dotr_duel_large_card_upload_band(&u, band_index, tiles, DOTR_LARGE_CARD_BAND_WORDS,
                                               NULL, 0, NULL, NULL, NULL) == 0);
    }
    CHECK(dotr_duel_large_card_upload_publish(&u, &h, &out) == 0 && published == 1);
    CHECK(out == &surface && h.generation == 7 && u.cache == NULL);
    dma_result(); return !!failures;
}
