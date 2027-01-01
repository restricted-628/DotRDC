/* The duel screen, part 4 of 12: card trading. */

#include "common.h"

#include "dreamcast/gallery_selection.h"
#include "dreamcast/maple_controls.h"
#include "dreamcast/trade_frame.h"
#include <errno.h>
/* The row drawer retains old address labels. Use the named definitions'
   SH-4 prototypes, in particular Type2Attr's and DrawRatioX's 64-bit inputs. */
#define func_001DD0E0(card) ((u8 *)SzDuel_GetCardConstInfo(card))
#define func_001B4540 lSzDuel_DrawWindow_Emblem_Pipe
#define func_001B4780 lSzDuel_DrawWindow_Frame_Pipe
#define func_001B65F0 lSzDuel_DrawWindow_ExBoard_Pipe
#define func_001B6EA0 SzDuel_DrawWindow_FontDigit_Pipe
#define func_001B6F70 SzDuel_DrawWindow_Font_Pipe
#define func_001DE020 SzDuel_Kind2Type
#define func_001DE090 SzDuel_Type2Attr
#define func_001DE210 SzDuel_GetMsgName
#define func_001FD680 SzMsg_LoadFont_Pipe
#define func_001FE660 SzMsg_DrawRatioX_Pipe
#define func_001FEAB0 SzMsg_GetInfo
#define func_001FEAF0 SzMsg_Free
#define func_00208D00 ExGetAlphaVal
#define func_0020F290 RhText_SetTextureFlush
#define func_00215D30 SzData_GetRank
#define func_00216920 SzData_IsBagNew
#define func_00216AC0 SzData_GetBagCount
#define TRADE_COLOR(p) ((u8 *)(p))
#define TRADE_RECT_CB ((void (*)(void))SzMsg_DrawRect_Pipe)
#define TRADE_RECT_WORD ((s32)SzMsg_DrawRect_Pipe)
#define TRADE_MEMCARD_PROC(a,b) SzGame_ActMemCardProc()

extern u8 gSzDuel_NameIndex0[];
extern u8 gSzDuel_NameIndex1[];
#pragma opt_propagation off

/* Changing an offer doesn't move inventory. Invalidate the expensive
 * two-profile bag counts on entry and only at the exchange boundary. */
static int trade_inventory[2]={-1,-1};

