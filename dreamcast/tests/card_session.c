/* Exercise the exported SH-4 session ABI, not a substituted packet writer. */
#include "practice_afterimage.h"
#include <errno.h>
#include <stdint.h>

volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if(!(x)) ++failures; } while(0)
unsigned char duelState[0xe00];
void SzDuel_StartCardSession(void);
void SzDuel_SetupCard(void *, void *);
void SzDuel_DrawCard(int);
void SzDuel_FinishCardSession(void);
void dotr_duel_effect_card_session(void);
int64_t SzGame_GetMode(int which) { return 1; }
int RhBase_GetScreenCenter(int *x, int *y) { *x = *y = 2048; return 1; }
int dotr_rhview_card_lens(dotr_card_lens_t *lens) {
    *lens = (dotr_card_lens_t){200, 200, 320, 240};
    return 1;
}
int SzGame_GetMenuNum(int i) { return 0; }
void *SzDuel_GetMapInfo(int x, int y) { return NULL; }
uint8_t SzDuel_GetPlayer(int player) { return 0; }
int SzPad_Check(int pad, int mode, int bits) { return 0; }
int Ta_IsUnitHide(int id, int side) { return 0; }
int Ta_IsUnitControl(int side, int id) { return 0; }
int SzData_ExchSpecial(int i, int j) { return -1; }
int SzDuel_GetMsgName(int i) { return i; }
int SzDuel_Kind2Attr(int i, int j) { return j; }
int SzDuel_GetUnitLevel2(void *p, int i) { return 1; }
void *SzDuel_GetUnitConstEffect2(void *p, int i) { return NULL; }
int SzDuel_GetUnitAP2(void *p, int i) { return 0; }
int SzDuel_GetUnitDP2(void *p, int i) { return 0; }
int Ta_GetParamOfs(int p, int a, int b, int f) { return 0; }
__attribute__((noinline)) void session_result(void) { __asm__ volatile(""); }
__attribute__((noreturn)) void dotr_native_unsupported(const char *s) {
    ++failures;
    session_result();
    for(;;) {}
}
int main(void) {
    static dotr_duel_effect_cards_t cards;
    static dotr_practice_afterimage_t scope;
    static uint32_t pose[40];
    static dotr_card_vertex_t vertex[3];
    for (int bits=0; bits<256; ++bits) {
        duelState[0xd64]=bits;
        duelState[0xc54]=0xff;
        dotr_duel_effect_card_session();
        CHECK(duelState[0xd64]==(bits & ~0x20) && !duelState[0xc54]);
    }
    pose[0x78/4] = (uintptr_t)vertex;
    pose[0x80/4] = 3u << 16;
    for(int i = 0; i < 3; ++i) {
        vertex[i] = (dotr_card_vertex_t){
            .position = {i == 0 ? 10 : 0, i == 1 ? 10 : 0, 200, 1},
            .reserved = {0, 0xfffffe}, .rgba = {128, 128, 128, 128}
        };
    }
    CHECK(!dotr_practice_afterimage_begin(&scope, &cards, 32));
    SzDuel_StartCardSession();
    SzDuel_SetupCard(NULL, pose);
    SzDuel_DrawCard((int)pose);
    for(int i = 0; i < 3; ++i) vertex[i].reserved[1] = 0xffffff;
    SzDuel_DrawCard((int)pose);
    SzDuel_FinishCardSession();
    CHECK(!dotr_practice_afterimage_finish(&scope, 0));
    CHECK(cards.count == 2 && cards.offset == 32);
    CHECK(cards.cards[0].corners[0].reciprocal_w == 0xfffffe * 0x1p-24f);
    CHECK(cards.cards[1].corners[0].reciprocal_w == 0xffffff * 0x1p-24f);
    CHECK(cards.cards[0].mode == DOTR_CARD_EFFECT_DRAW);
    CHECK(__builtin_fabsf(cards.cards[0].corners[0].x - 330) < 0.01f);
    CHECK(__builtin_fabsf(cards.cards[0].corners[1].y - 250) < 0.01f);
    CHECK(cards.cards[0].corners[2].x == 320 && cards.cards[0].corners[2].y == 240);
    CHECK(cards.cards[0].corners[2].argb == 0xffffffffu);
    cards.count = 0;
    CHECK(!dotr_practice_afterimage_begin(&scope, &cards, 0));
    SzDuel_StartCardSession();
    SzDuel_SetupCard(NULL, pose);
    SzDuel_DrawCard((int)pose);
    vertex[2].reserved[1] = 0xfffffe;
    SzDuel_DrawCard((int)pose);
    SzDuel_FinishCardSession();
    CHECK(dotr_practice_afterimage_finish(&scope, 0) == -ERANGE && !cards.count);
    CHECK(!dotr_practice_afterimage_begin(&scope, &cards, 0));
    SzDuel_StartCardSession();
    CHECK(dotr_practice_afterimage_finish(&scope, 0) == -EINVAL);
    CHECK(!dotr_practice_afterimage_begin(&scope, &cards, 0));
    SzDuel_StartCardSession();
    SzDuel_StartCardSession();
    CHECK(dotr_practice_afterimage_finish(&scope, 0) == -EBUSY);
    session_result();
    return failures != 0;
}
