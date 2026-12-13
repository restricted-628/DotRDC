#include "common.h"
#include "dreamcast/duel_setup.h"
#include "dreamcast/trade_frame.h"

extern u8 gSzDuel_MapData[][7][7];
static volatile unsigned cases, failures, first_bad;
static u8 offers[2][854];
static u16 lists[2][854];
int dotr_pad_gallery_held(int port) { return port == 1; }
#define expect(ok) do { ++cases; if (!(ok)) { ++failures; if (!first_bad) first_bad = __LINE__; } } while (0)

static void editor(void) {
    dotr_editor_frame_t f = {0};
    for (unsigned i = 0; i < 49; ++i) boardSquares[i/7][i%7].field = i%10;
    for (unsigned n = 0; n < 49; ++n) {
        dotr_custom_duel[0x8f] = n%7;
        dotr_custom_duel[0x90] = n/7;
        expect(!dotr_editor_capture(&f));
        expect(f.selected == n%10 && duelState.s.depth == 0xfffff8);
        for (unsigned i = 0; i < 49; ++i) {
            MapInfo *cell = &boardSquares[i/7][i%7];
            expect(!!cell->TargetSelectionHighlight == (i/7 == n/7 || i%7 == n%7));
            expect(!__builtin_memcmp(&cell->Highlight, f.highlight_bgra[i], 4));
        }
        for (unsigned i = 0; i < 10; ++i) {
            unsigned count = i < 9 ? 5 : 4;
            expect(f.grid.count[i] == count && f.grid.width[i] == count*84/49);
        }
    }
    dotr_editor_frame_t old = f;
    dotr_custom_duel[0x8f] = 7;
    expect(dotr_editor_capture(&f) < 0 && !__builtin_memcmp(&f, &old, sizeof(f)));
    dotr_custom_duel[0x8f] = 0;
    boardSquares[6][6].field = 10;
    expect(dotr_editor_capture(&f) < 0 && !__builtin_memcmp(&f, &old, sizeof(f)));
}

static void custom(void) {
    dotr_custom_frame_t f = {0};
    u8 *work = dotr_custom_duel;
    work[2] = 0x40;
    work[0x8a] = 34;
    u16 keys[34];
    for (unsigned i = 0; i < 34; ++i) {
        if (i < 24) keys[i] = 0x200 + i;
        else {
            unsigned side = (i-24)/5, index = (i-24)%5;
            keys[i] = (side << 8) | index;
            __builtin_memset((u8 *)SzData_GetData(side) + 0xfea3 + index*49, i-24, 49);
        }
    }
    __builtin_memcpy(work+0x18, keys, sizeof(keys));
    for (unsigned i = 0; i < 34; ++i) {
        work[0x89] = (i+32)%34;
        expect(!dotr_custom_capture(&f) && f.choose_map && !f.edit_map);
        expect(f.choices[2] == keys[i]);
        for (unsigned k = 0; k < 49; ++k)
            expect(f.preview.field[k] == (i < 24 ? gSzDuel_MapData[i+22][k/7][k%7] : i-24));
    }
    work[0x8a] = 35;
    expect(dotr_custom_capture(&f) < 0);
    work[2] = 0;
    work[3] = 0x17;
    work[0x8c] = 4;
    work[0x8d] = 5;
    expect(!dotr_custom_capture(&f) && f.edit_map && f.choices[2] == 0x101 && f.preview.width[6] == 84);
    work[0x8d] = 0;
    expect(dotr_custom_capture(&f) < 0);
}

static void trade(void) {
    dotr_trade_frame_t f = {0};
    DuelState *d = &duelState.s;
    for (unsigned i = 0; i < 2; ++i) {
        u8 *offer = offers[i];
        __builtin_memcpy(duelState.b+0x6e0+4*i, &offer, 4);
        d->pstate[i] = 1;
        d->pstate[i+2] = i*2;
        for (unsigned k = 849; k < 854; ++k) lists[i][k] = 999;
        lists[i][853] = 37;
    }
    d->trunkList = lists[0]; d->deckList = lists[1];
    d->trunkTop = d->deckTop = 849;
    d->trunkCount = d->deckCount = 854;
    d->trunkRow = d->deckRow = 4;
    d->scroll = d->scrollTo = 320;
    offers[0][37] = 1;
    expect(SzData_AddBag2(0, 17, 111, 37));
    expect(!dotr_trade_capture(&f));
    expect(f.lists[0].rows[4].available == 1 && f.lists[1].rows[4].offered == 1);
    expect(f.lists[0].detail_x == 320 && f.lists[1].detail_x == -320 && f.lists[1].detail_alpha == 64);
    expect(f.prompts.ports[1].shortcuts && !f.prompts.ports[0].shortcuts);
    lists[0][853] = 999; offers[0][37] = 0;
    expect(f.lists[0].rows[4].card == 37 && f.lists[1].rows[4].offered == 1);
    d->pstate[0] = 6; d->pstate[1] = 8;
    expect(!dotr_trade_capture(&f) && f.confirm && f.notice && f.lists[0].ready);
    lists[1][849] = 900;
    expect(dotr_trade_capture(&f) < 0 && f.lists[1].rows[0].card == 999);
    d->deckTop = 850;
    expect(dotr_trade_capture(&f) < 0);
}

__attribute__((noinline)) int setup_result(void) { return failures != 0; }
int main(void) {
    SzData_SetRoseFlag(0);
    SzData_ClearData(0);
    SzData_ClearData(1);
    editor();
    custom();
    trade();
    return setup_result();
}