/* Opens the card trade screen: empties both sides' lists and fills them from the trunks. */
void SzDuel_InitTrade(void) {
    trade_inventory[0]=trade_inventory[1]=-1;
    u8 *state;
    s16 *bag0;
    s16 *bag1;
    s8 *picked0;
    s8 *picked1;
    s32 i;
    s32 result;
    u8 *names;

    state = duelState.b;
    /* the card lists live in the campaign work area, borrowed as scratch */
    bag0 = (s16 *)CAMPAIGN_WORK_ADDR;
    bag1 = (s16 *)(CAMPAIGN_WORK_ADDR + 0x6AC);
    picked0 = (s8 *)(CAMPAIGN_WORK_ADDR + 0xD58);
    picked1 = (s8 *)(CAMPAIGN_WORK_ADDR + 0x10AE);
    result = SzData_GetOption(0, 0);
    duelState.s.depth = 0xFFFFF8;
    if (result != 0) {
        names = gSzDuel_NameIndex1;
    } else {
        names = gSzDuel_NameIndex0;
    }
    *(u8 **)(state + 0x6D4) = names;
    *(s32 *)(state + 0x6D8) = CAMPAIGN_WORK_ADDR;
    *(s32 *)(state + 0x6DC) = CAMPAIGN_WORK_ADDR + 0x6AC;
    *(s32 *)(state + 0x6E0) = CAMPAIGN_WORK_ADDR + 0xD58;
    *(s32 *)(state + 0x6E4) = (s32)picked1;
    i = 0;
    do {
        i += 1;
        *bag0 = 0x3E7;
        *picked0 = 0;
        bag0 += 1;
        picked0 += 1;
    } while (i < 0x356);
    i = 0;
    do {
        i += 1;
        *bag1 = 0x3E7;
        *picked1 = 0;
        bag1 += 1;
        picked1 += 1;
    } while (i < 0x356);
    *(s16 *)(state + 0xC92) = 0;
    *(s16 *)(state + 0xC94) = 0;
    *(s8 *)(state + 0xCB6) = 0;
    *(s8 *)(state + 0xCB7) = 4;
    *(s8 *)(state + 0xCB8) = 0xA;
    *(s8 *)(state + 0xCB9) = 0;
    *(s8 *)(state + 0xCBA) = 4;
    *(s8 *)(state + 0xCBB) = 0xA;
    *(s8 *)(state + 0xCBE) = 1;
    *(s8 *)(state + 0xCBF) = 1;
    *(s8 *)(state + 0xCC0) = 0;
    *(s8 *)(state + 0xCC1) = 0;
    *(s8 *)(state + 0xD5E) = 0;
    *(s8 *)(state + 0xD5F) = 0;
    *(s16 *)(state + 0xC8A) = 0;
    *(s16 *)(state + 0xC8E) = 0;
    *(s16 *)(state + 0xC96) = 0;
    *(s16 *)(state + 0xC98) = 0;
    *(s8 *)(state + 0xCBC) = 0;
    *(s8 *)(state + 0xCBD) = 0;
    lSzDuel_SetupTrade(0);
    lSzDuel_SetupTrade(1);
}
#pragma opt_propagation reset

/* Fills side `side`'s trade list from its trunk and sorts it. */
void lSzDuel_SetupTrade(s32 side) {
    extern s32 SzData_GetBagCount();
    u8 *base;
    s16 *var_s0;
    u8 *var_a0;
    u8 *var_a1;
    s32 i;
    s32 j;
    s32 k;
    s32 var_v0;
    u16 temp_a0;
    u16 *var_s2;
    u16 *var_s3;
    u8 *var_s4;
    u8 temp_v1;

    base = duelState.b;
    if (side != 0) {
        var_s2 = (u16 *)(base + 0xC8E);
    } else {
        var_s2 = (u16 *)(base + 0xC8A);
    }
    if (side != 0) {
        var_s3 = (u16 *)(base + 0xC90);
    } else {
        var_s3 = (u16 *)(base + 0xC8C);
    }
    if (side != 0) {
        var_s0 = *(s16 **)(base + 0x6DC);
    } else {
        var_s0 = *(s16 **)(base + 0x6D8);
    }
    if (side != 0) {
        var_a0 = *(u8 **)(base + 0x6E4);
    } else {
        var_a0 = *(u8 **)(base + 0x6E0);
    }
    if (side != 0) {
        var_a1 = *(u8 **)(base + 0x6E0);
    } else {
        var_a1 = *(u8 **)(base + 0x6E4);
    }
    if (side != 0) {
        var_s4 = base + 0xD5F;
    } else {
        var_s4 = base + 0xD5E;
    }
    *var_s3 = 0;
    temp_v1 = *(u8 *)(side + (s32)base + 0xCC0);
    if (temp_v1 != 2) {
        switch (temp_v1) {
            case 0:
                k = 0;
                do {
                    if (SzData_GetBagCount(side, k, 3) > 0) {
                        *var_s0 = k;
                        *var_s3 = (u16)(*var_s3 + 1);
                    } else {
                        *var_s0 = 0x3E7;
                    }
                    k += 1;
                    var_s0 += 1;
                } while (k < 0x356);
                break;
            case 1:
                j = 0;
                do {
                    if ((s32)*var_a0 > 0) {
                        *var_s0 = j;
                        *var_s3 = (u16)(*var_s3 + 1);
                    } else {
                        *var_s0 = 0x3E7;
                    }
                    j += 1;
                    var_s0 += 1;
                    var_a0 += 1;
                } while (j < 0x356);
                break;
        }
    } else {
        i = 0;
        do {
            if ((s32)*var_a1 > 0) {
                *var_s0 = i;
                *var_s3 = (u16)(*var_s3 + 1);
            } else {
                *var_s0 = 0x3E7;
            }
            i += 1;
            var_s0 += 1;
            var_a1 += 1;
        } while (i < 0x356);
    }
    temp_a0 = *var_s3;
    if ((s32)temp_a0 < (*var_s2 + *var_s4)) {
        var_v0 = temp_a0 - 5;
        *var_s2 = (u16)(var_v0 > 0 ? var_v0 : 0);
    }
    lSzDuel_SortTrade(side);
}

