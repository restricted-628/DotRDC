/* Exercise the real deck/trade dispatchers, key functions and game-owned sort.
 * Only input storage and the two selected table entries are fixture-owned. */
#include "common.h"

DuelStateBytes duelState;
__asm__(".global _D_00317B68\n.set _D_00317B68,_duelState+0x6d8\n"
        ".global _D_00317B6C\n.set _D_00317B6C,_duelState+0x6dc");
s32 (*sortCompareFuncs[11])(s32,s32) = {
    [1] = (s32 (*)(s32,s32))lSzDuel_NameCmp,
    [10] = (s32 (*)(s32,s32))lSzDuel_NumberCmp,
};

static u16 trunk[856], other[856], deck[42], names[854];
volatile unsigned cases, failures;
#define CHECK(test) do { ++cases; if (!(test)) ++failures; } while (0)
void sort_result(void) {}

int main(void) {
    unsigned i;
    u16 *order = names;
    __builtin_memcpy(duelState.b + 0x6d4, &order, sizeof(order));
    for (i = 0; i < 854; ++i) names[i] = 5; /* deliberate distinct equal keys */
    trunk[0] = trunk[855] = other[0] = other[855] = 0xf00d;
    deck[0] = deck[41] = 0xcafe;
    for (i = 0; i < 854; ++i) trunk[i + 1] = i;
    for (i = 0; i < 40; ++i) deck[i + 1] = i;
    D_00317B68 = (s32)(trunk+1); D_00317B6C = (s32)deck;
    for (i = 0; i < 6; ++i) duelState.b[0xcb6+i] = 1;
    lSzDuel_SortDeck();
    lSzDuel_SortBag();
    /* The original median-of-three selects its last argument on equality.
     * Only the initial pivot exchange moves distinct equal-key card IDs. */
    for (i = 0; i < 40; ++i) CHECK(deck[i+1] == (i == 0 ? 39 : i == 39 ? 0 : i));
    for (i = 0; i < 854; ++i) CHECK(trunk[i+1] == (i == 0 ? 853 : i == 853 ? 0 : i));
    CHECK(deck[0] == 0xcafe && deck[41] == 0xcafe);

    /* Side zero: repeated name key skipped, then card number resolves ties.
     * Side one: number only. Both handle duplicate IDs and 999 empty slots. */
    for (i = 0; i < 854; ++i) {
        trunk[i+1] = i % 2 ? 999 : (852-i)/2;
        other[i+1] = (853-i)/2;
    }
    D_00317B6C = (s32)(other+1);
    duelState.b[0xcb8] = 10;
    for (i = 0; i < 3; ++i) duelState.b[0xcb9+i] = 10;
    lSzDuel_SortTrade(0);
    CHECK(duelState.b[0xd5c] == 0);
    for (i = 0; i < 854; ++i) {
        CHECK(trunk[i+1] == (i < 427 ? i : 999));
        CHECK(other[i+1] == (853-i)/2);
    }
    lSzDuel_SortTrade(1);
    CHECK(duelState.b[0xd5c] == 1);
    for (i = 0; i < 854; ++i) CHECK(other[i+1] == i/2);
    CHECK(trunk[0] == 0xf00d && trunk[855] == 0xf00d);
    CHECK(other[0] == 0xf00d && other[855] == 0xf00d);
    sort_result();
    return failures != 0;
}
