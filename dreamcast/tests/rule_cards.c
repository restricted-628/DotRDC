/* Real hand-rule capture and frame preparation, controlled node and media endpoints. */
#include "practice_card_frame.h"
#include <errno.h>

volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if(!(x)) ++failures; } while(0)
static unsigned begins, polls, releases, ordinal;
static int projected = 1;
static dotr_practice_card_frame_t frame;
static dotr_practice_card_bank_t bank;
static dotr_duel_hand_media_t media;
static dotr_gallery_cache_t cache;
static dotr_gallery_queue_t pictures = { .cache = &cache };
static _Alignas(32) unsigned char packets[256];

int Ta_LkPrim_DrawCard(void *, int, float *);
int dotr_duel_card_world(void *node, int shadow) { CHECK(shadow == 1); return 1; }
int dotr_duel_card_screen(void *node, int large, float x, float y) {
    CHECK(!large && x == 42 && y == 8);
    return 0;
}
int dotr_duel_capture_rule_card(const void *source, const void *node, dotr_duel_card_draw_t *out) {
    if(projected == 1) {
        *out = (dotr_duel_card_draw_t){.count = 3, .material.picture = (uintptr_t)source};
        out->corners[2].argb = 0x55112233;
    }
    return projected;
}
int64_t SzGame_GetMode(int which) { return 1; }
int SzModel_GetDrawFlag(int slot) { return 1; }
int dotr_duel_capture_leader_layer(dotr_duel_leader_layer_t *out) { return 0; }
int dotr_duel_capture_hand_draw(dotr_duel_hand_draw_t *out) {
    out->count=2;
    for(unsigned i=0;i<2;++i)
        out->cards[i]=(dotr_duel_card_draw_t){.count=4,.material.picture=34+i,
            .material.large=i,.mode=DOTR_CARD_HAND_FOREGROUND};
    return 0;
}
int dotr_duel_capture_card_requests(dotr_duel_card_draw_t *cards, unsigned capacity, unsigned *count) {
    CHECK(capacity == DOTR_CARD_REQUEST_COUNT);
    for(unsigned i = 0; i < capacity; ++i)
        cards[i].material.picture = i + 2;
    *count = capacity;
    return 0;
}
int dotr_gallery_acquire(dotr_gallery_cache_t *g, unsigned row, dotr_gallery_row_t *out) { return -EINVAL; }
int dotr_gallery_release(dotr_gallery_cache_t *g, uint32_t ticket) { return -EINVAL; }
int dotr_duel_leader_append(const dotr_duel_leader_material_t *m, const dotr_duel_leader_layer_t *l,
                            const dotr_model_view_t *v, void *p, size_t cap, size_t *used) { return -EINVAL; }
int dotr_duel_card_bind_effect(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *s,
                               bool large, enum dotr_duel_card_draw_mode mode) { return -EINVAL; }
int dotr_duel_hand_media_begin(dotr_duel_hand_media_t *m, const dotr_duel_hand_draw_t *draw,
                               const uint16_t rows[DOTR_HAND_CARD_COUNT], uint32_t gen,
                               void *p, size_t cap, size_t used) {
    ++begins;
    for(unsigned i = 0; i < draw->count; ++i, ++ordinal) {
        CHECK(rows[i] == ordinal && draw->cards[i].material.picture == ordinal);
        CHECK(draw->cards[i].mode == (ordinal < 2 ? DOTR_CARD_EFFECT_DRAW :
              ordinal < 34 ? DOTR_CARD_BOARD_DRAW : DOTR_CARD_HAND_FOREGROUND));
        CHECK(draw->cards[i].material.large == (ordinal==35));
    }
    return 0;
}
int dotr_duel_hand_media_poll(dotr_duel_hand_media_t *m, uint32_t medium,
                              const dotr_duel_card_skin_view_t backs[2],
                              dotr_duel_hand_frame_t *out, size_t *written) {
    if(++polls == 1) return -EAGAIN;
    *written += 32;
    return 0;
}
int dotr_duel_hand_media_release(dotr_duel_hand_media_t *m, dotr_duel_hand_frame_t *loan) {
    ++releases;
    return 0;
}
__attribute__((noinline)) void rules_result(void) { __asm__ volatile(""); }
int main(void) {
    unsigned node[40] = {0};
    float xy[] = {42, 8};
    dotr_model_view_t view = {0};
    size_t used = 0;
    media.pictures = &pictures;
    media.medium = 1;
    media.field.open = true;
    dotr_rule_cards_begin_tick();
    CHECK(dotr_rule_cards_snapshot(NULL) == -EINVAL);
    projected = 0;
    CHECK(!Ta_LkPrim_DrawCard(node, 128, NULL));
    CHECK(!dotr_rule_cards_snapshot(frame.requests));
    projected = 1;
    CHECK(!Ta_LkPrim_DrawCard(node, 64, xy));
    node[0x90/4] = 1;
    CHECK(!Ta_LkPrim_DrawCard(node, 128, NULL));
    node[0x90/4] = 99;
    CHECK(dotr_rule_cards_snapshot(frame.requests) == 2);
    CHECK(frame.requests[0].corners[2].argb == 0x80112233);
    CHECK(frame.requests[1].corners[2].argb == 0xff112233);
    CHECK(frame.requests[1].corners[2].reciprocal_w == 0xffffff * 0x1p-24f);
    CHECK(!dotr_practice_cards_capture(&frame, &bank, &media, NULL, &view, 1, 1,
                                        packets, sizeof(packets), 0));
    CHECK(frame.requests_count == 34);
    CHECK(dotr_practice_cards_prepare(&frame, 1, NULL, &used) == -EAGAIN);
    CHECK(begins == 1 && !bank.count && !releases);
    CHECK(Ta_LkPrim_DrawCard(node, 0, NULL) == -ENOSPC);
    CHECK(dotr_rule_cards_snapshot(frame.requests) == -ENOSPC);
    dotr_rule_cards_begin_tick();
    CHECK(!dotr_practice_cards_prepare(&frame, 1, NULL, &used));
    CHECK(begins == 7 && polls == 8 && ordinal == 36 && used == 224 && !releases);
    CHECK(!dotr_practice_card_bank_retire(&bank) && releases == 7);
    projected = -EBADMSG;
    CHECK(Ta_LkPrim_DrawCard(node, 0, NULL) == -EBADMSG);
    CHECK(dotr_rule_cards_snapshot(frame.requests) == -EBADMSG);
    dotr_rule_cards_begin_tick();
    CHECK(!dotr_rule_cards_snapshot(frame.requests));
    rules_result();
    return failures != 0;
}