/* Ends the card trade screen (nothing to do). */
void SzDuel_TermTrade(void) {

}

typedef struct {
    s8 axis_0 : 2;
    s8 axis_1 : 2;
    s8 unused : 4;
} MoveFlags_001C2540;

/* Runs one frame of the card trade screen: scrolls the two lists' highlights, then each side's controls. */
void SzDuel_ActTrade(void) {
    extern s32 lSzDuel_ActTradeProc(s32);
    extern u16 D_00318118;
    extern u8 D_003181F3;
    extern MoveFlags_001C2540 D_003181F4;
    u8 *state = duelState.b;
    u8 *state2;
    s32 step;
    s32 clamped;
    s32 wave2;
    s32 var_v0_3;
    s32 wave1;

    if (D_003181F3 != 0) {
        ((MoveFlags_001C2540 *)(state + 0xD64))->axis_0 = 1;
    }
    wave1 = (s32)((MoveFlags_001C2540 *)(state + 0xD64))->axis_0 << 9;
    clamped = *(u16 *)(state + 0xC86);
    wave1 = clamped + wave1;
    clamped = wave1 > 0 ? wave1 : 0;
    if (clamped < 0x8000) {
        wave1 = wave1 > 0 ? wave1 : 0;
    } else {
        wave1 = 0x8000;
    }
    *(u16 *)(state + 0xC86) = (u16)wave1;
    if ((*(u16 *)(state + 0xC86) == 0) || ((s32)*(u16 *)(state + 0xC86) >= 0x8000)) {
        ((MoveFlags_001C2540 *)(state + 0xD64))->axis_0 = -((MoveFlags_001C2540 *)(state + 0xD64))->axis_0;
    }
    state2 = duelState.b;
    step = (s32)D_003181F4.axis_1 << 0xB;
    wave2 = D_00318118 + step;
    if (wave2 > 0) {
        wave2 = *(u16 *)(state2 + 0xC88) + step;
    } else {
        wave2 = 0;
    }
    if (wave2 < 0x8000) {
        wave2 = *(u16 *)(state2 + 0xC88) + step;
        wave2 = wave2 > 0 ? wave2 : 0;
    } else {
        wave2 = 0x8000;
    }
    *(u16 *)(state2 + 0xC88) = (u16)wave2;
    if ((*(u16 *)(state2 + 0xC88) == 0) || ((s32)*(u16 *)(state2 + 0xC88) >= 0x8000)) {
        ((MoveFlags_001C2540 *)(state2 + 0xD64))->axis_1 = -((MoveFlags_001C2540 *)(state2 + 0xD64))->axis_1;
    }
    if ((TRADE_MEMCARD_PROC(state2, state) < 0) && (lSzDuel_ActTradeProc(0) == 0)) {
        lSzDuel_ActTradeProc(1);
    }
}

/* How many cards side `player` has put up for trade. */
static inline s32 count_001C2720(s32 player) {
    u8 *q;
    s32 sum;
    u8 *b = duelState.b;
    s32 i;

    if (player) {
        q = *(u8 **)(b + 0x6E4);
    } else {
        q = *(u8 **)(b + 0x6E0);
    }
    sum = 0;
    for (i = 0; i < 0x356; i++) {
        sum += *q++;
    }
    return sum;
}

