/* Both sides use the actual save records and the trade screen's offer arrays.
   The trade return is the outstanding offers, not the number transferred. */
#include "common.h"

static volatile unsigned cases, failures;
static u8 offers[2][854];
static void expect(int ok) { ++cases; if (!ok) ++failures; }

static void pair(int card, int n0, int n1) {
    offers[0][card] = n0;
    offers[1][card] = n1;
}

__attribute__((noinline)) int trade_result(void) { return failures != 0; }
int main(void) {
    for (unsigned reverse = 0; reverse < 2; ++reverse) {
        SzData_SetRoseFlag(reverse);
        for (int side = 0; side < 2; ++side) {
            u8 *offered = offers[side];
            __builtin_memcpy(duelState.b + 0x6e0 + side*4, &offered, 4);
            __builtin_memset(offered, 0, 854);
            SzData_ClearData(side);
        }
        /* Two offers against one cancel to a single outgoing copy. */
        expect(SzData_AddBag2(0, 17, 111, 37));
        expect(SzData_AddBag2(0, 17, 112, 37));
        expect(SzData_AddBag2(1, 23, 113, 37));
        pair(37, 2, 1);
        /* Distinct last valid card moves the opposite way. */
        expect(SzData_AddBag2(1, 29, 777, 853));
        pair(853, 0, 1);
        /* Full destination and already-owned serial each preserve the offer. */
        expect(SzData_AddBag2(1, 31, 10, 71));
        for (int n = 0; n < 9; ++n) expect(SzData_AddBag2(0, 31, 20+n, 71));
        pair(71, 0, 1);
        expect(SzData_AddBag2(0, 37, 222, 62));
        expect(SzData_AddBag2(1, 37, 222, 62));
        pair(62, 1, 0);

        expect(lSzDuel_TradeDo() == 2);
        expect(!offers[0][37] && !offers[1][37] && !offers[1][853]);
        expect(offers[0][62] == 1 && offers[1][71] == 1);
        expect(SzData_GetBagCount(0, 37, 3) == 1 && SzData_GetBagCount(1, 37, 3) == 2);
        expect(!SzData_CheckDup(0, 17, 111, 37) && SzData_CheckDup(1, 17, 111, 37));
        expect(SzData_CheckDup(0, 17, 112, 37) && SzData_CheckDup(1, 23, 113, 37));
        expect(SzData_CheckDup(0, 29, 777, 853) && !SzData_CheckDup(1, 29, 777, 853));
        expect(SzData_GetBagCount(0, 71, 3) == 9 && SzData_GetBagCount(1, 71, 3) == 1);
        expect(SzData_GetBagCount(0, 62, 3) == 1 && SzData_GetBagCount(1, 62, 3) == 1);
        expect(lSzDuel_TradeDo() == 2);  /* retry cannot duplicate either successful copy */
    }
    return trade_result();
}