/* Runs side `player`'s trade controls: moving through the list, picking cards and amounts, sorting, trading,
   leaving. */
s32 lSzDuel_ActTradeProc(s32 player) {
    u8 *base;
    s32 limit;
    s32 id;
    s32 old;
    s32 oldCursor;
    u16 *list;
    s32 fast;
    s32 delta;
    u16 *timer;
    u8 *counts;
    u16 *scroll;
    u8 *p;
    s32 before;
    u8 *slot;
    u8 *cursor;
    u8 *digits;
    u8 *state;
    u16 *total;

    base = duelState.b;
    if (player) {
        list = *(u16 **)(base + 0x6DC);
    } else {
        list = *(u16 **)(base + 0x6D8);
    }
    if (player) {
        counts = *(u8 **)(base + 0x6E4);
    } else {
        counts = *(u8 **)(base + 0x6E0);
    }
    if (player) {
        digits = base + 0xCB9;
    } else {
        digits = base + 0xCB6;
    }
    if (player) {
        timer = (u16 *)(base + 0xC98);
    } else {
        timer = (u16 *)(base + 0xC96);
    }
    if (player) {
        scroll = (u16 *)(base + 0xC8E);
    } else {
        scroll = (u16 *)(base + 0xC8A);
    }
    if (player) {
        total = (u16 *)(base + 0xC90);
    } else {
        total = (u16 *)(base + 0xC8C);
    }
    if (player) {
        cursor = base + 0xD5F;
    } else {
        cursor = base + 0xD5E;
    }
    state = (u8 *)(player + (s32)base) + 0xCBE;
    if (*state < 4) {
        if (SzPad_Check(player, 1, 0xFFFF)) {
            *timer = 0x5A;
        } else if (*timer != 0) {
            (*timer)--;
        }
    }
    switch (*state) {
    case 0: {
        s16 *slide = (s16 *)((player << 1) + (s32)base + 0xC92);
        *slide = (*slide - 0x2D > 0) ? *slide - 0x2D : 0;
        if (*slide <= 0) {
            *state = 1;
        }
        break;
    }
    case 1:
        id = list[*scroll + *cursor];
        fast = SzPad_Check(player, 1, 0x100) ? 1 : 0;
        oldCursor = *cursor;
        delta = 0;
        if (*total != 0) {
            if (SzPad_Check(player, 2, 0xC)) {
                if (SzPad_Check(player, 2, 4)) {
                    delta = -5;
                } else {
                    delta = 5;
                }
            } else if (SzPad_Check(player, 2, 0x5000)) {
                if (SzPad_Check(player, 2, 0x1000)) {
                    if (*cursor > 0) {
                        (*cursor)--;
                    } else {
                        delta = -1;
                    }
                } else if (*cursor < 4) {
                    (*cursor)++;
                } else {
                    delta = 1;
                }
            }
            if (*cursor != oldCursor) {
                SzSound_PlaySE(0, 3);
                break;
            }
            if (delta == 0 && SzPad_IsAnalog(player)) {
                s32 stick = SzPad_GetAnalogInfo(player, 3) - 0x80;
                s32 size;
                if (stick >= 0) {
                    size = stick;
                } else {
                    size = -stick;
                }
                if (size > 0x30) {
                    if (stick > 0) {
                        stick -= 0x30;
                    } else {
                        stick += 0x30;
                    }
                    delta = (stick * 15) >> 7;
                }
            }
            if (delta != 0) {
                s32 max;
                s32 next;
                u16 prev;
                if (*total - 5 > 0) {
                    max = *total - 5;
                } else {
                    max = 0;
                }
                prev = *scroll;
                next = prev + delta;
                next = ((next > 0 ? next : 0) < max) ? (next > 0 ? next : 0) : max;
                *scroll = next;
                if (*scroll != prev) {
                    SzSound_PlaySE(0, 3);
                }
                *timer = 0x5A;
                break;
            }
            if (SzPad_Check(player, 2, 0xC0)) {
                if (id == 999 || base[player + 0xCC0] == 2) {
                    SzSound_PlaySE(0, 6);
                    break;
                }
                limit = SzData_GetBagCount(player, id, 3);
                slot = counts + id;
                before = *slot;
                if (SzPad_Check(player, 2, (u16)(player ? 0x80 : 0x40))) {
                    if (*slot < limit) {
                        (*slot)++;
                    }
                } else if (*slot > 0) {
                    (*slot)--;
                }
                if (before == *slot) {
                    SzSound_PlaySE(0, 6);
                    break;
                }
                SzSound_PlaySE(0, 3);
                break;
            }
            if (SzPad_Check(player, 0, 0x10)) {
                if (id == 999) {
                    SzSound_PlaySE(0, 6);
                    break;
                }
                *state = 2;
                SzSound_PlaySE(0, 0x10);
                break;
            }
        }
        if (SzPad_Check(player, 0, 0x600)) {
            if (SzPad_Check(player, 0, 0x200)) {
                base[player + 0xCC0] = (base[player + 0xCC0] + 2) % 3;
            } else {
                base[player + 0xCC0] = (base[player + 0xCC0] + 4) % 3;
            }
            lSzDuel_SetupTrade(player);
            *scroll = 0;
            SzSound_PlaySE(0, 0x13);
            break;
        }
        if (SzPad_Check(player, 0, 0x800)) {
            if (base[(player ^ 1) + 0xCBE] == 4) {
                if (count_001C2720(player) > 0 || count_001C2720(player ^ 1) > 0) {
                    SzSound_PlaySE(0, 4);
                    base[0xCBE] = 6;
                    base[0xCBF] = 6;
                    base[0xD36] = 0;
                    break;
                }
                SzSound_PlaySE(0, 6);
                break;
            }
            SzSound_PlaySE(0, 4);
            *state = 4;
            break;
        }
        if (SzPad_Check(player, 2, 3)) {
            p = digits + fast;
            old = *p;
            if (SzPad_Check(player, 2, 1)) {
                *p = (*p + 9) % 10;
            } else {
                *p = (*p + 11) % 10;
            }
            if (old != *p) {
                lSzDuel_SortTrade(player);
                SzSound_PlaySE(0, 0x13);
            }
            break;
        }
        if (SzPad_Check(player, 0, 0x20)) {
            if (base[(player ^ 1) + 0xCBE] == 1) {
                SzSound_PlaySE(0, 5);
                base[0xCBE] = 5;
                base[0xCBF] = 5;
                base[0xD36] = 0;
            } else {
                SzSound_PlaySE(0, 6);
            }
        }
        break;
    case 2: {
        s16 *slide = (s16 *)((player << 1) + (s32)base + 0xC92);
        *slide = (*slide + 0x2D < 0x140) ? *slide + 0x2D : 0x140;
        if (*slide >= 0x140) {
            *state = 3;
        }
        break;
    }
    case 3:
        if (SzPad_Check(player, 2, 0x5000)) {
            p = (u8 *)(player + (u32)base) + 0xCBC;
            before = *p;
            if (SzPad_Check(player, 2, 0x1000)) {
                *p = (*p + 3) % 4;
            } else {
                *p = (*p + 5) % 4;
            }
            if (*p != before) {
                SzSound_PlaySE(0, 0x13);
            }
            break;
        }
        if (SzPad_Check(player, 0, 0x30)) {
            *state = 0;
            SzSound_PlaySE(0, 0x11);
        }
        break;
    case 4:
        if (SzPad_Check(player, 0, 0x20)) {
            SzSound_PlaySE(0, 5);
            *state = 1;
        }
        break;
    case 5:
        if (SzPad_Check(player, 0, 0xA000)) {
            old = base[0xD36];
            if (SzPad_Check(player, 0, 0x8000)) {
                base[0xD36] = 1;
            } else {
                base[0xD36] = 0;
            }
            if (base[0xD36] != old) {
                SzSound_PlaySE(0, 3);
            }
            break;
        }
        if (SzPad_Check(player, 0, 0xC0)) {
            SzSound_PlaySE(0, 4);
            if (base[0xD36] != 0) {
                SzGame_Pop();
                break;
            }
            base[0xCBE] = 1;
            base[0xCBF] = 1;
            break;
        }
        if (SzPad_Check(player, 0, 0x20)) {
            SzSound_PlaySE(0, 5);
            base[0xCBE] = 1;
            base[0xCBF] = 1;
        }
        break;
    case 6:
        if (SzPad_Check(player, 0, 0xA000)) {
            old = base[0xD36];
            if (SzPad_Check(player, 0, 0x8000)) {
                base[0xD36] = 1;
            } else {
                base[0xD36] = 0;
            }
            if (base[0xD36] != old) {
                SzSound_PlaySE(0, 3);
            }
            break;
        }
        if (SzPad_Check(player, 0, 0xC0)) {
            SzSound_PlaySE(0, 4);
            if (base[0xD36] != 0) {
                if (lSzDuel_TradeDo() > 0) {
                    base[0xCBE] = 8;
                    base[0xCBF] = 8;
                    break;
                }
                base[0xCBE] = 7;
                base[0xCBF] = 7;
                SzGame_InitMemCardProc(5);
                return 1;
            }
            *state = 1;
            base[(player ^ 1) + 0xCBE] = 4;
            break;
        }
        if (SzPad_Check(player, 0, 0x20)) {
            SzSound_PlaySE(0, 5);
            *state = 1;
            base[(player ^ 1) + 0xCBE] = 4;
        }
        break;
    case 7:
        SzGame_Pop();
        break;
    case 8:
        if (SzPad_Check(player, 0, 0xF0)) {
            SzSound_PlaySE(0, 4);
            SzGame_Pop();
        }
        break;
    }
    return 0;
}

typedef struct {
    u8 padding[0x6E0];
    u8 *first;
    u8 *second;
} State_001C32B0;

/* Cancel matching offers, move eligible copies, then return the number still
   outstanding (a positive result opens the trade notice). */
s32 lSzDuel_TradeDo(void) {
    State_001C32B0 *state = (State_001C32B0 *)duelState.b;
    s32 total;
    s32 i;
    s32 card;
    u8 *offer0;
    u8 *offer1;
    u8 count1;
    u8 count0;

    total = 0;
    card = 0;
    do {
        offer0 = state->first + card;
        count0 = *offer0;
        if (count0 != 0) {
            offer1 = state->second + card;
            count1 = *offer1;
            if (count1 != 0) {
                if ((count0 & 0xFF) > (count1 & 0xFF)) {
                    *offer0 = count0 - count1;
                    state->second[card] = 0;
                } else {
                    *offer1 = count1 - count0;
                    state->first[card] = 0;
                }
            }
        }
        card += 1;
    } while (card < 0x356);
    lSzDuel_TradeDoSide(0);
    lSzDuel_TradeDoSide(1);
    for (i = 0; i < 0x356; i++) {
        total += state->first[i];
        total += state->second[i];
    }
    return total;
}

typedef struct {
    u32 id : 31;
    u32 flag : 1;
    u32 position : 30;
    u32 state : 2;
} Entry_001C33A0;

typedef struct {
    u8 padding[0x6E0];
    u8 *counts0;
    u8 *counts1;
} State_001C33A0;

/* Moves the cards side `player` receives into its trunk and takes away those it gives. */
void lSzDuel_TradeDoSide(s32 player) {
    s32 id;
    s32 slot;
    Entry_001C33A0 *entry;
    u8 *counts;
    u8 *count;
    s32 opponent;
    State_001C33A0 *state;

    state = (State_001C33A0 *)duelState.b;
    if (player != 0) {
        counts = state->counts1;
    } else {
        counts = state->counts0;
    }
    id = 0;
    opponent = player ^ 1;
    do {
        count = counts + id;
        while (*count != 0) {
            if (SzData_GetBagCount(opponent, id, -1) >= 9) {
                break;
            }
            slot = 0;
            do {
                entry = SzData_GetCardInfo(player, id, slot);
                if (entry->id != 0 && entry->state == 3 &&
                    SzData_CheckDup(opponent, entry->id, entry->position, id) == 0) {
                    break;
                }
                slot++;
            } while (slot < 9);
            if (slot >= 9) {
                break;
            }
            SzData_AddBag2(opponent, entry->id, entry->position, id);
            SzData_ClearCardInfo(entry);
            trade_inventory[0]=trade_inventory[1]=-1;
            (*count)--;
        }
        id++;
    } while (id < 0x356);
}

typedef struct {
    u8 pad_000[0x6D8];
    s32 values[2];
    u8 pad_6E0[0x67C];
    s8 selection;
} State_001C3520;

/* The sorter calls a comparator of two element pointers. The recovered deck
   comparators take the same addresses as 32-bit words. */
static s32 trade_compare0(const void *a, const void *b) {
    return lSzDuel_SortFunc1((s32)a, (s32)b);
}
static s32 trade_compare1(const void *a, const void *b) {
    return lSzDuel_SortFunc2((s32)a, (s32)b);
}

/* Sorts side `side`'s trade list by its chosen sort keys. */
void lSzDuel_SortTrade(s32 side) {
    State_001C3520 *state = (State_001C3520 *)duelState.b;
    s32 list;
    void (*compare)(void);

    if (side != 0) {
        list = state->values[1];
    } else {
        list = state->values[0];
    }
    compare = (void (*)(void))(side != 0 ? trade_compare1 : trade_compare0);
    state->selection = side;
    func_00199BC0(list, 0x356, 2, compare);
}


typedef struct State_001C35A0 {
    u8 pad0[0x6D8];
    u16 *values0;
    u16 *values1;
    u8 pad1[0x5AA];
    u16 index0;
    u16 condition0;
    u16 index1;
    u16 condition1;
    s16 amount0;
    s16 amount1;
    u8 pad2[0x28];
    u8 mode0;
    u8 mode1;
    u8 pad3[0x9C];
    u8 side;
    u8 pad4;
    u8 selection0;
    u8 selection1;
} State_001C35A0;

int dotr_trade_prompts_capture(dotr_trade_prompts_t *out) {
    if(!out) return -EINVAL;
    const DuelState *d = &duelState.s;
    dotr_trade_prompts_t prompts = {.depth=(unsigned)d->depth & 0xffffff};
    for(unsigned i=0; i<2; ++i) {
        const unsigned row = i ? d->deckRow : d->trunkRow;
        const unsigned first = i ? d->deckTop : d->trunkTop;
        const unsigned count = i ? d->deckCount : d->trunkCount;
        const unsigned group = d->pstate[2+i];
        const u16 *list = i ? d->deckList : d->trunkList;
        if(row>=5 || first>854-5 || count>854 || group>2 || (count && !list))
            return -ERANGE;
        /* The cursor stays underneath the detail/ready fade. Only the
         * active list may show actionable shortcuts on top of it. */
        const bool active = dotr_gallery_context(8,i,d->pstate[i])==DOTR_PAD_TRADE;
        const unsigned card = active && count ? list[first+row] : 999;
        if(card>=854 && card!=999)
            return -EBADMSG;
        prompts.ports[i] = (dotr_trade_controls_t){
            .cursor=count!=0, .list=active, .row=row, .group=group, .has_card=card!=999,
            .show_hints=active && !(i ? d->unkC98 : d->idleTimer),
            .shortcuts=active && dotr_pad_gallery_held(i)!=0,
        };
    }
    *out=prompts;
    return 0;
}

int dotr_trade_capture(dotr_trade_frame_t *out) {
    if (!out) return -EINVAL;
    const DuelState *d = &duelState.s;
    dotr_trade_frame_t f = {0};
    int status = dotr_trade_prompts_capture(&f.prompts);
    if (status) return status;
    const u8 *picked[2];
    __builtin_memcpy(picked, duelState.b + 0x6e0, sizeof(picked));
    for (unsigned side = 0; side < 2; ++side) {
        dotr_trade_list_t *list = &f.lists[side];
        if(!picked[side]) return -EBADMSG;
        unsigned total=count_001C2720(side);
        if(total>9999) return -ERANGE;
        list->offered_total=total;
        if(trade_inventory[side]<0) trade_inventory[side]=SzData_GetBagCountAll(side);
        list->bag_total=trade_inventory[side];
        const u16 *ids = side ? d->deckList : d->trunkList;
        unsigned mode = d->pstate[side], slide = side ? d->scrollTo : d->scroll;
        if (slide > 320) return -ERANGE;
        list->first = side ? d->deckTop : d->trunkTop;
        list->count = side ? d->deckCount : d->trunkCount;
        list->detail_x = side ? -(int)slide : (int)slide;
        list->detail_alpha = slide * 64 / 320;
        list->ready = mode == 4 || mode == 6 || mode == 7;
        f.exit |= mode == 5;
        f.confirm |= mode == 6;
        f.notice |= mode == 8;
        __builtin_memcpy(list->sort, side ? d->sort2 : d->sort, sizeof(list->sort));
        unsigned source = side ^ (f.prompts.ports[side].group == 2);
        for (unsigned i = 0; i < 5; ++i) {
            dotr_trade_row_t *row = &list->rows[i];
            unsigned id = list->count ? ids[list->first + i] : 999;
            row->card = id;
            if (id == 999) continue;
            if (id >= 854 || !picked[source]) return -EBADMSG;
            row->offered = picked[source][id];
            int available = SzData_GetBagCount(side, id, 3);
            row->available = available < 0 ? 0 : available;
            row->full = SzData_GetBagCount(side, id, -1) >= 9;
            row->is_new = SzData_IsBagNew(side, id) != 0;
            row->rank = SzData_GetRank(side, id);
        }
    }
    f.selection = d->sel != 0;
    *out = f;
    return 0;
}

static u16 trade_detail_card(const State_001C35A0 *state, unsigned side) {
    return side ? state->values1[state->index1 + state->selection1]
                : state->values0[state->index0 + state->selection0];
}

unsigned dotr_native_trade_detail_pictures(dotr_native_picture_t pictures[2]) {
    const State_001C35A0 *state = (const State_001C35A0 *)duelState.b;
    unsigned sides = 0;
    if (!pictures) return 0;
    if(state->amount0 > 0 && state->amount0 <= 320 && duelState.s.trunkCount &&
       state->values0 && state->selection0 < 5 && state->index0 <= 849 &&
       trade_detail_card(state, 0) < 854 && dotr_native_profile_detail_picture(
        trade_detail_card(state, 0), state->amount0, 0, 0, &pictures[0]))
        sides |= 1u;
    if(state->amount1 > 0 && state->amount1 <= 320 && duelState.s.deckCount &&
       state->values1 && state->selection1 < 5 && state->index1 <= 849 &&
       trade_detail_card(state, 1) < 854 && dotr_native_profile_detail_picture(
        trade_detail_card(state, 1), -state->amount1, 1, 1, &pictures[1]))
        sides |= 2u;
    return sides;
}
