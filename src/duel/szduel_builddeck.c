/* The duel screen, part 3 of 12: building a deck (sorting, passwords, reincarnation). */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/gallery_selection.h"
#include "dreamcast/viewer_scene.h"
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
#include "dreamcast/viewer_entry.h"
#endif
#include <errno.h>
#define DECK_EE(...)
#define DECK_WORD(p) ((s32)(p))
#define DECK_CALLBACK(p) ((void (*)(void))(p))
#define DECK_RGB(p) ((u8 *)(p))
/* Old detail-page call sites use address names. Bind their native
 * prototypes before argument lowering, notably the 64-bit coordinates. */
#define func_001B4780 lSzDuel_DrawWindow_Frame_Pipe
#define func_001B6F70 SzDuel_DrawWindow_Font_Pipe
#define func_001B65F0 lSzDuel_DrawWindow_ExBoard_Pipe
#define func_001DD0E0(id) ((u8 *)SzDuel_GetCardConstInfo(id))
#define func_001DE020 SzDuel_Kind2Type
#define func_001DE210 SzDuel_GetMsgName
#define func_001FD680 SzMsg_LoadFont_Pipe
#define func_0020F290 RhText_SetTextureFlush
#define func_001FE660 SzMsg_DrawRatioX_Pipe
#define func_001FEAB0 SzMsg_GetInfo
#define func_001FEAF0 SzMsg_Free
#define func_001BE5F0 lSzDuel_DrawBuildDeck_Detail_Basic_Pipe
#define func_001BF180 lSzDuel_DrawBuildDeck_Detail_Special_Pipe
#define func_001BF2A0 lSzDuel_DrawBuildDeck_Detail_Enchant_Pipe
#define func_001BF470 lSzDuel_DrawBuildDeck_Detail_Ability_Pipe
#else
#define DECK_EE(...) __VA_ARGS__
#define DECK_WORD(p) (p)
#define DECK_CALLBACK(p) (p)
#define DECK_RGB(p) ((s32)(p))
#endif

#ifdef DOTR_DREAMCAST
struct DotrView3dLight;
/* The two visible columns belong to a single deck editor. Recount the
 * 854 x 9 inventory slots only at entry or after a possible edit. */
static int deck_bag_total = -1;
#endif

/* Opens deck building for side `side`: lists the cards in the trunk and the current deck, and sorts them. */
void SzDuel_InitBuildDeck(s32 side) {
    extern s32 SzData_GetBagCount();
    extern s32 SzData_GetCardNo();
    extern s32 SzData_CalcDeckCost();
    u8 *state;
    s32 deckNo;
    s16 *bag;
    s16 *deck;
    u8 *counts;
    s32 card;
    s32 i;
    s32 sortOption;
    u8 *names;

    state = duelState.b;
    deckNo = SzData_GetCurrentDeck(side);
#ifdef DOTR_DREAMCAST
    deck_bag_total = -1;
#endif
    /* the card lists live in the campaign work area, borrowed as scratch */
    bag = (s16 *)CAMPAIGN_WORK_ADDR;
    deck = (s16 *)(CAMPAIGN_WORK_ADDR + 0x6AC);
    counts = (u8 *)(CAMPAIGN_WORK_ADDR + 0x6FE);
    sortOption = SzData_GetOption(0, 0);
    duelState.s.depth = 0xFFFFF8;
    if (sortOption != 0) {
        names = gSzDuel_NameIndex1;
    } else {
        names = gSzDuel_NameIndex0;
    }
    *(u8 **)(state + 0x6D4) = names;
    *(s32 *)(state + 0x6D8) = CAMPAIGN_WORK_ADDR;
    *(s32 *)(state + 0x6DC) = CAMPAIGN_WORK_ADDR + 0x6AC;
    *(s32 *)(state + 0x6D0) = CAMPAIGN_WORK_ADDR + 0x6FE;
    *(u16 *)(state + 0xC8C) = 0;
    card = 0;
    do {
        if (SzData_GetBagCount(side, card, -1) > 0) {
            *bag = card;
            *(u16 *)(state + 0xC8C) = (u16)(*(u16 *)(state + 0xC8C) + 1);
        } else {
            *bag = 0x3E7;
        }
        card += 1;
        bag++;
    } while (card < 0x356);
    *(u16 *)(state + 0xC90) = 0;
    *(s16 *)(CAMPAIGN_WORK_ADDR + 0x6AC) = SzData_GetLeader(side, deckNo);
    deck++;
    i = 0;
    *(u16 *)(state + 0xC90) = (u16)(*(u16 *)(state + 0xC90) + 1);
    do {
        *deck = SzData_GetCardNo(side, deckNo, i);
        i += 1;
        deck++;
        *(u16 *)(state + 0xC90) = (u16)(*(u16 *)(state + 0xC90) + 1);
    } while (i < 0x28);
    sortOption = 0;
    do {
        sortOption += 1;
        *(s8 *)(counts + 2) = 0;
        counts += 4;
    } while (sortOption < 8);
    *(u16 *)(state + 0xC92) = 0;
    *(u16 *)(state + 0xC94) = 0;
    *(s8 *)(state + 0xCB6) = 0;
    *(s8 *)(state + 0xCB7) = 4;
    *(s8 *)(state + 0xCB8) = 0xA;
    *(s8 *)(state + 0xCB9) = 0;
    *(s8 *)(state + 0xCBA) = 4;
    *(s8 *)(state + 0xCBB) = 0xA;
    *(s8 *)(state + 0xD5D) = 3;
    *(s8 *)(state + 0xD5E) = 0;
    *(s8 *)(state + 0xD5F) = 0;
    *(u16 *)(state + 0xC8A) = 0;
    *(u16 *)(state + 0xC8E) = 0;
    *(u16 *)(state + 0xC96) = 0;
    *(u16 *)(state + 0xC98) = 0;
    *(s8 *)(state + 0xD60) = 0;
    *(s8 *)(state + 0xD61) = 0;
    *(s8 *)(state + 0xD62) = 0;
    *(s8 *)(state + 0xCBC) = 0;
    *(s8 *)(state + 0xCBD) = 0;
    *(s8 *)(state + 0xD5C) = (s8)side;
    lSzDuel_SortBag();
    lSzDuel_SortDeck();
    SzData_CalcDeckCost(side, deckNo);
    *(s8 *)(state + 0xD32) = 0;
}

/* Rebuilds the trunk list from the cards owned, less those in the deck, and sorts it. */
void lSzDuel_ReBuildBag(void) {
    DuelState *state;
    s32 player;
    u16 *entry;
    s32 card;
    s32 limit;
    s32 offset;

    player = duelState.s.player;
    state = &duelState.s;
    card = 0;
    entry = duelState.s.trunkList;
    duelState.s.trunkCount = 0;
#ifdef DOTR_DREAMCAST
    deck_bag_total = -1;
#endif
    do {
        if (SzData_GetBagCount(player, card, -1) > 0) {
            *entry = card;
            state->trunkCount++;
        } else {
            *entry = 999;
        }
        card++;
        entry++;
    } while (card < 0x356);
    limit = AtLeast0(state->trunkCount - 5);
    offset = state->trunkTop;
    if (AtLeast0(offset) < limit) {
        offset = AtLeast0(offset);
    } else {
        offset = limit;
    }
    state->trunkTop = offset;
    lSzDuel_SortBag();
}

/* Ends deck building (nothing to do). */
void SzDuel_TermBuildDeck(void) {

}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* Runs one frame of deck building: the trunk and deck lists, moving cards, sorting, passwords, reincarnation, the
   3D viewer and leaving. */
void SzDuel_ActBuildDeck(void) {
    DuelState *d = &duelState.s;
    s32 player;
    s32 dx;
    s32 dy;
    s32 slot;
    s32 alt;
    u16 card;
    s32 held;
    s32 info;
    s32 oldRow;
    s32 index;
    s32 info2;
    s32 oldRow2;
    s32 stick;
    s32 stick2;
    s32 code;
    u16 oldOffset2;
    s32 limit2;
    s32 offset2;
    s32 n;
    u16 oldOffset;
    s32 limit;
    s32 offset;
    s32 digit;
    s32 owned;
    s32 usable;
    s32 owned2;
    s32 owned3;
    s32 number;
    s32 k;
    s32 next;
    s32 pickCard;
    s32 card2;
    s32 old0;
    s32 oldSort;
    s32 oldSort3;
    s32 oldKey;
    s32 oldKey2;
    s32 oldSort4;
    s32 oldSel;
    s32 old1;
    s32 old2;
    s32 delta;
    u8 ch;
    u16 *ids;

    player = d->player;
    slot = SzData_GetCurrentDeck((s32) player);
    alt = ((d->mode == 2) || (d->mode == 5)) ? 1 : 0;
    dx = 0;
    dy = 0;
    if ((SzFile_InqRequestEx() == 0) && (d->dirty != 0)) {
#ifndef DOTR_DREAMCAST_DECK_EDIT
        SzText_LoadMerge(player + 5, 1);
#endif
        d->dirty = 0U;
    }
    {
        DuelState *p = &duelState.s;
        if (p->hold != 0) {
            p->dirs.dir1 = 1;
        }
        p->wave1 = MIN(MAX(p->wave1 + (p->dirs.dir1 << 9), 0), 0x8000);
        if ((p->wave1 == 0) || ((s32) p->wave1 >= 0x8000)) {
            p->dirs.dir1 = (s8) -p->dirs.dir1;
        }
    }
    {
        DuelState *p = &duelState.s;
        s32 step = p->dirs.dir2 << 0xB;
        p->wave2 = MIN(MAX(p->wave2 + step, 0), 0x8000);
        if ((p->wave2 == 0) || ((s32) p->wave2 >= 0x8000)) {
            p->dirs.dir2 = (s8) -p->dirs.dir2;
        }
    }
    if (d->scroll != d->scrollTo) {
        d->scroll += MIN(MAX(d->scrollTo - d->scroll, -0x2D), 0x2D);
        return;
    }
    if (SzPad_Check(0, 1, 0xFFFF) != 0) {
        d->idleTimer = 0x5A;
    } else if (d->idleTimer != 0) {
        d->idleTimer--;
    }
    switch (d->mode) {
    case 0:
        if (SzPad_Check(0, 0, 0x20) != 0) {
            d->mode = 1U;
            d->scrollTo = 0x140;
            SzSound_PlaySE(0, 0x11);
        } else if (SzPad_Check(0, 2, 0xF00C) != 0) {
            old0 = d->digit[0];
            old1 = d->digit[1];
            old2 = d->digit[2];
            delta = 0;
            if (SzPad_Check(0, 2, 0xC) != 0) {
                if (SzPad_Check(0, 2, 4) != 0) {
                    delta = -0xA;
                } else {
                    delta = 0xA;
                }
            } else if (SzPad_Check(0, 2, 0x5000) != 0) {
                if (SzPad_Check(0, 2, 0x1000) != 0) {
                    if (d->digit[2] > 0) {
                        d->digit[2]--;
                    } else {
                        delta = -1;
                    }
                } else if (d->digit[2] < 9) {
                    d->digit[2]++;
                } else {
                    delta = 1;
                }
            }
            if (delta != 0) {
                d->digit[0] = MIN(MAX(d->digit[0] + delta, 0), 0x4C);
            }
            if (SzPad_Check(0, 2, 0xA000) != 0) {
                if (SzPad_Check(0, 2, 0x8000) != 0) {
                    d->digit[1] = (d->digit[1] + 9) % 10;
                } else {
                    d->digit[1] = (d->digit[1] + 0xB) % 10;
                }
            }
            if (d->digit[1] != old1 || d->digit[2] != old2 || d->digit[0] != old0) {
                SzSound_PlaySE(0, 3);
            }
        } else if (SzPad_Check(0, 2, 3) != 0) {
            oldSort = d->sort3;
            if (SzPad_Check(0, 2, 1) != 0) {
                d->sort3 = (d->sort3 + 3) % 4;
            } else {
                d->sort3 = (d->sort3 + 5) % 4;
            }
            if (d->sort3 != oldSort) {
                SzSound_PlaySE(0, 0x13);
            }
        } else if (SzPad_Check(0, 0, 0xD0) != 0) {
            number = d->digit[1] + ((d->digit[0] + d->digit[2]) * 0xA);
            owned = 0;
            if (number == 0x29F) {
                number = 0x3E7;
            }
            if (number < 0x2AB) {
                if (SzData_GetBagCount((s32) player, number, -1) > 0) {
                    owned = 1;
                }
                if (SzData_GetLookFlag((s32) player, number) != 0) {
                    owned = 1;
                }
            }
            if (owned != 0) {
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
                SzSound_PlaySE(0, dotr_game_push_viewer(number) ? 4 : 6);
#else
                SzDuel_Init3DView(number);
                SzGame_Push(7, 2);
                SzSound_PlaySE(0, 4);
#endif
            } else {
                SzSound_PlaySE(0, 6);
            }
        }
        break;
    case 1:
        if (SzPad_Check(0, 0, 0x800) != 0) {
            d->mode = 0U;
            d->scrollTo = 0x280;
            SzSound_PlaySE(0, 0x10);
        } else if (SzPad_Check(0, 2, 0x5000) != 0) {
            oldSort3 = d->sort3;
            if (SzPad_Check(0, 2, 0x1000) != 0) {
                d->sort3 = (d->sort3 + 3) % 4;
            } else {
                d->sort3 = (d->sort3 + 5) % 4;
            }
            if (d->sort3 != oldSort3) {
                SzSound_PlaySE(0, 0x13);
            }
            SzPad_ResetCounter(0, 0xA000);
        } else if (SzPad_Check(0, 2, 0x2000) != 0) {
            d->mode = 2U;
            SzSound_PlaySE(0, 0x12);
        } else if (SzPad_Check(0, 2, 0x20) != 0) {
            d->mode = 2U;
            SzSound_PlaySE(0, 0x11);
        }
        break;
    case 2:
    case 3:
        card = d->trunkList[d->trunkTop + d->trunkRow];
        info = SzData_CheckDeck((s32) player, slot, (s32) card);
        held = (SzPad_Check(0, 1, 0x100) != 0) ? 1 : 0;
        oldRow = d->trunkRow;
        if (SzPad_Check(0, 0, 0x200) != 0) {
            usable = SzData_GetBagCount((s32) player, (s32) card, 3);
            if (SzFile_InqRequestEx() != 0) {
                usable = 0;
            }
            if (Taku_Get_Duel5_flg() < 5) {
                usable = 0;
            }
            if ((lSzDuel_IsDeckReady((s32) player, 0) == 0) && (lSzDuel_IsDeckReady((s32) player, 1) == 0) && (lSzDuel_IsDeckReady((s32) player, 2) == 0)) {
                usable = 0;
            }
            if (usable > 0) {
                d->sel = 0U;
                d->prevMode = (u8) d->mode;
                d->mode = 7U;
                SzSound_PlaySE(0, 0x10);
            } else {
                SzSound_PlaySE(0, 6);
            }
        } else if (SzPad_Check(0, 0, 0x400) != 0) {
            n = 0;
            do {
                d->code[n] = 0x30;
                n += 1;
            } while (n < 8);
            d->sel = 0U;
            d->prevMode = (u8) d->mode;
            d->mode = 9U;
            SzSound_PlaySE(0, 0x10);
        } else {
            if (SzPad_Check(0, 2, 0xC) != 0) {
                if (SzPad_Check(0, 2, 4) != 0) {
                    dx = -5;
                } else {
                    dx = 5;
                }
            } else if (SzPad_Check(0, 2, 0x5000) != 0) {
                if (SzPad_Check(0, 2, 0x1000) != 0) {
                    if (d->trunkRow > 0) {
                        d->trunkRow--;
                    } else {
                        dx = -1;
                    }
                } else if (d->trunkRow < 4) {
                    d->trunkRow++;
                } else {
                    dx = 1;
                }
                SzPad_ResetCounter(0, 0xA000);
            }
            if (d->trunkRow != oldRow) {
                SzSound_PlaySE(0, 3);
            } else if (dx == 0) {
                if (SzPad_Check(0, 0, 0x800) != 0) {
                    if (SzData_GetRank((s32) player, (s32) card) > 0) {
                        if (SzData_GetBagCount((s32) player, (s32) card, 3) > 0) {
#ifdef DOTR_DREAMCAST
                            deck_bag_total = -1;
#endif
                            if (*d->deckList != 0x3E7) {
                                SzData_PullDeckLeader((s32) player, slot);
                                *d->deckList = 0x3E7;
                            }
                            if (SzData_PushDeckLeader((s32) player, slot, (s32) card) != 0) {
                                *d->deckList = card;
                                lSzDuel_ReqGhostCard(card, (s32) d->trunkRow, 1, 0, 0);
#ifndef DOTR_DREAMCAST_DECK_EDIT
                                SzText_Free(2, (s32) player);
#endif
                                d->dirty = 1U;
                            }
                            SzSound_PlaySE(0, 4);
                        } else {
                            SzSound_PlaySE(0, 6);
                        }
                    } else {
                        SzSound_PlaySE(0, 6);
                    }
                } else if (SzPad_Check(0, 2, 0xC0) != 0) {
#ifdef DOTR_DREAMCAST
                    deck_bag_total = -1;
#endif
                    if (SzPad_Check(0, 2, 0x80) != 0) {
                        if (SzData_PullDeck((s32) player, slot, info) != 0) {
                            for (k = 0; k < 0x28; k++) {
                                if (card == d->deckList[k + 1]) {
                                    d->deckList[k + 1] = 0x3E7;
                                    break;
                                }
                            }
                            lSzDuel_SortDeck();
                            lSzDuel_ReqGhostCard(card, (s32) d->trunkRow, 0, 0, 1);
                            SzSound_PlaySE(0, 4);
                        } else {
                            SzSound_PlaySE(0, 6);
                        }
                    } else if (SzData_PushDeck((s32) player, slot, (s32) card) != 0) {
                        d->deckList[d->deckCount - 1] = card;
                        lSzDuel_SortDeck();
                        lSzDuel_ReqGhostCard(card, (s32) d->trunkRow, 1, 0, 0);
                        SzSound_PlaySE(0, 4);
                    } else {
                        SzSound_PlaySE(0, 6);
                    }
                } else if (SzPad_Check(0, 2, 3) != 0) {
                    oldKey = d->sort[held];
                    if (SzPad_Check(0, 2, 1) != 0) {
                        d->sort[held] = (d->sort[held] + 9) % 10;
                    } else {
                        d->sort[held] = (d->sort[held] + 0xB) % 10;
                    }
                    if (d->sort[held] != oldKey) {
                        lSzDuel_SortBag();
                        SzSound_PlaySE(0, 0x13);
                    }
                } else if (SzPad_Check(0, 0, 0x20) != 0) {
                    if (alt != 0) {
                        d->mode = 3U;
                        d->scrollTo = 0;
                        SzSound_PlaySE(0, 0x11);
                    } else if (lSzDuel_IsDeckReady((s32) player, slot) != 0) {
                        SzSound_PlaySE(0, 5);
                        SzGame_Pop();
                    } else {
                        SzSound_PlaySE(0, 6);
                        d->prevMode = (u8) d->mode;
                        d->mode = 0xDU;
                    }
                } else if (SzPad_Check(0, 0, 0x10) != 0) {
                    if (alt != 0) {
                        owned2 = 0;
                        if ((s32) card < 0x2AB) {
                            if (SzData_GetBagCount((s32) player, (s32) card, -1) > 0) {
                                owned2 = 1;
                            }
                            if (SzData_GetLookFlag((s32) player, (s32) card) != 0) {
                                owned2 = 1;
                            }
                        }
                        if (owned2 != 0) {
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
                            SzSound_PlaySE(0, dotr_game_push_viewer((s32) card) ? 4 : 6);
#else
                            SzDuel_Init3DView((s32) card);
                            SzGame_Push(7, 2);
                            SzSound_PlaySE(0, 4);
#endif
                        } else {
                            SzSound_PlaySE(0, 6);
                        }
                    } else {
                        d->mode = 2U;
                        d->scrollTo = 0x140;
                        SzSound_PlaySE(0, 0x10);
                    }
                } else if (SzPad_Check(0, 2, 0xA000) != 0) {
                    if (SzPad_Check(0, 2, 0x8000) != 0) {
                        if (alt != 0) {
                            d->mode = 1U;
                        } else {
                            d->mode = 2U;
                            d->scrollTo = 0x140;
                        }
                        SzSound_PlaySE(0, 0x12);
                    } else {
                        if (alt != 0) {
                            d->mode = 3U;
                            d->scrollTo = 0;
                        } else {
                            d->mode = 4U;
                            d->deckRow = (u8) d->trunkRow;
                        }
                        SzSound_PlaySE(0, 0x12);
                    }
                }
            }
        }
        break;
    case 4:
    case 5:
        index = d->deckTop + d->deckRow;
        card2 = d->deckList[index];
        info2 = SzData_CheckDeck((s32) player, slot, (s32) card2);
        held = (SzPad_Check(0, 1, 0x100) != 0) ? 1 : 0;
        oldRow2 = (s32) d->deckRow;
        if (SzPad_Check(0, 2, 0xC) != 0) {
            if (SzPad_Check(0, 2, 4) != 0) {
                dy = -5;
            } else {
                dy = 5;
            }
        } else if (SzPad_Check(0, 2, 0x5000) != 0) {
            if (SzPad_Check(0, 2, 0x1000) != 0) {
                if (d->deckRow > 0) {
                    d->deckRow--;
                } else {
                    dy = -1;
                }
            } else if (d->deckRow < 4) {
                d->deckRow++;
            } else {
                dy = 1;
            }
            SzPad_ResetCounter(0, 0xA000);
        }
        if (d->deckRow != oldRow2) {
            SzSound_PlaySE(0, 3);
        } else if (dy == 0) {
            if (SzPad_Check(0, 0, 0x800) != 0) {
                SzData_SetCurrentDeck((s32) player, (s32) (slot + 1) % 3);
                {
                    s32 i;
                    u16 *entry;
                    s32 r2;
                    s32 player2;
                    DuelState *state;

                    player2 = duelState.s.player;
                    state = &duelState.s;
                    r2 = SzData_GetCurrentDeck(player2);
                    entry = duelState.s.deckList;
                    duelState.s.deckCount = 0;
                    *entry = SzData_GetLeader(player2, r2);
                    entry++;
                    duelState.s.deckCount++;
                    i = 0;
                    do {
                        *entry = SzData_GetCardNo(player2, r2, i);
                        i++;
                        entry++;
                        state->deckCount++;
                    } while (i < 0x28);
                }
                lSzDuel_SortDeck();
#ifndef DOTR_DREAMCAST_DECK_EDIT
                SzText_Free(2, (s32) player);
#endif
                d->dirty = 1U;
                SzSound_PlaySE(0, 9);
            } else if (SzPad_Check(0, 2, 0xC0) != 0) {
#ifdef DOTR_DREAMCAST
                deck_bag_total = -1;
#endif
                if (index > 0) {
                    if (card2 == 0x3E7) {
                        SzSound_PlaySE(0, 6);
                    } else if (SzPad_Check(0, 2, 0x80) != 0) {
                        if (SzData_PullDeck((s32) player, slot, info2) != 0) {
                            d->deckList[index] = 0x3E7;
                            lSzDuel_SortDeck();
                            lSzDuel_ReqGhostCard(card2, (s32) d->deckRow, 0, 0, 1);
                            SzSound_PlaySE(0, 4);
                        } else {
                            SzSound_PlaySE(0, 6);
                        }
                    } else if (SzData_PushDeck((s32) player, slot, (s32) card2) != 0) {
                        d->deckList[d->deckCount - 1] = card2;
                        lSzDuel_SortDeck();
                        lSzDuel_ReqGhostCard(card2, (s32) d->deckRow, 1, 0, 0);
                        SzSound_PlaySE(0, 4);
                    } else {
                        SzSound_PlaySE(0, 6);
                    }
                } else if (SzPad_Check(0, 2, 0x80) != 0) {
                    if (*d->deckList != 0x3E7) {
                        SzData_PullDeckLeader((s32) player, slot);
                        *d->deckList = 0x3E7;
                        lSzDuel_ReqGhostCard(card2, (s32) d->deckRow, 0, 1, 0);
#ifndef DOTR_DREAMCAST_DECK_EDIT
                        SzText_Free(2, (s32) player);
#endif
                        d->dirty = 1U;
                        SzSound_PlaySE(0, 4);
                    } else {
                        SzSound_PlaySE(0, 6);
                    }
                }
            } else if (SzPad_Check(0, 2, 3) != 0) {
                oldKey2 = d->sort2[held];
                if (SzPad_Check(0, 2, 1) != 0) {
                    d->sort2[held] = (d->sort2[held] + 9) % 10;
                } else {
                    d->sort2[held] = (d->sort2[held] + 0xB) % 10;
                }
                if (d->sort2[held] != oldKey2) {
                    lSzDuel_SortDeck();
                    SzSound_PlaySE(0, 0x13);
                }
            } else if (SzPad_Check(0, 0, 0x20) != 0) {
                if (alt != 0) {
                    d->mode = 4U;
                    d->scrollTo = 0;
                    SzSound_PlaySE(0, 0x11);
                } else if (lSzDuel_IsDeckReady((s32) player, slot) != 0) {
                    SzSound_PlaySE(0, 5);
                    SzGame_Pop();
                } else {
                    SzSound_PlaySE(0, 6);
                    d->prevMode = (u8) d->mode;
                    d->mode = 0xDU;
                }
            } else if (SzPad_Check(0, 0, 0x10) != 0) {
                if (alt != 0) {
                    owned3 = 0;
                    if ((s32) card2 < 0x2AB) {
                        if (SzData_GetBagCount((s32) player, (s32) card2, -1) > 0) {
                            owned3 = 1;
                        }
                        if (SzData_GetLookFlag((s32) player, (s32) card2) != 0) {
                            owned3 = 1;
                        }
                    }
                    if (owned3 != 0) {
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
                        SzSound_PlaySE(0, dotr_game_push_viewer((s32) card2) ? 4 : 6);
#else
                        SzDuel_Init3DView((s32) card2);
                        SzGame_Push(7, 2);
                        SzSound_PlaySE(0, 4);
#endif
                    } else {
                        SzSound_PlaySE(0, 6);
                    }
                } else {
                    d->mode = 5U;
                    d->scrollTo = -0x140;
                    SzSound_PlaySE(0, 0x10);
                }
            } else if (SzPad_Check(0, 2, 0xA000) != 0) {
                if (SzPad_Check(0, 2, 0x8000) != 0) {
                    if (alt != 0) {
                        d->mode = 4U;
                        d->scrollTo = 0;
                    } else {
                        d->mode = 3U;
                        d->trunkRow = (u8) d->deckRow;
                    }
                    SzSound_PlaySE(0, 0x12);
                } else {
                    if (alt != 0) {
                        d->mode = 6U;
                    } else {
                        d->mode = 5U;
                        d->scrollTo = -0x140;
                    }
                    SzSound_PlaySE(0, 0x12);
                }
            }
        }
        break;
    case 6:
        if (SzPad_Check(0, 2, 0x5000) != 0) {
            oldSort4 = d->sort4;
            if (SzPad_Check(0, 2, 0x1000) != 0) {
                d->sort4 = (d->sort4 + 3) % 4;
            } else {
                d->sort4 = (d->sort4 + 5) % 4;
            }
            if (d->sort4 != oldSort4) {
                SzSound_PlaySE(0, 0x13);
            }
            SzPad_ResetCounter(0, 0xA000);
        } else if (SzPad_Check(0, 2, 0x8000) != 0) {
            d->mode = 5U;
            SzSound_PlaySE(0, 0x12);
        } else if (SzPad_Check(0, 2, 0x20) != 0) {
            d->mode = 5U;
            SzSound_PlaySE(0, 0x11);
        }
        break;
    case 7:
        if (SzPad_Check(0, 0, 0xA000) != 0) {
            oldSel = d->sel;
            if (SzPad_Check(0, 0, 0x8000) != 0) {
                d->sel = 1U;
            } else {
                d->sel = 0U;
            }
            if (d->sel != oldSel) {
                SzSound_PlaySE(0, 3);
            }
        } else if (SzPad_Check(0, 0, 0xC0) != 0) {
            if (d->sel != 0) {
                pickCard = d->trunkList[d->trunkTop + d->trunkRow];
                ids = d->pick->ids;
                ids[0] = Ta_GetReincarnation((s32) player, (s32) pickCard);
                ids[1] = Ta_GetReincarnation((s32) player, (s32) pickCard);
                ids[2] = Ta_GetReincarnation((s32) player, (s32) pickCard);
                SzData_DelBag((s32) player, (s32) pickCard);
#ifdef DOTR_DREAMCAST
                deck_bag_total = -1;
#endif
                d->step = 0;
                d->sel = 0;
                d->mode = 8;
            } else {
                d->mode = d->prevMode;
            }
            SzSound_PlaySE(0, 4);
        } else if (SzPad_Check(0, 0, 0x20) != 0) {
            d->mode = (u8) d->prevMode;
            SzSound_PlaySE(0, 0x11);
        }
        break;
    case 8:
        if ((s32) d->step < 3) {
            if ((s32) d->sel < 0x80) {
                if (d->sel == 0x7F) {
                    SzData_AddBag((s32) player, 0, ((u16 *)d->pick->ids)[d->step]);
                    lSzDuel_ReBuildBag();
                    SzSound_PlaySE(0, 7);
                }
                d->sel = (u8) (d->sel + 1);
            } else if (SzPad_Check(0, 0, 0xF0) != 0) {
                SzSound_PlaySE(0, 4);
                d->step = (u8) (d->step + 1);
                if ((s32) d->step < 3) {
                    d->sel = 0U;
                }
            }
        } else if (SzPad_Check(0, 0, 0xF0) != 0) {
            Taku_Set_Duel5_flg();
            d->mode = (u8) d->prevMode;
            SzSound_PlaySE(0, 4);
        }
        break;
    case 9:
        if (SzPad_Check(0, 2, 0xA000) != 0) {
            if (SzPad_Check(0, 2, 0x8000) != 0) {
                d->sel = (d->sel + 7) % 8;
            } else {
                d->sel = (d->sel + 9) % 8;
            }
            SzSound_PlaySE(0, 3);
        } else if (SzPad_Check(0, 2, 0x5000) != 0) {
            ch = d->code[d->sel];
            digit = ch - 0x30;
            if ((s32) ch >= 0x61) {
                digit = ch - 0x57;
            }
            if (SzPad_Check(0, 2, 0x1000) != 0) {
                next = (s32) (digit + 0x25) % 36;
            } else {
                next = (s32) (digit + 0x23) % 36;
            }
            if (next >= 0xA) {
                d->code[d->sel] = next + 0x57;
            } else {
                d->code[d->sel] = next + 0x30;
            }
            SzSound_PlaySE(0, 3);
        } else if (SzPad_Check(0, 0, 0xC0) != 0) {
            code = lSzDuel_HitPassword(d->code);
            if (code >= 0) {
                if (SzData_GetPassFlag((s32) player, code) != 0) {
                    d->mode = 0xCU;
                } else {
                    d->pick->ids[0] = code;
                    d->mode = 0xAU;
                    SzData_SetPassFlag((s32) player, code, 1);
                    SzData_AddBag((s32) player, 0, code);
                    lSzDuel_ReBuildBag();
                }
                SzSound_PlaySE(0, 4);
            } else {
                d->mode = 0xBU;
                SzSound_PlaySE(0, 6);
            }
        } else if (SzPad_Check(0, 0, 0x20) != 0) {
            d->mode = (u8) d->prevMode;
            SzSound_PlaySE(0, 0x11);
        }
        break;
    case 10:
    case 11:
    case 12:
    case 13:
        if (SzPad_Check(0, 0, 0xF0) != 0) {
            d->mode = (u8) d->prevMode;
            SzSound_PlaySE(0, 4);
        }
        break;
    }
    if (SzPad_IsAnalog(0) != 0) {
        if (((d->mode == 1U) || (d->mode == 2U) || (d->mode == 3U) || (d->mode == 4U)) && (dx == 0)) {
            stick = (SzPad_GetAnalogInfo(0, 3) & 0xFF) - 0x80;
            if (((stick >= 0) ? stick : -stick) > 0x30) {
                if (stick > 0) {
                    stick -= 0x30;
                } else {
                    stick += 0x30;
                }
                dx = (stick * 0xF) >> 7;
            }
        }
        if (((d->mode == 3U) || (d->mode == 4U) || (d->mode == 5U) || (d->mode == 6U)) && (dy == 0)) {
            stick2 = (SzPad_GetAnalogInfo(0, 1) & 0xFF) - 0x80;
            if (((stick2 >= 0) ? stick2 : -stick2) > 0x30) {
                if (stick2 > 0) {
                    stick2 -= 0x30;
                } else {
                    stick2 += 0x30;
                }
                dy = (stick2 * 5) >> 7;
            }
        }
    }
    if (dx != 0) {
        limit = AtLeast0(d->trunkCount - 5);
        oldOffset = d->trunkTop;
        offset = oldOffset + dx;
        if (AtLeast0(offset) < limit) {
            offset = AtLeast0(offset);
        } else {
            offset = limit;
        }
        d->trunkTop = offset;
        if (d->trunkTop != oldOffset) {
            SzSound_PlaySE(0, 3);
        }
        d->idleTimer = 0x5A;
    }
    if (dy != 0) {
        limit2 = AtLeast0(d->deckCount - 5);
        oldOffset2 = d->deckTop;
        offset2 = oldOffset2 + dy;
        if (AtLeast0(offset2) < limit2) {
            offset2 = AtLeast0(offset2);
        } else {
            offset2 = limit2;
        }
        d->deckTop = offset2;
        if (d->deckTop != oldOffset2) {
            SzSound_PlaySE(0, 3);
        }
        d->idleTimer = 0x5A;
    }
}

/* Whether deck `deck` of side `side` can be used: 40 cards and a leader. */
s32 lSzDuel_IsDeckReady(s32 side, s32 deck) {
    s32 count;
    s32 card;

    count = SzData_GetDeckCount(side, deck);
    card = SzData_GetLeader(side, deck);
    return (count >= 0x28 && card != 0x3E7) ? 1 : 0;
}

typedef struct Data_001BA420 {
    u8 padding0[9];
    u8 unused0 : 6;
    u8 valid : 1;
    u8 unused1 : 1;
    u8 paddingA[2];
    u8 bytes[8];
} Data_001BA420;

extern s8 passwordKeyHannibal[];

/* Looks up the 8-digit card password `code`; returns the card it unlocks, or -1. */
s32 lSzDuel_HitPassword(u8 *code) {
    s8 *offsets = passwordKeyHannibal;
    s32 index;
    u8 decoded[8];
    s32 byte;
    Data_001BA420 *entry;
    u8 *out;

    index = 0;
    do {
        entry = (Data_001BA420 *)SzDuel_GetCardConstInfo(index);
        if (entry != NULL && entry->valid) {
            out = decoded;
            byte = 0;
            do {
                *out = (entry->bytes[byte] + offsets[(index + byte) % 8] + 256) % 256;
                if (*out != code[byte]) {
                    break;
                }
                byte++;
                out++;
            } while (byte < 8);
            if (byte >= 8) {
                return index;
            }
        }
        index++;
    } while (index < 0x356);
    return -1;
}

typedef struct Entry_001BA520 {
    s16 id;
    u8 state;
    u8 value : 5;
    s8 flag5 : 1;
    s8 flag6 : 1;
    s8 flag7 : 1;
} Entry_001BA520;

extern Entry_001BA520 *D_00317B60;

/* Starts a ghost card: a card flying across the deck-building screen (from a password or reincarnation). */
s32 lSzDuel_ReqGhostCard(s32 card, s32 param, s64 flagA, s64 flagB, s64 flagC) {
    Entry_001BA520 *entry;
    s32 i;

    entry = D_00317B60;
    i = 0;
    do {
        if (entry->state == 0) {
            entry->id = card;
            entry->value = param;
            entry->flag5 = (s8)flagA;
            entry->flag6 = (s8)flagB;
            entry->flag7 = (s8)flagC;
            entry->state = 0x80;
            return 1;
        }
        i++;
        entry++;
    } while (i < 8);
    return 0;
}

#ifdef DOTR_DREAMCAST
static s32 bag_cmp(const void *a,const void *b) { return lSzDuel_SortFunc1((s32)a,(s32)b); }
static s32 deck_cmp(const void *a,const void *b) { return lSzDuel_SortFunc2((s32)a,(s32)b); }
#define BAG_COMPARE DECK_CALLBACK(bag_cmp)
#define DECK_COMPARE DECK_CALLBACK(deck_cmp)
#else
#define BAG_COMPARE lSzDuel_SortFunc1
#define DECK_COMPARE lSzDuel_SortFunc2
#endif
/* Sorts the trunk list by the chosen sort keys. */
void lSzDuel_SortBag(void) {
    func_00199BC0(D_00317B68, 0x356, 2, BAG_COMPARE);
}

/* Sorts the deck list by the chosen sort keys. */
void lSzDuel_SortDeck(void) {
    func_00199BC0(D_00317B6C + 2, 0x28, 2, DECK_COMPARE);
}

#ifdef DOTR_DREAMCAST
#define DECK_KEY(i) ((s32 (*)(u16 *,u16 *))sortCompareFuncs[i])
#define DECK_ELEMENT(p) ((u16 *)(p))
#else
extern s32 (*sortCompareFuncs[])(s32, s32); /* original: gSzDuel_pfnSort */
#define DECK_KEY(i) sortCompareFuncs[i]
#define DECK_ELEMENT(p) (p)
#endif

/* Whether sort key i repeats an earlier one. */
static inline s32 check_001BA630(u8 *data, s32 i) {
    s32 j;

    for (j = 0; j < i; j++) {
        if (data[i + 0xCB6] == data[j + 0xCB6]) {
            break;
        }
    }
    return j < i;
}

/* The trunk's compare function: the chosen sort keys in turn, each key once. */
s32 lSzDuel_SortFunc1(s32 lhs, s32 rhs) {
    u8 *data = duelState.b;
    s32 i;
    s32 result = 0;

    i = 0;
    do {
        if (i == 0 || !check_001BA630(data, i)) {
            result = DECK_KEY(data[i + 0xCB6])(DECK_ELEMENT(lhs), DECK_ELEMENT(rhs));
            if (result != 0) {
                break;
            }
        }
        i++;
    } while (i < 3);
    return result;
}

/* The deck's compare function: the chosen sort keys in turn, each key once. */
s32 lSzDuel_SortFunc2(s32 lhs, s32 rhs) {
    u8 *base = duelState.b;
    s32 i;
    s32 j;
    s32 result = 0;

    i = 0;
    do {
        if (i != 0) {
            for (j = 0; j < i; j++) {
                if ((base + i)[0xCB9] == (base + j)[0xCB9]) {
                    break;
                }
            }
            if (j < i) {
                continue;
            }
        }
        result = DECK_KEY((base + i)[0xCB9])(DECK_ELEMENT(lhs), DECK_ELEMENT(rhs));
        if (result != 0) {
            break;
        }
    } while (++i < 3);
    return result;
}

/* Compares two cards by whether they are new to the trunk (new ones first, empty slots last). */
s32 lSzDuel_NewComerCmp(u16 *a, u16 *b) {
    s32 side;
    s32 cardB;
    s32 keyA;
    s32 keyB;
    s32 cardA;
    s32 ret;

    cardA = *a;
    side = DeckBuildingSide;
    cardB = *b;
    if (cardA == 0x3E7) {
        keyA = 2;
    } else {
        keyA = SzData_IsBagNew(side, cardA) ? 0 : 1;
    }
    if (cardB == 0x3E7) {
        keyB = 2;
    } else {
        keyB = SzData_IsBagNew(side, cardB) ? 0 : 1;
    }
    if (keyB < keyA) {
        ret = 1;
    } else {
        ret = (keyA < keyB) ? -1 : 0;
    }
    return ret;
}

/* A card's class byte, or 0x7FFFFFFF for no card. */
static inline s64 value_001BA8A0(u8 *entry) {
    if (entry != NULL) {
        return (s32)*entry;
    }
    return 0x7FFFFFFF;
}

/* Compares two cards by class. */
s32 lSzDuel_ClassCmp(u16 *a, u16 *b) {
    s64 keyB;
    s64 keyA;
    s32 cardB;
    CardConstInfo *infoA;
    CardConstInfo *infoB;

    cardB = *b;
    infoA = SzDuel_GetCardConstInfo(*a);
    infoB = SzDuel_GetCardConstInfo(cardB);
    keyA = value_001BA8A0((u8 *)infoA);
    keyB = value_001BA8A0((u8 *)infoB);
    if (keyB < keyA) {
        return 1;
    }
    return (keyA < keyB) ? -1 : 0;
}

typedef struct {
    u8 pad[0x6D4];
    u16 *values;
} Data_001BA930;

/* Compares two cards by name (their place in the name order table). */
s32 lSzDuel_NameCmp(u16 *lhs, u16 *rhs) {
    Data_001BA930 *data = (Data_001BA930 *)duelState.b;
    s32 cardB;
    s64 keyA;
    s64 keyB;
    s32 cardA;
    s32 ret;

    cardA = *lhs;
    cardB = *rhs;
    if (cardA == 0x3E7) {
        keyA = 0x7FFFFFFF;
    } else {
        keyA = (s32) data->values[cardA];
    }
    if (cardB == 0x3E7) {
        keyB = 0x7FFFFFFF;
    } else {
        keyB = (s32) data->values[cardB];
    }
    if (keyB < keyA) {
        ret = 1;
    } else {
        ret = (keyA < keyB) ? -1 : 0;
    }
    return ret;
}

/* Compares two cards by attack. */
s32 lSzDuel_APCmp(u16 *a, u16 *b) {
    s32 keyB;
    s32 keyA;
    s32 cardB;
    CardConstInfo *infoA;
    CardConstInfo *infoB;

    cardB = *b;
    infoA = SzDuel_GetCardConstInfo(*a);
    infoB = SzDuel_GetCardConstInfo(cardB);
    keyA = -1;
    if (infoA != NULL) {
        keyA = infoA->apWithFlags & 0x1FFF;
    }
    keyB = (infoB != NULL) ? (infoB->apWithFlags & 0x1FFF) : -1;
    if (keyA < keyB) {
        keyB = 1;
    } else {
        keyB = (keyB < keyA) ? -1 : 0;
    }
    return keyB;
}

/* Compares two cards by defence. */
s32 lSzDuel_DPCmp(u16 *a, u16 *b) {
    s32 keyB;
    s32 keyA;
    s32 result;
    s32 cardB;
    CardConstInfo *infoA;
    CardConstInfo *infoB;

    cardB = *b;
    infoA = SzDuel_GetCardConstInfo(*a);
    infoB = SzDuel_GetCardConstInfo(cardB);
    keyA = -1;
    if (infoA != NULL) {
        keyA = infoA->dpWithFlags & 0x1FFF;
    }
    if (infoB != NULL) {
        keyB = infoB->dpWithFlags & 0x1FFF;
    } else {
        keyB = -1;
    }
    if (keyA < keyB) {
        result = 1;
    } else {
        result = (keyB < keyA) ? -1 : 0;
    }
    return result;
}

/* Compares two cards by attribute. */
s32 lSzDuel_AttrCmp(u16 *a, u16 *b) {
    CardConstInfo *card0;
    CardConstInfo *card1;
    s32 rank0;
    s32 rank1;
    s32 cardId1;

    cardId1 = *b;
    card0 = SzDuel_GetCardConstInfo(*a);
    card1 = SzDuel_GetCardConstInfo(cardId1);
    rank0 = 0x7FFFFFFF;
    rank1 = 0x7FFFFFFF;
    if (card0 != NULL) {
        rank0 = SzDuel_Kind2Attr((s32) card0->kind >> 5, card0->lvAttr & 0xF);
    }
    if (card1 != NULL) {
        rank1 = SzDuel_Kind2Attr((s32) card1->kind >> 5, card1->lvAttr & 0xF);
    }
    if (rank1 < rank0) {
        return 1;
    }
    return (rank0 < rank1) ? -1 : 0;
}

typedef struct Info_001BAB60 {
    u8 padding[2];
    u8 low : 4;
    u8 rank : 4;
} Info_001BAB60;

/* A card's level, or 0x7FFFFFFF for no card. */
static inline s64 rank_001BAB60(void *entry) {
    if (entry != NULL) {
        return (s32)((Info_001BAB60 *)entry)->rank;
    }
    return 0x7FFFFFFF;
}

/* Compares two cards by level. */
s32 lSzDuel_LevelCmp(u16 *a, u16 *b) {
    s64 keyB;
    s64 keyA;
    s32 cardB;
    CardConstInfo *infoA;
    CardConstInfo *infoB;
    s32 result;

    cardB = *b;
    infoA = SzDuel_GetCardConstInfo(*a);
    infoB = SzDuel_GetCardConstInfo(cardB);
    keyA = rank_001BAB60(infoA);
    keyB = rank_001BAB60(infoB);
    if (keyB < keyA) {
        result = 1;
    } else if (keyA < keyB) {
        result = -1;
    } else {
        result = 0;
    }
    return result;
}

/* Compares two cards by deck cost. */
s32 lSzDuel_DeckCostCmp(u16 *a, u16 *b) {
    s64 keyB;
    s64 keyA;
    s32 cardB;
    CardConstInfo *infoA;
    CardConstInfo *infoB;

    cardB = *b;
    infoA = SzDuel_GetCardConstInfo(*a);
    infoB = SzDuel_GetCardConstInfo(cardB);
    if (infoA != NULL) {
        keyA = (s32) infoA->deckCost;
    } else {
        keyA = 0x7FFFFFFF;
    }
    if (infoB != NULL) {
        keyB = (s32) infoB->deckCost;
    } else {
        keyB = 0x7FFFFFFF;
    }
    if (keyB < keyA) {
        return 1;
    }
    return (keyA < keyB) ? -1 : 0;
}

/* Compares two cards by the side's leader rank with them (cards 0x2AB and up last). */
s32 lSzDuel_RankCmp(u16 *a, u16 *b) {
    DECK_EE(extern s64 SzData_GetRank(u8, s32);)
    u8 side;
    s32 cardB;
    s32 keyA;
    s32 keyB;
    s32 cardA;

    cardA = *a;
    side = DeckBuildingSide;
    cardB = *b;
    if ((s32) cardA >= 0x2AB) {
        keyA = 0x7FFFFFFF;
    } else {
        keyA = (s32) SzData_GetRank(side, cardA);
    }
    if ((s32) cardB >= 0x2AB) {
        keyB = 0x7FFFFFFF;
    } else {
        keyB = (s32) SzData_GetRank(side, cardB);
    }
    if (keyB < keyA) {
        return 1;
    }
    return (keyA < keyB) ? -1 : 0;
}

/* Compares two cards by card colour (monster, magic, trap...). */
s32 lSzDuel_CardColorCmp(u16 *a, u16 *b) {
    s32 type0;
    s32 type1;
    s32 id1;
    CardConstInfo *card0;
    CardConstInfo *card1;
    s32 result;

    id1 = *b;
    card0 = SzDuel_GetCardConstInfo(*a);
    card1 = SzDuel_GetCardConstInfo(id1);

    type0 = card0 != NULL ? card0->kind >> 5 : 0x7FFFFFFFLL;
    type1 = card1 != NULL ? card1->kind >> 5 : 0x7FFFFFFFLL;

    if (type0 != 0x7FFFFFFFLL) {
        if (type0 != 0 || card0->effectId == 0xFFFF) {
            type0 += 6;
        }
    }
    if (type1 != 0x7FFFFFFFLL) {
        if (type1 != 0 || card1->effectId == 0xFFFF) {
            type1 += 6;
        }
    }
    if (type1 < type0) {
        result = 1;
    } else {
        result = type0 < type1 ? -1 : 0;
    }
    return result;
}

/* Compares two cards by card number. */
s32 lSzDuel_NumberCmp(u16 *a, u16 *b) {
    u16 cardA;
    u16 cardB;
    s32 result;

    cardA = *a;
    cardB = *b;
    if ((s32) cardA > (s32) cardB) {
        result = 1;
    } else {
        result = ((s32) cardA < (s32) cardB) ? -1 : 0;
    }
    return result;
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws the deck-building screen. */
void SzDuel_DrawBuildDeck(void) {
    RhBase_SetVifPacketArea(SzDuel_DrawBuildDeck_Pipe(RhBase_GetVifPacketArea()));
}
#endif

#ifdef DOTR_DREAMCAST
static s32 deck_detail_card(const DuelState *state, unsigned side) {
    if(side)
        return state->deckList[state->deckTop + state->deckRow];
    if(state->mode)
        return state->trunkList[state->trunkTop + state->trunkRow];

    s32 card = state->digit[1] + (state->digit[0] + state->digit[2]) * 10;
    if(card >= 854) return -1;
    s32 count = SzData_GetBagCount(DeckBuildingSide, card, -1);
    s32 seen = SzData_GetLookFlag(DeckBuildingSide, card);
    return count > 0 || seen ? card : -1;
}

unsigned dotr_native_deck_detail_pictures(dotr_native_picture_t pictures[2]) {
    const DuelState *state = &duelState.s;
    if(!state->scroll)
        return 0;
    unsigned side = state->scroll < 0;
    s32 card = deck_detail_card(state, side);
    return dotr_native_basic_detail_picture(card, state->scroll, side, &pictures[side])
        ? 1u << side : 0;
}
#include "deck_frame_dc.inc"
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws the deck-building screen: background, trunk, deck, cursors, card details and the dialogs over them. */
s32 SzDuel_DrawBuildDeck_Pipe(s32 packet) {
    extern s16 D_00318122;
    DECK_EE(extern void RhBase_AssignRenderFrame();)
    extern s32 lSzDuel_DrawBuildDeck_Title_Pipe();
    extern s32 lSzDuel_DrawBuildDeck_Library_Pipe();
    extern s32 func_001BDAF0();
    extern s32 lSzDuel_DrawBuildDeck_Bag_Pipe();
    extern s32 lSzDuel_DrawBuildDeck_Deck_Pipe();
    extern s32 lSzDuel_DrawBuildDeck_DeckCursor_Pipe();
    extern s32 lSzDuel_DrawBuildDeck_Reincarnation_Pipe();
    DECK_EE(extern s32 lSzDuel_DrawBuildDeck_Password_Pipe();)
    extern s32 lSzDuel_DrawBuildDeck_PasswordFail_Pipe();
    extern s32 lSzDuel_DrawBuildDeck_PasswordDone_Pipe();
    extern s32 lSzDuel_DrawBuildDeck_Caution_Pipe();
    u8 *state;
#ifndef DOTR_DREAMCAST
    s32 player;
    s32 flag;
#endif
    s32 value;
#ifndef DOTR_DREAMCAST
    s32 position;
#endif
    s32 result;

#ifndef DOTR_DREAMCAST
    player = DeckBuildingSide;
#endif
    state = duelState.b;
    RhBase_AssignRenderFrame(5, 2, 0x32);
    packet = (s32)RhBase_EnableRenderFrame((void *)packet);
    value = lSzDuel_DrawBuildDeck_Title_Pipe(
        DECK_WORD(RhBase_MaskFBuffer((void *)lSzDuel_DrawBuildDeck_Base_Pipe((s32)RhBase_MaskFBuffer(
                          (void *)SzDuel_StartWindowSessionWithPalette_Pipe((s32)RhBase_DisableRenderFrame(RhBase_ClearRenderFrame((u8 *)packet, NULL)), 2),
                          0xFF000000)),
                      0)),
        D_00318122, 0);
    if (D_00318122 > 0x140) {
        value = lSzDuel_DrawBuildDeck_Library_Pipe(value, *(s16 *)(state + 0xC92), 0);
    }
    if (*(s16 *)(state + 0xC92) > 0) {
#ifdef DOTR_DREAMCAST
        s32 selected = deck_detail_card(&duelState.s, 0);
        if(selected >= 0)
            value = func_001BDAF0(value, selected, duelState.s.scroll, 0, 0,
                                   duelState.s.mode == 1, 0, 1);
#else
        if (state[0xD5D] == 0) {
            flag = 0;
            position = state[0xD61] + (state[0xD60] + state[0xD62]) * 10;
            if (SzData_GetBagCount(player, position, -1) > 0) {
                flag = 1;
            }
            if (SzData_GetLookFlag(player, position) != 0) {
                flag = 1;
            }
            if (flag != 0) {
                value = func_001BDAF0(value, position, *(s16 *)(state + 0xC92), 0, 0, 0, 0, 1);
            }
        } else {
            value = func_001BDAF0(value,
                                   (*(u16 **)(state + 0x6D8))[*(u16 *)(state + 0xC8A) + state[0xD5E]],
                                   *(s16 *)(state + 0xC92), 0, 0, (state[0xD5D] == 1) ? 1 : 0, 0, 1);
        }
#endif
    }
    if (*(s16 *)(state + 0xC92) > -0x140 && *(s16 *)(state + 0xC92) < 0x280) {
        value = lSzDuel_DrawBuildDeck_Bag_Pipe(value, *(s16 *)(state + 0xC92), 0);
    }
    if (*(s16 *)(state + 0xC92) < 0x140) {
        value = lSzDuel_DrawBuildDeck_Deck_Pipe(value, *(s16 *)(state + 0xC92), 0);
    }
    if (*(s16 *)(state + 0xC92) < 0) {
        value = func_001BDAF0(value,
#ifdef DOTR_DREAMCAST
                               deck_detail_card(&duelState.s, 1),
#else
                               (*(u16 **)(state + 0x6DC))[*(u16 *)(state + 0xC8E) + state[0xD5F]],
#endif
                               *(s16 *)(state + 0xC92), 0, 1, (state[0xD5D] == 6) ? 1 : 0, 0, 0);
    }
    result = lSzDuel_DrawBuildDeck_Ghost_Pipe(value, *(s16 *)(state + 0xC92), 0);
    switch (state[0xD5D]) {
    case 2:
    case 3:
        result = lSzDuel_DrawBuildDeck_BagCursor_Pipe(result, *(s16 *)(state + 0xC92), 0, state[0xD5E]);
        break;
    case 4:
    case 5:
        result = lSzDuel_DrawBuildDeck_DeckCursor_Pipe(result, *(s16 *)(state + 0xC92), 0, state[0xD5F]);
        break;
    case 7:
        result = lSzDuel_DrawBuildDeck_Reincarnation_Pipe(result, 0, 0);
        break;
    case 8:
        result = lSzDuel_DrawBuildDeck_ReincarnationDone_Pipe(result, 0, 0);
        break;
    case 9:
        result = lSzDuel_DrawBuildDeck_Password_Pipe(result, 0, 0);
        break;
    case 10:
        result = lSzDuel_DrawBuildDeck_PasswordSuccess_Pipe(result, 0, 0);
        break;
    case 11:
        result = lSzDuel_DrawBuildDeck_PasswordFail_Pipe(result, 0, 0);
        break;
    case 12:
        result = lSzDuel_DrawBuildDeck_PasswordDone_Pipe(result, 0, 0);
        break;
    case 13:
        result = lSzDuel_DrawBuildDeck_Caution_Pipe(result, 0, 0);
        break;
    }
    SzMsg_Free(0);
    RhBase_FreeRenderFrame();
    return result;
}

typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Tag_001BB260;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Color_001BB260;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001BB260;

typedef struct {
    Color_001BB260 color;
    Vertex_001BB260 xyz;
} Point_001BB260;

typedef struct {
    u64 tag[2];
    Point_001BB260 points[4];
    u64 end;
} Packet_001BB260;

typedef struct {
    u8 b, g, r, a;
} Source_001BB260;

/* Sets two vertex colours from `src`. */
static inline void set_color_001BB260(Color_001BB260 *a, Color_001BB260 *b,
                                      Source_001BB260 *src) {
    a->r = b->r = src->r;
    a->g = b->g = src->g;
    a->b = b->b = src->b;
    a->a = b->a = src->a;
    a->q = b->q = 1.0f;
}

/* Sets a screen vertex at (x, y) at the windows' depth. */
static inline void set_xyz_001BB260(Vertex_001BB260 *v, s32 x, s32 y) {
    v->x = (x + 0x6C0) << 4;
    v->y = (y + 0x720) << 4;
    v->z = duelState.s.depth;
    v->fog = 0;
}

/* Draws the deck-building screen's background gradient. */
s32 lSzDuel_DrawBuildDeck_Base_Pipe(s32 out) {
    extern u8 D_002BE850[];
    Source_001BB260 *colors = (Source_001BB260 *)D_002BE850;
    s32 width = 0x140;
    s32 height = 0x1C0;
    Packet_001BB260 packet __attribute__((aligned(8)));

    ((Tag_001BB260 *)packet.tag)->flags = 0x14;
    ((Tag_001BB260 *)packet.tag)->count = 8;
    ((Tag_001BB260 *)packet.tag)->registers = 0x41414141;
    ((Tag_001BB260 *)packet.tag)->padding = 0;
    set_color_001BB260(&packet.points[0].color, &packet.points[2].color, &colors[0]);
    set_color_001BB260(&packet.points[1].color, &packet.points[3].color, &colors[1]);
    set_xyz_001BB260(&packet.points[0].xyz, 0, 0);
    set_xyz_001BB260(&packet.points[1].xyz, width, 0);
    set_xyz_001BB260(&packet.points[2].xyz, 0, height);
    set_xyz_001BB260(&packet.points[3].xyz, width, height);
    out = ExSortPrim_Pipe(out, (s32)packet.tag, 0, 0);
    set_color_001BB260(&packet.points[0].color, &packet.points[2].color, &colors[1]);
    set_color_001BB260(&packet.points[1].color, &packet.points[3].color, &colors[0]);
    set_xyz_001BB260(&packet.points[0].xyz, width, 0);
    set_xyz_001BB260(&packet.points[1].xyz, width * 2, 0);
    set_xyz_001BB260(&packet.points[2].xyz, width, height);
    set_xyz_001BB260(&packet.points[3].xyz, width * 2, height);
    return ExSortPrim_Pipe(out, (s32)packet.tag, 0, 0);
}

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

typedef int DotrCaptionTitleWord;
#ifdef DOTR_DREAMCAST
#define func_001B4780_b lSzDuel_DrawWindow_Frame_Pipe
#define func_001B6F70_b(p,x,y,f,flags,n,t,c) SzDuel_DrawWindow_Font_Pipe(p,x,y,f,flags,n,(s8 *)(t),(u8 *)(c))
#else
extern DotrCaptionTitleWord func_001B4780_b(DotrCaptionTitleWord cursor, int a1, int a2, int a3, int x, int y, int a6, int a7, long a8);
extern DotrCaptionTitleWord func_001B6F70_b(DotrCaptionTitleWord cursor, int x, int y, int font, int flags, int n, const char *text, int c);
#endif
typedef int DotrCaptionAddress;
struct DotrCaptionControl {
    char unknown_000[0x6d0];
    DotrCaptionAddress work;
    char unknown_6d4[4];
    unsigned short *list_cards;
    unsigned short *deck_cards;
    char unknown_6e0[0xc58 - 0x6e0];
    int pic_z;
    char unknown_c5c[0xc8a - 0xc5c];
    unsigned short list_cursor;
    char unknown_c8c[2];
    unsigned short deck_cursor;
    char unknown_c90[2];
    short slide;
    char unknown_c94[0xcc2 - 0xc94];
    char pass[8];
    char unknown_cca[0xd36 - 0xcca];
    unsigned char choice;
    char unknown_d37[0xd57 - 0xd37];
    unsigned char step;
    char unknown_d58[0xd5c - 0xd58];
    unsigned char side;
    unsigned char mode;
    unsigned char list_top;
    unsigned char deck_top;
    unsigned char grid_top;
    unsigned char grid_col;
    unsigned char grid_row;
};
extern struct DotrCaptionControl D_00317490_1bb6d0;
extern char D_002BEF80[];
extern char D_00290080_1bb6d0[];
#ifdef DOTR_DREAMCAST
#define func_001B3CC0_b lSzDuel_DrawWindow_ExIcon_Pipe
#define func_001B6EA0_b SzDuel_DrawWindow_FontDigit_Pipe
#else
extern DotrCaptionTitleWord func_001B3CC0_b(DotrCaptionTitleWord cursor, char *def, int x, int y, int a4, int a5, int a6,
                                                int a7, int a8, int a9, int a10, int a11, int a12, int a13);
extern DotrCaptionTitleWord func_001B6EA0_b(DotrCaptionTitleWord cursor, int x, int y, int a, int flags, int width, int value);
#endif

/* Draws the deck-building title bar: deck number, card count and deck cost. */
int lSzDuel_DrawBuildDeck_Title_Pipe(int cursor, int x, int y)
{
    int side;
    int deck;
    char *text;
    int px;
    int py;
    int qx;
    int qy;

    side = D_00317490_1bb6d0.side;
    deck = SzData_GetCurrentDeck(side);
    text = D_002BEF80 + 2;
    px = x + 224;
    py = y + 32;

    cursor = lSzDuel_DrawWindow_Base_Pipe(cursor, px, py, 6, 1);
    cursor = func_001B4780_b(cursor, -1, 115, 4, px, py, 21, 2, 1);
    px = x + 320;
    py = y + 39;
    cursor = func_001B6F70_b(cursor, px, py, 2, 3, func_0019BEF0(text), text, 0);
    px = x + 432;
    py = y + 16;
    cursor = func_001B4780_b(cursor, 12, -1, 11, px, py, -128, -48, 1);
    px = x + 2202;
    py = y + 1848;
    cursor = func_001B3CC0_b(cursor, D_00290080_1bb6d0 + 2330, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    qx = x + 2172;
    qy = y + 1866;
    cursor = func_001B3CC0_b(cursor, D_00290080_1bb6d0 + 2160, qx, qy, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    qx = x + 464;
    qy = y + 44;
    cursor = func_001B6EA0_b(cursor, qx, qy, 1, 0, 4, SzData_GetDeckCost(side, deck));
    qx = x + 2236;
    qy = y + 1866;
    cursor = func_001B3CC0_b(cursor, D_00290080_1bb6d0 + 2050, qx, qy, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    qx = x + 528;
    qy = y + 44;
    return func_001B6EA0_b(cursor, qx, qy, 1, 0, 2, SzData_GetDeckCount(side, deck));
}

typedef struct Vertex_001BB940 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001BB940;

typedef struct Header_001BB940 {
    u16 type;
    u16 count;
    u32 pad;
    u64 registers;
} Header_001BB940;

typedef struct Packet_001BB940 {
    u64 tag;
    Header_001BB940 header;
    u8 r, g, b, a;
    f32 q;
    Vertex_001BB940 first;
    Vertex_001BB940 second;
} Packet_001BB940;

typedef union Color_001BB940 {
    f32 value;
    u8 bytes[4];
} Color_001BB940;

extern u8 duelIcons[]; /* original: gSzDuel_Icon */
extern u8 D_00290828[];
extern u8 D_00290832[];
extern u8 D_00290896[];
extern u8 D_002908A0[];
extern u8 D_00290A6C[];
extern u8 D_00290AA8[];
extern u8 D_00290AB2[];
extern u8 D_00290ABC[];
extern u8 D_00290AC6[];
extern s8 *sortKeyNames[]; /* original: gSzDuel_apchSortKey */
extern Color_001BB940 D_00291360;
extern u8 D_002BE8A4[];
extern char D_002BEF8D[];
extern char D_002BEF93[];
extern u8 DeckBuildingSide;
extern u8 BuildDeckHorizontalCursorIndex;
extern u16 D_00318118;

/* Draws a filled rectangle. */
static inline s32 rectangle_001BB940(s32 cursor, Packet_001BB940 *packet,
                                    s32 x, s32 y, u8 *data) {
    ((Header_001BB940 *)(s32)&packet->header)->count = 6;
    ((Header_001BB940 *)(s32)&packet->header)->type = 3;
    ((Header_001BB940 *)(s32)&packet->header)->registers = 0x441;
    ((Header_001BB940 *)(s32)&packet->header)->pad = 0;
    packet->r = 0xA0;
    packet->g = 0xA0;
    packet->b = 0xA0;
    packet->a = 0x80;
    packet->q = 1.0f;
    packet->first.x = (x + 0x6CA) << 4;
    packet->first.y = (y + 0x738) << 4;
    packet->first.z = *(s32 *)(data + 0xC58);
    packet->first.fog = 0;
    packet->second.x = (x + 0x6F2) << 4;
    packet->second.y = (y + 0x739) << 4;
    packet->second.z = *(s32 *)(data + 0xC58);
    packet->second.fog = 0;
    return ExSortPrim_Pipe(cursor, (s32)&packet->header, 0, 0);
}

/* Whether a deck has 40 cards and a leader. */
static inline s32 ready_001BB940(s32 player, s32 deck) {
    s32 count;
    s32 card;

    count = SzData_GetDeckCount(player, deck);
    card = SzData_GetLeader(player, deck);
    return (count >= 0x28 && card != 0x3E7) ? 1 : 0;
}
#pragma opt_propagation off

/* Draws the trunk list at (left, top): its title, sort keys, cards and scroll bar. */
s32 lSzDuel_DrawBuildDeck_Bag_Pipe(s32 out, s32 left, s32 top) {
    extern s32 lSzDuel_DrawWindow_ExBoard_Pipe();
    extern s32 SzDuel_DrawWindow_FontDigit_Pipe();
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe();)
    extern u8 D_0029086E[];
    extern char D_002BEF9D[];
    u8 *data;
    s32 player;
    u8 *color;
    s8 *sortText;
    s32 special;
    char *titleText;
    char *descText;
    s32 cursor;
    s32 sortIndex;
    s32 selection;
    Packet_001BB940 packet;
    Color_001BB940 shine;
    s32 enabled;
    u8 *sortData;
    s32 sortX;
    s32 sortY;
    s32 numY;
    s32 style;
    s32 sortCursor;
    s32 flags;
    s32 textX;
    s32 textY;
    s32 numX;
    s32 cardX;
    s32 cardY;
    s32 cardIndex;
    s32 deckCursor;
    s32 actionCursor;
    s32 eligible;
    s32 barX;
    s32 barY;
    s32 pageX;
    s32 pageY;

    data = duelState.b;
    player = DeckBuildingSide;
    special = ((BuildDeckHorizontalCursorIndex == 3) || (data[0xD5D] == 2)) ? 1 : 0;
    enabled = 0;
    if (special != 0) {
        if (SzPad_Check(0, 1, 0x100) != 0) {
            enabled = 1;
        }
    }
    selection = enabled != 0 ? 1 : 0;
    color = NULL;
    if (selection != 0) {
        color = D_002BE8A4;
    } else {
        color = NULL;
    }
    titleText = D_002BEF8D;
    if (data[0xD5D] == 2) {
        descText = D_002BEF93;
    } else {
        descText = D_002BEF98;
    }
    sortText = sortKeyNames[data[0xCB6 + selection]];
    textX = left + 0x10;
    textY = top + 0x10;
    out = lSzDuel_DrawWindow_Frame_Pipe(out, 0xC, -1, 11, textX, textY, -0xC0, -0x30, 1);
    textX = left + 0x70;
    textY = top + 0x1F;
    cursor = SzDuel_DrawWindowText_Pipe(out, textX, textY, 2, 3, (s8 *)titleText, NULL);
    cursor = lSzDuel_DrawWindow_Frame_Pipe(cursor, 0xC, -1, 5, left + 0x10, top + 0x40, -0x40, -0x14, 1);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_0029086E, left + 0x6D2, top + 0x762,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    {
        s32 c = cursor;
        s32 x = left + 0x27;
        s32 y = top + 0x44;
        cursor = SzDuel_DrawBagCount_Pipe(c, x, y, player);
    }
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, left + 0x10, top + 0x54, -0x40, -0x1C, -1, 0);
    if (special != 0) {
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290AA8, left + 0x6D5, top + 0x77D,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290828, left + 0x6EC, top + 0x77C,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, left + 0x50, top + 0x40, -0xF0, -0x30, -1, 0);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290896, left + 0x71E, top + 0x765,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    if (special != 0) {
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290ABC, left + 0x717, top + 0x77E,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    sortX = left + 0x738;
    sortY = top + 0x769;
    sortData = data + selection;
    sortIndex = 0;
    do {
        style = -1;
        if (sortData[0xCB6] == sortIndex) {
            style = selection != 0 ? 2 : 1;
        }
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, duelIcons + (sortIndex + 0xD1) * 10, sortX, sortY,
                            0, 1, 0, 0, 0, 0, 1, color, style, 0x80);
        sortIndex++;
        sortX += 0x10;
    } while (sortIndex < 10);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_002908A0, left + 0x7DA, top + 0x765,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    sortCursor = cursor;
    if (special != 0) {
        sortCursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290AC6, left + 0x7E3, top + 0x77E,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    textX = left + 0xC8;
    textY = top + 0x5E;
    flags = func_0019BEF0((char *)sortText);
    cursor = SzDuel_DrawWindow_Font_Pipe(sortCursor, textX, textY, 0, (color != NULL ? 8 : 0) | 3, flags, sortText, color);
    cardX = left + 8;
    cardY = top + 0x70;
    cardIndex = 0;
    do {
        cursor = (s32) lSzDuel_DrawBuildDeck_Card_Pipe((void *) cursor, (*(u16 **)(data + 0x6D8))[*(u16 *)(data + 0xC8A) + cardIndex],
                            cardX, cardY, 0, 1);
        cardIndex++;
        cardY += 0x36;
    } while (cardIndex < 5);
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, left + 0x10, top + 0x17E, -0xEC, -0x32, -1, 0);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290832, left + 0x6EC, top + 0x8A2,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    deckCursor = cursor;
    if (special != 0) {
        actionCursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290AB2, left + 0x6D5, top + 0x8A7,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        actionCursor = lSzDuel_DrawWindow_ExIcon_Pipe(actionCursor, D_00290A6C, left + 0x6D7, top + 0x8BA,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        {
            s32 c = actionCursor;
            s32 x = left + 0x2C;
            s32 y = top + 0x19D;
            deckCursor = SzDuel_DrawWindowText_Pipe(c, x, y, 1, 0, (s8 *)descText, NULL);
        }
    }
    if (special != 0) {
        eligible = SzData_GetBagCount(player, (*(u16 **)(data + 0x6D8))[*(u16 *)(data + 0xC8A) + data[0xD5E]], 3);
        if (SzFile_InqRequestEx() != 0) {
            eligible = 0;
        }
        if (Taku_Get_Duel5_flg() < 5) {
            eligible = 0;
        }
        if (!ready_001BB940(player, 0) && !ready_001BB940(player, 1) && !ready_001BB940(player, 2)) {
            eligible = 0;
        }
        if (eligible > 0) {
            shine = D_00291360;
            shine.bytes[3] = D_00318118 >> 8;
            titleText = D_002BEF9D;
            textX = left + 0xA4;
            textY = top + 0x191;
            deckCursor = SzDuel_DrawWindowText_Pipe(deckCursor, textX, textY, 0, 3, (s8 *)titleText, &shine);
        }
    }
    barX = left + 0xFC;
    barY = top + 0x17E;
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(deckCursor, 2, barX, barY, -0x3C, -0x32, -1, 0);
    cursor = rectangle_001BB940(cursor, &packet, barX, barY, data);
    pageX = left + 0x11A;
    pageY = top + 0x186;
    cursor = SzDuel_DrawWindow_FontDigit_Pipe(cursor, pageX, pageY, 1, 2, 3, *(u16 *)(data + 0xC8A) + data[0xD5E] + 1);
    return SzDuel_DrawWindow_FontDigit_Pipe(cursor, pageX, pageY + 0x17, 1, 2, 3, *(u16 *)(data + 0xC8C));
}

typedef struct Vertex_001BC350 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001BC350;

typedef struct Header_001BC350 {
    u16 type;
    u16 count;
    u32 pad;
    u64 registers;
} Header_001BC350;

typedef struct Packet_001BC350 {
    Header_001BC350 header;
    u8 r, g, b, a;
    f32 q;
    Vertex_001BC350 first;
    Vertex_001BC350 second;
} Packet_001BC350;
extern u8 D_0029095E[];
extern u8 D_00290968[];
extern u8 D_00290972[];
extern char D_002BEFAB[];

/* Draws a filled rectangle. */
static inline s32 rectangle_001BC350(s32 cursor, Packet_001BC350 *packet,
                                    s32 x, s32 y, u8 *data) {
    ((Header_001BC350 *)(s32)&packet->header)->count = 6;
    ((Header_001BC350 *)(s32)&packet->header)->type = 3;
    ((Header_001BC350 *)(s32)&packet->header)->registers = 0x441;
    ((Header_001BC350 *)(s32)&packet->header)->pad = 0;
    packet->r = 0xA0;
    packet->g = 0xA0;
    packet->b = 0xA0;
    packet->a = 0x80;
    packet->q = 1.0f;
    packet->first.x = (x + 0x6CA) << 4;
    packet->first.y = (y + 0x738) << 4;
    packet->first.z = *(s32 *)(data + 0xC58);
    packet->first.fog = 0;
    packet->second.x = (x + 0x6F2) << 4;
    packet->second.y = (y + 0x739) << 4;
    packet->second.z = *(s32 *)(data + 0xC58);
    packet->second.fog = 0;
    return ExSortPrim_Pipe(cursor, (s32)&packet->header, 0, 0);
}
#pragma alignlabel off

/* Draws the deck list at (left, top): the leader's portrait, sort keys, cards and page. */
s32 lSzDuel_DrawBuildDeck_Deck_Pipe(s32 out, s32 left, s32 top) {
    extern u8 D_00290A76[];
    extern s32 lSzDuel_DrawWindow_ExBoard_Pipe();
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe();)
    extern s32 SzDuel_DrawWindow_FontDigit_Pipe();
    u8 *data;
    s32 deckX;
    u8 *color;
    s32 baseX;
    s32 cursor;
    s32 leader;
    char *deckText;
    s8 *sortText;
    s32 state;
    s32 flags;
    s32 special;
    char *actionText;
    Packet_001BC350 packet;
    s32 sortIndex;
    s32 deckY;
    u8 *sortData;
    s32 sortY;
    s32 textX;
    s32 textY;
    s32 sortCursor;
    s32 cardX;
    s32 cardY;
    s32 cardIndex;
    s32 barX;
    s32 barY;
    s32 pageX;
    s32 pageY;
    s32 actionCursor;
    s32 actionX;
    s32 actionY;
    s32 deckCursor;
    s32 selection;
    s32 enabled;
    s32 sortX;
    s32 style;

    leader = DeckBuildingSide;
    data = duelState.b;
    special = ((BuildDeckHorizontalCursorIndex == 4) || (data[0xD5D] == 5)) ? 1 : 0;
    enabled = 0;
    if (special != 0) {
        if (SzPad_Check(0, 1, 0x100) != 0) {
            enabled = 1;
        }
    }
    selection = enabled != 0 ? 1 : 0;
    color = NULL;
    if (selection != 0) {
        color = D_002BE8A4;
    } else {
        color = NULL;
    }
    deckText = D_002BEFAB;
    if (data[0xD5D] == 5) {
        actionText = D_002BEF93;
    } else {
        actionText = D_002BEF98;
    }
    sortText = sortKeyNames[data[0xCB9 + selection]];
    state = SzData_GetCurrentDeck(leader);
    baseX = left + 0x280;
    flags = 3;
    out = lSzDuel_DrawWindow_Frame_Pipe(out, -1, -1, 11, baseX - 0x50, top + 0x10, -0x40, -0x44, 1);
    cursor = lSzDuel_DrawWindow_PicMini_Pipe(out, leader, baseX - 0x4B, top + 0x15, 0x36, 0x3A,
                        *(s32 *)(data + 0xC58), 1);
    cursor = lSzDuel_DrawWindow_Frame_Pipe(cursor, -1, -1, 4, baseX - 0x4B, top + 0x15, -0x36, -0x3A, 1);
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, baseX - 0x50, top + 0x54, -0x40, -0x1C, -1, 0);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290828, baseX + 0x674, top + 0x77C,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    if (special != 0) {
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290AA8, baseX + 0x695, top + 0x77C,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, baseX - 0x140, top + 0x40, -0xF0, -0x30, -1, 0);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290896, baseX + 0x58E, top + 0x765,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    if (special != 0) {
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290ABC, baseX + 0x587, top + 0x77E,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    sortX = baseX + 0x5A8;
    sortY = top + 0x769;
    sortData = data + selection;
    sortIndex = 0;
    do {
        style = -1;
        if (sortData[0xCB9] == sortIndex) {
            style = selection != 0 ? 2 : 1;
        }
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, duelIcons + (sortIndex + 0xD1) * 10, sortX, sortY,
                            0, 1, 0, 0, 0, 0, 1, color, style, 0x80);
        sortIndex++;
        sortX += 0x10;
    } while (sortIndex < 10);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_002908A0, baseX + 0x64A, top + 0x765,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    sortCursor = cursor;
    if (special != 0) {
        sortCursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290AC6, baseX + 0x653, top + 0x77E,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    textX = baseX - 0xC8;
    textY = top + 0x5E;
    if (color != NULL) {
        flags |= 8;
    }
    cursor = SzDuel_DrawWindowText_Pipe(sortCursor, textX, textY, 0, flags, sortText, color);
    cardX = baseX - 0x138;
    cardY = top + 0x70;
    cardIndex = 0;
    do {
        s32 first;
        first = 0;
        if (*(u16 *)(data + 0xC8E) == 0) {
            if (cardIndex == 0) {
                first = 1;
            }
        }
        cursor = (s32) lSzDuel_DrawBuildDeck_Card_Pipe((void *) cursor, (*(u16 **)(data + 0x6DC))[*(u16 *)(data + 0xC8E) + cardIndex],
                            cardX, cardY, first != 0 ? 1 : 0, 0);
        cardIndex++;
        cardY += 0x36;
    } while (cardIndex < 5);
    barX = baseX - 0x138;
    barY = top + 0x17E;
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, barX, barY, -0x3C, -0x32, -1, 0);
    cursor = rectangle_001BC350(cursor, &packet, barX, barY, data);
    pageX = baseX - 0x11A;
    pageY = top + 0x186;
    cursor = SzDuel_DrawWindow_FontDigit_Pipe(cursor, pageX, pageY, 1, 2, 2, *(u16 *)(data + 0xC8E) + data[0xD5F] + 1);
    cursor = SzDuel_DrawWindow_FontDigit_Pipe(cursor, pageX, pageY + 0x17, 1, 2, 2, *(u16 *)(data + 0xC90));
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, 2, baseX - 0xFC, top + 0x17E, -0xEC, -0x32, -1, 0);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290832, baseX + 0x674, top + 0x8A2,
                        0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    deckCursor = cursor;
    if (special != 0) {
        deckCursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290AB2, baseX + 0x695, top + 0x8A7,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    if (special != 0) {
        actionCursor = lSzDuel_DrawWindow_ExIcon_Pipe(deckCursor, D_00290A6C, baseX + 0x699, top + 0x8BA,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        actionX = baseX - 0x4F;
        actionY = top + 0x19D;
        cursor = SzDuel_DrawWindowText_Pipe(actionCursor, actionX, actionY, 1, 0, (s8 *)actionText, NULL);
        deckCursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290A76, baseX + 0x5D8, top + 0x8A2,
                            0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    }
    deckX = baseX - 0xCE;
    deckY = top + 0x184;
    cursor = SzDuel_DrawWindowText_Pipe(deckCursor, deckX, deckY, 1, 0, (s8 *)deckText, NULL);
    cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_0029095E, baseX + 0x5D8, top + 0x8B4,
                        0, 1, 0, 0, 0, 0, state == 0 ? 1 : 0, 0, -1, 0x80);
    {
        s32 x = baseX + 0x608;
        s32 y = top + 0x8B4;
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290968, x, y, 0, 1, 0, 0, 0, 0, state == 1 ? 1 : 0, 0, -1, 0x80);
    }
    {
        s32 x = baseX + 0x638;
        s32 y = top + 0x8B4;
        return lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_00290972, x, y, 0, 1, 0, 0, 0, 0, state == 2 ? 1 : 0, 0, -1, 0x80);
    }
}

typedef struct Entry_001BCCE0 {
    u16 id;
    u8 progress;
    struct {
        u8 index : 5;
        s8 swap : 1;
        s8 mode : 1;
        s8 reverse : 1;
    } flags;
} Entry_001BCCE0;

extern struct Entry_001BA520 *D_00317B60;
#pragma alignlabel reset
#pragma opt_propagation reset

/* Draws the ghost cards flying over the lists. */
s32 lSzDuel_DrawBuildDeck_Ghost_Pipe(s32 packet, s32 left, s32 top) {
    Entry_001BCCE0 *entry;
    s32 lower;
    s32 upper;
    s32 i;
    s32 result;
    s32 to;
    s32 from;
    s32 remaining;
    u8 progress;
    u8 amount;

    result = packet;
    entry = (Entry_001BCCE0 *)D_00317B60;
    lower = left + 8;
    upper = left + 0x148;
    i = 0;
    do {
        progress = entry->progress;
        if (progress != 0) {
            amount = progress;
            if (entry->flags.reverse != 0) {
                amount = 0x80 - progress;
            }
            if (entry->flags.swap != 0) {
                to = lower;
                from = upper;
            } else {
                to = upper;
                from = lower;
            }
            result = lSzDuel_DrawBuildDeck_GhostCard_Pipe(result, entry->id,
                from + (((progress & 0xFF) * (to - from)) >> 7),
                top + 0x70 + entry->flags.index * 0x36,
                entry->flags.mode, amount);
            remaining = entry->progress - 0x10;
            entry->progress = remaining > 0 ? remaining : 0;
        }
        i++;
        entry++;
    } while (i < 8);
    return result;
}

typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Tag_001BCE20;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Color_001BCE20;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001BCE20;

typedef struct {
    u64 tag[2];
    Color_001BCE20 color;
    Vertex_001BCE20 vertex0;
    Vertex_001BCE20 vertex1;
    u64 end;
} Box_001BCE20;

typedef struct {
    u8 kind;
    u8 pad1;
    u8 attribute : 4;
    u8 level : 4;
    u8 stars;
    u16 link;
    u8 pad6[2];
    u16 attack;
    u16 defense;
} Card_001BCE20;

/* Draws one card row of a list: picture, name, attack/defence, level, count. */
void *lSzDuel_DrawBuildDeck_Card_Pipe(void *packet, s32 card, s32 x, s32 y, s32 flag, s32 flag2) {
    DECK_EE(extern s32 *SzMsg_GetInfo(s32);)
    DECK_EE(extern s32 SzMsg_DrawRatioX_Pipe(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe(s32, s32, s32, s32, s32, s32, s8 *, s32);)
    extern s32 SzDuel_DrawWindow_FontDigit_Pipe(s32, s32, s32, s32, s32, s32, s32);
    extern s32 lSzDuel_DrawWindow_ExBoard_Pipe(s32, s32, s32, s32, s32, s32, s32, s32);
    extern s32 lSzDuel_DrawWindow_Emblem_Pipe(s32, s32, s32, s32, s32, s32);
#ifndef DOTR_DREAMCAST
    extern s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32, void *, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32);
#endif
    DECK_EE(extern s32 SzDuel_Type2Attr(s32, s32);)
    DECK_EE(extern s32 lSzDuel_DrawWindow_Frame_Pipe(s32, s32, s32, s32, s32, s32, s32, s32, s32);)
    DECK_EE(extern s32 SzData_GetRank();)
    extern u8 duelIcons[];
    extern u8 duelAttrIcons[];
    extern char D_002BEFB7[];
    extern char gSzDuel_aicolMsg[];
    extern char D_002BE948[];
    extern s32 D_00290A12;
    extern s32 D_002908E6;
    extern s32 D_002908BE;
    extern s32 D_002908C8;
#ifdef DOTR_DREAMCAST
    extern u8 D_002908F0[];
#else
    extern s32 D_002908F0;
#endif
#ifdef DOTR_DREAMCAST
    extern u8 D_0029086E[];
#else
    extern s32 D_0029086E;
#endif
    extern s32 D_00290878;
    extern s32 D_0029097C;
    extern s32 D_00290986;
    extern s32 D_00290990;
    s32 player = DeckBuildingSide;
    u8 *state = duelState.b;
    s32 id = (s32)packet;
    Card_001BCE20 *data;
    s32 level;
    s32 rank;
    s32 w;
    u8 *sprite;
    s32 kind;
    s32 attr;
    s32 hint = 0;
    s8 *text;
    s32 px;
    s32 py;
    f32 scale;
    Box_001BCE20 box __attribute__((aligned(8)));
    s8 digit;

    data = (Card_001BCE20 *)SzDuel_GetCardConstInfo(card);
    level = SzData_GetCurrentDeck(player);
    scale = 1.0f;
    if (data == NULL) {
        return (void *)lSzDuel_DrawWindow_Frame_Pipe(id, flag ? 6 : -1, -1, 9, x, y, -0x130, -0x36, flag);
    }
    kind = data->kind >> 5;
    attr = data->kind & 0x1F;
    if (kind == 0) {
        sprite = duelIcons + attr * 10;
    } else {
        sprite = duelIcons + (kind + 0x14) * 10;
    }
    attr = SzDuel_Kind2Type(kind);
    rank = SzDuel_Type2Attr(attr, data->attribute);
    if (attr == 0 && data->link != 0xFFFF) {
        attr = 4;
    }
    id = RhText_SetTextureFlush(SzMsg_LoadFont_Pipe(id, 1, SzDuel_GetMsgName(card), 0, 0x16));
    id = lSzDuel_DrawWindow_Frame_Pipe(id, flag ? 6 : attr + 7, -1, 9, x, y, -0x130, -0x36, flag);
    if (SzData_IsBagNew(player, card) != 0) {
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A12, x + 0x6C8, y + 0x727, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    } else {
        id = SzDuel_DrawWindow_FontDigit_Pipe(id, x + 8, y + 7, 1, 0, 3, card);
    }
    if (kind == 0) {
        id = lSzDuel_DrawWindow_Emblem_Pipe(id, x + 0x28, y + 3, SzData_GetRank(player, card), 0, 0);
    }
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, sprite, x + 0x6C4, y + 0x73A, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, duelAttrIcons + rank * 10, x + 0x6DE, y + 0x73A, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    if (flag) {
        text = D_002BEFB7;
        px = x + 0xA0;
        py = y + 0x25;
        id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 0, 2, func_0019BEF0((char *)text), text, hint != 0 ? DECK_RGB(D_002BE944) : 0);
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, duelIcons + (level + 0xE3) * 10, x + 0x7C7, y + 0x730, 0, 1,
                           0, 0, 0, 0, 1, 0, -1, 0x80);
    } else {
        if (kind == 0) {
            id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_002908E6, x + 0x6F8, y + 0x743, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            id = SzDuel_DrawWindow_FontDigit_Pipe(id, x + 0x4E, y + 0x25, 1, 0, 2, data->level);
            id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_002908BE, x + 0x7B8, y + 0x723, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            id = SzDuel_DrawWindow_FontDigit_Pipe(id, x + 0x108, y + 5, 1, 0, 4, data->attack & 0x1FFF);
            id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_002908C8, x + 0x7B8, y + 0x733, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            id = SzDuel_DrawWindow_FontDigit_Pipe(id, x + 0x108, y + 0x15, 1, 0, 4, data->defense & 0x1FFF);
        }
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_002908F0, x + 0x728, y + 0x743, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        id = SzDuel_DrawWindow_FontDigit_Pipe(id, x + 0x7E, y + 0x25, 1, 0, 3, data->stars);
        px = x + 0x76D;
        py = y + 0x743;
        if (SzData_GetBagCount(player, card, -1) < 9) {
            id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_0029086E, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        } else {
            id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290878, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        }
        px = x + 0xC0;
        py = y + 0x25;
        id = SzDuel_DrawWindow_FontDigit_Pipe(id, px, py, 1, 0, 1, SzData_GetBagCount(player, card, hint != 0 ? -1 : 3));
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_0029097C, x + 0x78D, y + 0x743, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0xE0;
        py = y + 0x25;
        digit = SzData_GetBagCount(player, card, 0) + '0';
        id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, 1, &digit, hint != 0 ? DECK_RGB(D_002BE944) : 0);
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290986, x + 0x7AD, y + 0x743, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0x100;
        py = y + 0x25;
        digit = SzData_GetBagCount(player, card, 1) + '0';
        id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, 1, &digit, hint != 0 ? DECK_RGB(D_002BE944) : 0);
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290990, x + 0x7CD, y + 0x743, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0x120;
        py = y + 0x25;
        digit = SzData_GetBagCount(player, card, 2) + '0';
        id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, 1, &digit, hint != 0 ? DECK_RGB(D_002BE944) : 0);
    }
    px = x + 0x48;
    py = y + 3;
    id = lSzDuel_DrawWindow_ExBoard_Pipe(id, flag ? 6 : attr + 7, px, py, -0xB0, -0x20, -1, 0);
    w = ((s32 *)SzMsg_GetInfo(1))[3];
    if (w > 0xA8) {
        scale = 168.0f / (f32)w;
    }
    id = SzMsg_DrawRatioX_Pipe(id, 1, x + 0x4E, y + 9, scale, 1.0f, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    id = SzMsg_DrawRatioX_Pipe(id, 1, x + 0x4D, y + 8, scale, 1.0f, (s32)D_002BE944, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    id = SzMsg_DrawRatioX_Pipe(id, 1, x + 0x4C, y + 7, scale, 1.0f, (s32)D_002BE948, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    SzMsg_Free(1);
    if (flag2 != 0 && SzData_GetBagCount(player, card, 3) <= 0) {
        ((Tag_001BCE20 *)box.tag)->flags = 6;
        ((Tag_001BCE20 *)box.tag)->count = 3;
        ((Tag_001BCE20 *)box.tag)->registers = 0x441;
        ((Tag_001BCE20 *)box.tag)->padding = 0;
        ExAssignAlpha(box.tag, ExGetAlphaVal(2));
        box.color.r = 0x80;
        box.color.g = 0x80;
        box.color.b = 0x80;
        box.color.a = 0x40;
        box.color.q = 1.0f;
        box.vertex0.x = (x + 0x6C0) << 4;
        box.vertex0.y = (y + 0x720) << 4;
        box.vertex0.z = *(s32 *)(state + 0xC58);
        box.vertex0.fog = 0;
        box.vertex1.x = (x + 0x7F0) << 4;
        box.vertex1.y = (y + 0x756) << 4;
        box.vertex1.z = *(s32 *)(state + 0xC58);
        box.vertex1.fog = 0;
        id = ExSortPrim_Pipe(id, (s32)box.tag, 0, 0);
    }
    return (void *)id;
}

typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Tag_001BD8A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Color_001BD8A0;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_001BD8A0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001BD8A0;

typedef struct {
    u64 tag[2];
    Color_001BD8A0 color;
    u64 uv0;
    Vertex_001BD8A0 vertex0;
    u64 uv1;
    Vertex_001BD8A0 vertex1;
    u64 test;
    s64 texture0;
    s64 texture1;
    u64 clamp;
} Packet_001BD8A0;

/* Sets a sprite corner's texture coordinates. */
static inline void set_uv_001BD8A0(UV_001BD8A0 *p, s32 u, s32 v) {
    p->u = u;
    p->v = v;
}

/* Draws one ghost card: its list row rendered into a texture, drawn at (left, top) with alpha `alpha`. */
s32 lSzDuel_DrawBuildDeck_GhostCard_Pipe(s32 out, s32 card, s32 left, s32 top, s32 highlight, u8 alpha) {
    Packet_001BD8A0 packet __attribute__((aligned(8)));
    s32 width = 0x130;
    s32 height = 0x36;
    s32 x;
    s32 y;
    void *texture;
    s32 output;

    ((Tag_001BD8A0 *)packet.tag)->flags = 0x26;
    ((Tag_001BD8A0 *)packet.tag)->count = 5;
    ((Tag_001BD8A0 *)packet.tag)->registers = 0x42421;
    ((Tag_001BD8A0 *)packet.tag)->padding = 0;
    ((Tag_001BD8A0 *)packet.tag)->flags |= 0x800;
    ExAssignAlpha(packet.tag, 0x44 | ((s64)0x80 << 32));
    packet.color.r = 0x80;
    packet.color.g = 0x80;
    packet.color.b = 0x80;
    packet.color.a = alpha;
    packet.color.q = 1.0f;

    out = (s32)RhBase_EnableRenderFrame((void *)out);
    texture = lSzDuel_DrawBuildDeck_Card_Pipe(RhBase_ClearRenderFrame((u8 *)out, 0), card, 0, 0, highlight, 0);
    RhBase_GetTextureInfoForRender(&packet.texture0, &packet.texture1);
    output = RhText_SetTextureFlush((s32)RhBase_DisableRenderFrame(texture));

    x = left + 0x6C0;
    y = top + 0x720;
    set_uv_001BD8A0((UV_001BD8A0 *)&packet.uv0, 0, 0);
    set_uv_001BD8A0((UV_001BD8A0 *)&packet.uv1, width << 4, height << 4);
    packet.vertex0.x = (x << 4) - 8;
    packet.vertex0.y = (y << 4) - 8;
    packet.vertex0.z = duelState.s.depth;
    packet.vertex0.fog = 0;
    packet.vertex1.x = ((x + width) << 4) - 8;
    packet.vertex1.y = ((y + height) << 4) - 8;
    packet.vertex1.z = duelState.s.depth;
    packet.vertex1.fog = 0;
    return ExSortPrim_Pipe(output, (s32)packet.tag, 0, 0);
}

/* Draws the card-detail window frame. */
static inline s32 frame_001BDAF0(s32 id, s32 color, u32 x, u32 y) {
    extern s32 func_001B4780();

    return func_001B4780(id, color, -1, 0, x - 0xD, y - 0xF, -0x116, -0x104, 1);
}
#pragma opt_propagation off

/* Draws the card-detail window for `cardId` at (left, top): picture, name, stats, and its special, equip or ability
   page. */
s32 func_001BDAF0(s32 packet, s32 cardId, s32 left, s32 top, s32 rightSide, s32 arg5, s32 arg6, s32 arg7) {
    DECK_EE(extern s32 *func_001FEAB0(s32);)
    DECK_EE(extern s32 func_001FE660(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)
    DECK_EE(extern s32 func_001B6F70(s32, s32, s32, s32, s32, s32, s8 *, s32);)
    extern s32 func_001B65F0(s32, s32, s32, s32, s32, s32, s32, s32);
#ifndef DOTR_DREAMCAST
    extern s32 func_001B3CC0(s32, void *, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32);
#endif
    extern s32 func_001B4780();
    DECK_EE(extern u8 *func_001DD0E0(s32);)
    DECK_EE(extern s32 func_001BE5F0(s32, s32, s32, s32, s32);)
    DECK_EE(extern s32 func_001BF180(s32, s32, s32, s32, s32);)
    DECK_EE(extern s32 func_001BF2A0(s32, s32, s32, s32, s32, s32);)
    DECK_EE(extern s32 func_001BF470(s32, s32, s32, s32, s32, s32);)
    extern char D_002BEFC3[];
    extern char gSzDuel_aicolMsg[];
    extern char D_002BE944[];
    extern char D_002BE948[];
#ifdef DOTR_DREAMCAST
    extern u8 D_002BE94C[];
#else
    extern char D_002BE94C[];
#endif
    extern u8 D_00290ABC[];
    extern u8 D_00290828[];
    extern u8 D_00290AC6[];
    extern u8 D_00290832[];
#ifdef DOTR_DREAMCAST
    extern u8 D_00290A76[];
#else
    extern s32 D_00290A76;
#endif
    u8 *data;
    u8 *card;
    s8 *text;
    s32 xoff;
    s32 color;
    f32 scale;
    s32 id;
    s32 *info;
    s32 bx;
    s32 px;
    u8 *sel;
    s32 tx;
    s32 ty;

    data = duelState.b;
    card = func_001DD0E0(cardId);
    text = D_002BEFC3;
    xoff = (rightSide != 0) ? 0x280 : -0x140;
    color = 2;
    if (card != NULL) {
        scale = 1.0f;
        color = func_001DE020(card[0] >> 5);
        if (color == 0 && *(u16 *)(card + 4) != 0xFFFF) {
            color = 4;
        }
        color += 7;
        packet = func_001FD680(packet, 1, func_001DE210(cardId), 0, 0x16);
        id = func_0020F290(packet);
        bx = left + xoff;
        tx = bx + 0x14;
        ty = top + 0x2E;
        id = frame_001BDAF0(id, color, tx, ty);
        id = func_001B4780(id, color, -1, 4, bx + 0x27, top + 0x10, -0xF0, -0x1E, 1);
        info = func_001FEAB0(1);
        if (info[3] > 0xE6) {
            scale = 230.0f / (f32)info[3];
        }
        id = func_001FE660(id, 1, bx + 0xA1 - (s32)((f32)(info[3] >> 1) * scale), top + 0x15, scale, 1.0f,
                           (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        id = func_001FE660(id, 1, bx + 0xA0 - (s32)((f32)(info[3] >> 1) * scale), top + 0x14, scale, 1.0f,
                           (s32)D_002BE944, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        packet = func_001FE660(id, 1, bx + 0x9F - (s32)((f32)(info[3] >> 1) * scale), top + 0x13, scale, 1.0f,
                             (s32)D_002BE948, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        func_001FEAF0(1);
    } else if (cardId == 0x29F) {
        scale = 1.0f;
        color = 0;
        color += 7;
        id = func_0020F290(func_001FD680(packet, 1, func_001DE210(cardId), 0, 0x16));
        bx = left + xoff;
        tx = bx + 0x14;
        ty = top + 0x2E;
        id = frame_001BDAF0(id, color, tx, ty);
        id = func_001B4780(id, color, -1, 4, bx + 0x27, top + 0x10, -0xF0, -0x1E, 1);
        info = func_001FEAB0(1);
        if (info[3] > 0xE6) {
            scale = 230.0f / (f32)info[3];
        }
        id = func_001FE660(id, 1, bx + 0xA1 - (s32)((f32)(info[3] >> 1) * scale), top + 0x15, scale, 1.0f,
                           (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        id = func_001FE660(id, 1, bx + 0xA0 - (s32)((f32)(info[3] >> 1) * scale), top + 0x14, scale, 1.0f,
                           (s32)D_002BE944, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        packet = func_001FE660(id, 1, bx + 0x9F - (s32)((f32)(info[3] >> 1) * scale), top + 0x13, scale, 1.0f,
                             (s32)D_002BE948, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        func_001FEAF0(1);
    }
    id = func_0020F290(func_001FD680(func_001FD680(func_001FD680(func_001FD680(packet, 2, 0xA3, 0, 0x2C),
                                                                  3, 0xA4, 0, 0x42), 4, 0xA5, 0, 0x58), 5, 0xA6, 0, 0x6E));
    if (arg7 != 0) {
        if (data[0xD5D] == 0) {
            id = func_001B65F0(id, 2, left - 0x110, top + 0x142, -0x40, -0x1C, -1, 0);
            id = func_001B3CC0(id, D_00290ABC, left + 0x5B5, top + 0x86B, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            id = func_001B3CC0(id, D_00290828, left + 0x5CC, top + 0x86A, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            id = func_001B65F0(id, 2, left - 0x110, top + 0x190, -0x40, -0x1C, -1, 0);
            id = func_001B3CC0(id, D_00290AC6, left + 0x5B5, top + 0x8B9, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            id = func_001B3CC0(id, D_00290832, left + 0x5CC, top + 0x8B4, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        } else {
            s32 cursor;

            cursor = func_001B65F0(id, 2, left - 0x114, top + 0x161, -0x44, -0x2C, -1, 0);
            id = cursor;
            if (data[0xD5D] == 1) {
                id = func_001B3CC0(cursor, &D_00290A76, left + 0x5C6, top + 0x886, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            }
            tx = left - 0xF2;
            ty = top + 0x17B;
            id = func_001B6F70(id, tx, ty, 1, 3, func_0019BEF0((char *)text), text, 0);
        }
    }
    px = bx = left + (((rightSide != 0) ? 0x280 : ((arg7 != 0) ? 0x24 : 0) - 0x140) + 0x4F);
    ty = top + 0x13E;
    id = func_001B65F0(id, (arg6 != 0) ? color : -1, px, ty, -0xA0, -0x72, (arg6 != 0) ? color : -1, 0);
    tx = bx + 0xA;
    ty = top + 0x142 + (rightSide + data)[0xCBC] * 26;
    sel = rightSide + data + 0xCBC;
    if (arg5 != 0) {
        id = func_001B4780(id, -1, -1, 6, tx - 2, ty - 2, -0x8E, -0x1C, 1);
    } else {
        id = func_001B65F0(id, 2, tx, ty, -0x8E, -0x1C, -1, 0);
    }
    tx = bx + 0xE;
    ty = top + 0x145;
    info = func_001FEAB0(2);
    id = func_001FE660(id, 2, tx, ty, (info[3] >= 0x87) ? 134.0f / (f32)info[3] : 1.0f, 1.0f,
                       (s32)D_002BE94C, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    ty = top + 0x15F;
    info = func_001FEAB0(3);
    if (info[3] > 0x86) {
        scale = 134.0f / (f32)info[3];
    } else {
        scale = 1.0f;
    }
    id = func_001FE660(id, 3, tx, ty, scale, 1.0f,
                       (s32)D_002BE94C, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    ty = top + 0x179;
    info = func_001FEAB0(4);
    if (info[3] > 0x86) {
        scale = 134.0f / (f32)info[3];
    } else {
        scale = 1.0f;
    }
    id = func_001FE660(id, 4, tx, ty, scale, 1.0f,
                       (s32)D_002BE94C, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    ty = top + 0x193;
    info = func_001FEAB0(5);
    if (info[3] > 0x86) {
        scale = 134.0f / (f32)info[3];
    } else {
        scale = 1.0f;
    }
    packet = func_001FE660(id, 5, tx, ty, scale, 1.0f,
                         (s32)D_002BE94C, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    func_001FEAF0(2);
    func_001FEAF0(3);
    func_001FEAF0(4);
    func_001FEAF0(5);
    if (card != NULL || cardId == 0x29F) {
        switch (*sel) {
        case 0:
            packet = func_001BE5F0(packet, cardId, left, top, rightSide);
            break;
        case 1:
            packet = func_001BF180(packet, cardId, left, top, rightSide);
            break;
        case 2:
            packet = func_001BF2A0(packet, cardId, left, top, rightSide, color);
            break;
        case 3:
            packet = func_001BF470(packet, cardId, left, top, rightSide, color);
            break;
        }
    }
    return packet;
}

typedef struct Vertex_001BE5F0 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001BE5F0;

typedef struct Header_001BE5F0 {
    u16 type;
    u16 count;
    u32 pad;
    u64 registers;
} Header_001BE5F0;

typedef struct Packet_001BE5F0 {
    Header_001BE5F0 header;
    u8 r, g, b, a;
    f32 q;
    Vertex_001BE5F0 first;
    Vertex_001BE5F0 second;
    u64 unused;
} Packet_001BE5F0;

typedef union Color_001BE5F0 {
    f32 value;
    u8 bytes[4];
} Color_001BE5F0;

typedef struct CardBits_001BE5F0 {
    u64 unused : 16;
    u64 subtype : 4;
    u64 level : 4;
    u64 rest : 40;
} CardBits_001BE5F0;

typedef union Card_001BE5F0 {
    struct {
        u8 kind, unused, stats, cost;
        u16 code, field, attack, defense;
    } data;
    CardBits_001BE5F0 bits;
} Card_001BE5F0;

extern u8 duelAttrIcons[]; /* original: gSzDuel_Attr */
extern u8 AttributeIconID[];
extern Color_001BE5F0 D_00291368;
extern u8 D_002BE94C[];
extern char D_002BEFCB[];
extern char D_002BEFDB[];

/* Draws the loading rectangle while a card picture loads. */
static inline s32 loading_001BE5F0(s32 cursor, Packet_001BE5F0 *packet,
                                  s32 x, s32 y, u8 *data) {
    ((Header_001BE5F0 *)(s32)&packet->header)->count = 6;
    ((Header_001BE5F0 *)(s32)&packet->header)->type = 3;
    ((Header_001BE5F0 *)(s32)&packet->header)->registers = 0x441;
    ((Header_001BE5F0 *)(s32)&packet->header)->pad = 0;
    packet->r = 0;
    packet->g = 0;
    packet->b = 0;
    packet->a = 0x80;
    packet->q = 1.0f;
    packet->first.x = x << 4;
    packet->first.y = y << 4;
    packet->first.z = *(s32 *)(data + 0xC58);
    packet->first.fog = 0;
    packet->second.x = (x + 0x80) << 4;
    packet->second.y = (y + 0x80) << 4;
    packet->second.z = *(s32 *)(data + 0xC58);
    packet->second.fog = 0;
    return ExSortPrim_Pipe(cursor, (s32)&packet->header, 0, 0);
}

/* x moved by `slide`. */
static inline s32 pos_001BE5F0(s32 x, s32 slide) {
    return x + slide;
}

/* The scale that fits text `index` into `limit` pixels. */
static inline f32 fit_001BE5F0(s32 index, s32 limit) {
    DECK_EE(extern s32 *SzMsg_GetInfo(s32);)
    s32 width = ((s32 *)SzMsg_GetInfo(index))[3];
    if (width > limit) {
        return (f32)limit / width;
    }
    return 1.0f;
}

#endif
/* Draws the basic page of the card-detail window: picture, number, name, type, attribute, level, attack and
   defence. */
#ifdef DOTR_DREAMCAST
static s32 detail_picture_row(s32 player, s32 card) {
    return card == 0x29f ? card : SzData_ExchSpecial(player, card);
}

int dotr_native_basic_detail_picture(int card, int left, unsigned side,
                                     dotr_native_picture_t *picture) {
    return dotr_native_profile_detail_picture(card, left, side, DeckBuildingSide, picture);
}

int dotr_native_profile_detail_picture(int card, int left, unsigned side,
                                      unsigned player, dotr_native_picture_t *picture) {
    if(!picture || player > 1 || side > 1 || duelState.b[0xcbc + side] || card < 0 ||
       (card != 0x29f && !SzDuel_GetCardConstInfo(card)))
        return 0;
    const s32 row = detail_picture_row(player, card);
    *picture = (dotr_native_picture_t){
        .row = (uint16_t)row,
        .extent = 128,
        .left = left + (side ? 0x280 : -0x140) + 0x9d,
        .top = 0x57,
        .depth = (u32)duelState.s.depth & 0xffffffu
    };
    return 1;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
s32 lSzDuel_DrawBuildDeck_Detail_Basic_Pipe(s32 out, s32 cardNo, s32 left, s32 top, s32 rightSide) {
    extern s32 lSzDuel_DrawWindow_ExBoard_Pipe();
    extern s32 lSzDuel_DrawWindow_PicItem_Pipe();
    extern s32 SzMsg_DrawX_Pipe();
    extern s32 SzDuel_DrawWindow_FontDigit_Pipe();
    DECK_EE(extern s32 *SzMsg_GetInfo(s32);)
    DECK_EE(extern s32 SzData_GetRank();)
    DECK_EE(extern s32 SzDuel_Type2Attr();)
    DECK_EE(extern s32 SzMsg_DrawRatioX_Pipe(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)
    extern char gSzDuel_aicolMsg[];
    extern u8 D_002901B6[];
    extern u8 D_002908F0[];
    s32 pictureX;
    s32 pictureY;
    u8 *data;
    Card_001BE5F0 *card;
    s32 palette;
    s32 attribute;
    s32 message;
    s32 cardType;
    s32 player;
    u8 *name;
    s32 cardId;
    s32 deckIndex;
    s32 subtype;
    s8 *loadingText;
    s32 slide;
    s32 nameCtx;
    s32 nameX;
    s32 cursor;
    s8 text[0x58];
    Packet_001BE5F0 packet __attribute__((aligned(8)));
    Color_001BE5F0 color;
    f32 scale;
    s32 labelY;
    s32 textX;
    s32 textY;
    s32 labelX;
    s32 boxX;
    s32 numberX;
    s32 i;
    s32 baseX;
    s32 width;
    s32 big;
    s32 c;
    s32 x;
    s32 y;
    s32 stars;

    data = duelState.b;
    player = DeckBuildingSide;
    card = (Card_001BE5F0 *)SzDuel_GetCardConstInfo(cardNo);
    slide = rightSide ? 0x280 : -0x140;
    deckIndex = -1;
    if (cardNo == 0x29F) {
        name = AttributeIconID;
        message = 0x26;
        cardType = 0;
        deckIndex = 0;
        palette = 0;
        subtype = 1;
    } else {
        if (card == NULL) {
            return out;
        }
        cardType = card->data.kind >> 5;
        attribute = card->data.kind & 0x1F;
        if (cardType == 0) {
            deckIndex = SzData_GetRank(player, cardNo);
            name = duelIcons + attribute * 10;
            message = attribute + 0x25;
        } else {
            name = duelIcons + (cardType + 0x14) * 10;
            message = cardType + 0x1E;
        }
        palette = SzDuel_Kind2Type(cardType);
        subtype = SzDuel_Type2Attr(palette, card->data.stats & 0xF);
        if (palette == 0 && card->data.code != 0xFFFF) {
            palette = 4;
        }
    }
    out = SzMsg_LoadFont_Pipe(out, 1, 0x9A, 0, 0x16);
    cursor = RhText_SetTextureFlush(SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(
          SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(
          SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(out, 2, message, 0, 0x2C),
          3, 0x9B, 0, 0x42), 4, subtype + 0x3B, 0, 0x58),
          5, 0x9C, 0, 0x6E), 6, 0x9D, 0, 0x84), 7, 0x9E, 0, 0x9A),
          8, 0xA0, 0, 0xB0), 9, deckIndex + 0x52, 0, 0xC6), 10, 0x9F, 0, 0xDC));
    pictureY = top + 0x57;
    baseX = left + slide;
    pictureX = baseX + 0x9D;
#ifdef DOTR_DREAMCAST
    cardId = detail_picture_row(player, cardNo);
#else
    cardId = cardNo == 0x29F ? cardNo : SzData_ExchSpecial(player, cardNo);
#endif
    if (SzText_GetReadyItem(1, cardId) != 0) {
        cursor = lSzDuel_DrawWindow_PicItem_Pipe(cursor, cardId, pictureX, pictureY, 0x80, 0x80,
                            *(s32 *)(data + 0xC58));
    } else {
        loadingText = D_002BEFCB;
        pictureX += 0x6C0;
        color = D_00291368;
        color.bytes[3] = D_00318118 >> 8;
        pictureY += 0x720;
        cursor = loading_001BE5F0(cursor, &packet, pictureX, pictureY, data);
        {
            s32 c = cursor;
            s32 x = baseX + 0xDD;
            s32 y = top + 0x87;
            cursor = SzDuel_DrawWindowText_Pipe(c, x, y, 0, 2, loadingText, &color);
        }
    }
    cursor = lSzDuel_DrawWindow_Frame_Pipe(cursor, -1, -1, 11, baseX + 0x98, top + 0x52, -0x8A, -0x8A, 1);
    textX = baseX + 0xDD;
    textY = top + 0xDE;
    func_0019B648(text, D_002BEFDB, cardNo);
    cursor = SzDuel_DrawWindowText_Pipe(cursor, textX, textY, 1, 2, text, NULL);
    labelX = baseX + 0x1D;
    cursor = SzMsg_DrawX_Pipe(cursor, 1, labelX, top + 0x35, (s32)gSzDuel_aicolMsg, DECK_WORD(SzMsg_DrawRect_Pipe));
    x = boxX = baseX + 0x4E;
    y = top + 0x30;
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, x, y, -0xD4, -0x20, -1, 0);
    nameCtx = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, name, pos_001BE5F0(left + 0x712, slide), top + 0x754,
                           0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    nameX = baseX + 0x73;
    labelY = top + 0x34;
    width = ((s32 *)SzMsg_GetInfo(2))[3];
    big = width > 172;
    if (big) {
        scale = 172.0f / width;
    } else {
        scale = 1.0f;
    }
    cursor = SzMsg_DrawRatioX_Pipe(nameCtx, 2, nameX, labelY, scale, 1.0f, (s32)D_002BE94C, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    if (cardType == 0) {
        cursor = SzMsg_DrawX_Pipe(cursor, 3, labelX, top + 0x56, (s32)gSzDuel_aicolMsg, DECK_WORD(SzMsg_DrawRect_Pipe));
        y = top + 0x51;
        cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, boxX, y, -0x48, -0x20, -1, 0);
        cursor = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, duelAttrIcons + subtype * 10, pos_001BE5F0(left + 0x726, slide),
                           top + 0x775, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        cursor = SzMsg_DrawX_Pipe(cursor, 5, labelX, top + 0x77, (s32)gSzDuel_aicolMsg, DECK_WORD(SzMsg_DrawRect_Pipe));
        y = top + 0x72;
        cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, boxX, y, -0x48, -0x20, -1, 0);
        x = numberX = baseX + 0x4F;
        y = top + 0x77;
        if (card != NULL) {
            cursor = SzDuel_DrawWindow_ExDigit_Pipe(cursor, x, y, 4, card->data.attack & 0x1FFF, 1, 0, 0);
        }
        cursor = SzMsg_DrawX_Pipe(cursor, 6, labelX, top + 0x98, (s32)gSzDuel_aicolMsg, DECK_WORD(SzMsg_DrawRect_Pipe));
        y = top + 0x93;
        cursor = c = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, boxX, y, -0x48, -0x20, -1, 0);
        y = top + 0x98;
        if (card != NULL) {
            cursor = SzDuel_DrawWindow_ExDigit_Pipe(c, numberX, y, 4, card->data.defense & 0x1FFF, 1, 0, 0);
        }
        labelY = top + 0xB3;
        cursor = SzMsg_DrawRatioX_Pipe(cursor, 7, labelX, labelY, fit_001BE5F0(7, 116), 1.0f, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        x = baseX + 0x1A;
        y = top + 0xC9;
        stars = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, x, y, -0x7C, -0x26, -1, 0);
        y = top + 0x7EC;
        x = pos_001BE5F0(left + 0x6DD, slide);
        if (card != NULL) {
            for (i = 0; i < (s32)card->bits.level; i++) {
                stars = lSzDuel_DrawWindow_ExIcon_Pipe(stars, D_002901B6, x + (i % 6) * 16,
                                   y + (i / 6) * 16, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
            }
        }
        x = baseX + 0x87;
        y = top + 0xD6;
        if (card != NULL) {
            stars = SzDuel_DrawWindow_FontDigit_Pipe(stars, x, y, 1, 2, 2, card->bits.level);
        }
        labelY = top + 0xF4;
        cursor = SzMsg_DrawRatioX_Pipe(stars, 8, labelX, labelY, fit_001BE5F0(8, 116), 1.0f, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
        cursor = lSzDuel_DrawWindow_Emblem_Pipe(cursor, baseX + 0x93, top + 0xEF, deckIndex, 0, 0);
        x = baseX + 0xB4;
        y = top + 0xEF;
        cursor = c = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, x, y, -0x6E, -0x20, -1, 0);
        x = baseX + 0xBF;
        y = top + 0xF5;
        if (card != NULL) {
            cursor = SzMsg_DrawX_Pipe(c, 9, x, y, (s32)D_002BE94C, DECK_WORD(SzMsg_DrawRect_Pipe));
        }
    }
    labelY = top + 0x115;
    cursor = SzMsg_DrawRatioX_Pipe(cursor, 10, labelX, labelY, fit_001BE5F0(10, 116), 1.0f, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    cursor = lSzDuel_DrawWindow_ExBoard_Pipe(cursor, palette + 7, baseX + 0xB4, top + 0x110, -0x6E, -0x20, -1, 0);
    cursor = c = lSzDuel_DrawWindow_ExIcon_Pipe(cursor, D_002908F0, pos_001BE5F0(left + 0x77B, slide), top + 0x838,
                       0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    x = baseX + 0xDA;
    y = top + 0x116;
    if (card != NULL) {
        cursor = SzDuel_DrawWindow_ExDigit_Pipe(c, x, y, 3, card->data.cost, 1, 0, 0);
    }
    SzMsg_Free(1);
    SzMsg_Free(2);
    SzMsg_Free(3);
    SzMsg_Free(4);
    SzMsg_Free(5);
    SzMsg_Free(6);
    SzMsg_Free(7);
    SzMsg_Free(8);
    SzMsg_Free(9);
    SzMsg_Free(10);
    return cursor;
}
#pragma opt_propagation reset

/* Draws the special-effect page of the card-detail window. */
s32 lSzDuel_DrawBuildDeck_Detail_Special_Pipe(s32 packet, s32 text, s32 left, s32 top, s32 rightSide) {
    DECK_EE(extern s32 SzMsg_DrawRatioX_Pipe(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)
    extern char gSzDuel_aicolMsg[];
    s32 offset;
    s32 id;
    s32 *size;
    s32 x;
    s32 y;
    s32 result;
    f32 scaleX;
    f32 scaleY;

    if (rightSide != 0) {
        offset = 0x280;
    } else {
        offset = -0x140;
    }
    scaleX = 1.0f;
    scaleY = 1.0f;
    id = RhText_SetTextureFlush(SzMsg_LoadFont_Pipe(packet, 1, text + 0x496, 0, 0x16));
    size = SzMsg_GetInfo(1);
    x = left + offset + 0x1C;
    y = top + 0x30;
    if (size[3] > 0x106) {
        scaleX = 262.0f / size[3];
    }
    if (size[4] > 0x100) {
        scaleY = 256.0f / size[4];
    }
    result = SzMsg_DrawRatioX_Pipe(id, 1, x, y, scaleX, scaleY, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    SzMsg_Free(1);
    return result;
}

/* Draws the equip page of the card-detail window: the monsters `card` can be equipped to. */
s32 lSzDuel_DrawBuildDeck_Detail_Enchant_Pipe(s32 packet, s32 card, s32 left, s32 top, s32 rightSide, s32 color) {
    DECK_EE(extern s32 *SzMsg_GetInfo(s32);)
    DECK_EE(extern u8 TaEnc_GetEnchantLst(u16, u16 *);)
    extern s32 lSzDuel_DrawWindow_ExBoard_Pipe(s32, s32, s32, s32, s32, s32, s32, s32);
    DECK_EE(extern s32 SzMsg_DrawRatioX_Pipe(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)
    s32 count;
    u16 list[24];
    s32 offset;
    s32 i;
    s32 y;
    s32 x;
    s32 *size;
    s32 id;
    f32 scale;

    offset = rightSide ? 0x280 : -0x140;
    if (card >= 0x2AB) {
        return packet;
    } else {
        count = TaEnc_GetEnchantLst(card & 0xFFFF, list);
        i = 0;
        if (i < count) {
            do {
                packet = SzMsg_LoadFont_Pipe(packet, i + 1, SzDuel_GetMsgName(list[i]), 0, (i + 1) * 22);
                i++;
            } while (i < count);
        }
        packet = RhText_SetTextureFlush(packet);
        i = 0;
        if (i < count) {
            y = top + 0x30;
            x = left + offset + 0x1C;
            do {
                size = SzMsg_GetInfo(i + 1);
                scale = 1.0f;
                id = lSzDuel_DrawWindow_ExBoard_Pipe(packet, color, x, y, -0x106, -0x1A, -1, 0);
                if (size[3] > 0xFE) {
                    scale = 254.0f / size[3];
                }
                packet = SzMsg_DrawRatioX_Pipe(id, i + 1, x + 5, y + 2, scale, 1.0f, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
                SzMsg_Free(i + 1);
                i++;
                y += 0x1A;
            } while (i < count);
        }
        return packet;
    }
}
#endif

typedef struct {
    f32 x;
    f32 y;
} Point_001BF470;

typedef struct State_001BF470 {
    u8 header[8];
    Point_001BF470 points[5];
    u8 padding[0x14];
    u8 flag;
    u8 tail[0x1B];
} State_001BF470;
extern Point_001BF470 D_002C3338[][5];
extern char gSzDuel_aicolMsg[];

#ifdef DOTR_DREAMCAST
static unsigned deck_ability_flags(int player,int card) {
    State_001BF470 state = {0};
    SzDuel_InitCardInfo(&state,card);
    state.flag=player;
    for(unsigned j=0;j<5;++j) state.points[j]=D_002C3338[card][j];
    unsigned flags=0;
    for(unsigned i=4;i<17;++i)
        if(SzDuel_GetUnitLeaderAbility3(&state,i,NULL,1)) flags|=1u<<(i-4);
    return flags;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws the leader-ability page of the card-detail window. */
s32 lSzDuel_DrawBuildDeck_Detail_Ability_Pipe(s32 packet, s32 card, s32 left, s32 top, s32 rightSide, s32 color) {
    DECK_EE(extern s32 SzMsg_DrawRatioX_Pipe(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)
    u8 flag;
    s32 count = 0;
    s32 j;
    s32 offset;
    s32 i;
    State_001BF470 state;
    s32 width;
    f32 scale;
    s32 item;
    s32 x;
    s32 n;
    s32 pipe;
    s32 y;
    s32 ty;
    s32 tx;

    flag = DeckBuildingSide;
    offset = rightSide != 0 ? 0x280 : -0x140;
    if (card >= 0x2AB) {
        return packet;
    } else {
        SzDuel_InitCardInfo(&state, card);
        state.flag = flag;
        j = 0;
        do {
            state.points[j] = D_002C3338[card][j];
            j++;
        } while (j < 5);
        i = 4;
        do {
            item = i - 4;
            packet = SzMsg_LoadFont_Pipe(packet, item + 1, item + 0x65, 0, (item + 1) * 22);
            i++;
        } while (i < 0x11);
        pipe = RhText_SetTextureFlush(packet);
        i = 4;
        y = top + 0x751;
        ty = top + 0x30;
        x = left + 0x6DC + offset;
        tx = left + offset + 0x36;
        do {
            n = i - 4;
            if (SzDuel_GetUnitLeaderAbility3(&state, i, 0, 1)) {
                packet = lSzDuel_DrawWindow_ExBoard_Pipe(lSzDuel_DrawWindow_ExIcon_Pipe(pipe, (u16 *)&duelIcons[(i + 0x1E) * 10], x, y,
                                                   0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80),
                                     color, tx, ty, -0xEC, -0x1A, -1, 0);
                width = *(s32 *)((u8 *)SzMsg_GetInfo(n + 1) + 0xC);
                if ((width < 0xE3) ^ 1) {
                    scale = 226.0f / (f32)width;
                } else {
                    scale = 1.0f;
                }
                pipe = SzMsg_DrawRatioX_Pipe(packet, n + 1, tx + 5, ty + 2,
                                    scale, 1.0f, (s32)gSzDuel_aicolMsg, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
                y += 0x1A;
                ty += 0x1A;
                count++;
            }
            SzMsg_Free(n + 1);
            i++;
        } while (i < 0x11);
    }
    return pipe;
}
#pragma optimization_level 3

/* Draws the library: how many cards of each kind the player owns and has seen. */
s32 lSzDuel_DrawBuildDeck_Library_Pipe(s32 cursor, int x, int y)
{
    extern s32 SzDuel_DrawWindow_FontDigit_Pipe();
#ifndef DOTR_DREAMCAST
    extern s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32, u8 *, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, u8);
#endif
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe();)
    DuelStateBytes *c;
    int side;
    int show;
    char *text;
    char *back;
    int i;
    int j;
    int row;
    int col;
    int id;
    CardConstInfo *info;
    unsigned char alpha;
    int n;
    int type;
    int bx;
    int ox;
    int gx;
    int gy;
    int px;
    int qx;
    int qy;
    int k;
    int py;
    s32 cur;
    s32 icon;
    s32 last;

    c = &duelState;
    show = 1;
    side = c->s.player;
    show = (c->s.mode == 0) ? show : 0;
    text = D_002BEF93 + 0x30;
    back = D_002BEF93 + 0;
    bx = x - 640;
    px = bx + 80;
    py = y + 16;
    cursor = lSzDuel_DrawWindow_Frame_Pipe(cursor, 12, -1, 11, px, py, -192, -48, 1);
    px = bx + 176;
    py = y + 31;
    cur = SzDuel_DrawWindow_Font_Pipe(cursor, px, py, 2, 3, strlen(text), text, 0);
    px = bx + 16;
    py = y + 16;
    cur = lSzDuel_DrawWindow_Frame_Pipe(cur, 12, -1, 5, px, py, -64, -20, 1);
    px = bx + 1746;
    py = y + 1842;
    icon = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 2030, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    px = bx + 39;
    py = y + 20;
    cur = SzDuel_DrawWindow_FontDigit_Pipe(icon, px, py, 1, 0, 4, SzData_GetBagCountAll(side));
    px = bx + 16;
    py = y + 36;
    cur = lSzDuel_DrawWindow_ExBoard_Pipe(cur, 2, px, py, -64, -28, -1, 0);
    if (show) {
        px = bx + 1749;
        py = y + 1869;
        cur = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 2600, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    }
    px = bx + 1772;
    py = y + 1868;
    cur = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 1960, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    px = bx + 8;
    py = y + 64;
    cur = lSzDuel_DrawWindow_Frame_Pipe(cur, 12, -1, 7, px, py, -288, -318, 1);
    for (i = 0; i < 10; i++) {
        cur = SzDuel_DrawWindow_FontDigit_Pipe(cur, bx + 55 + i * 24, y + 69, 1, 0, 1, i);
    }
    qx = bx + 15;
    qy = y + 91;
    for (k = 0; k < 10; k++) {
        cur = SzDuel_DrawWindow_FontDigit_Pipe(cur, qx, qy, 1, 32, 3, (c->s.digit[0] + k) * 10);
        qy += 28;
    }
    px = bx + 1778;
    gy = y + 1907;
    for (row = 0; row < 10; row++) {
        gx = px;
        for (col = 0; col < 10; col++, gx += 24) {
            id = col + (c->s.digit[0] + row) * 10;
            alpha = 0;
            if (id == 671) {
                if (SzData_GetLookFlag(side, id)) {
                    cur = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 2200, gx, gy,
                                             0, 1, 0, 0, 0, 0, 1, 0, -1, 48);
                }
                continue;
            }
            if ((info = SzDuel_GetCardConstInfo(id)) == 0) {
                continue;
            }
            n = SzData_GetBagCount(side, id, -1);
            if (n < 0) {
                continue;
            }
            if (n > 0) {
                alpha = 128;
            } else if (SzData_GetLookFlag(side, id)) {
                alpha = 48;
            }
            if (alpha) {
                type = SzDuel_Kind2Type(info->kind >> 5);
                if (type == 0 && info->effectId != 0xffff) {
                    type = 4;
                }
                cur = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + (type + 220) * 10, gx,
                                         gy, 0, 1, 0, 0, 0, 0, 1, 0, -1, alpha);
            }
        }
        gy += 28;
    }
    px = bx + 45;
    py = y + 78;
    cur = lSzDuel_DrawWindow_Frame_Pipe(cur, -1, -1, 6, px + c->s.digit[1] * 24, py + c->s.digit[2] * 28, -24, -30, 1);
    for (i = 0; i < 10; i++) {
        cur = SzDuel_DrawWindow_FontDigit_Pipe(cur, bx + 55 + i * 24, y + 365, 1, 0, 1, i);
    }
    px = bx + 296;
    py = y + 64;
    cur = lSzDuel_DrawWindow_Frame_Pipe(cur, 12, -1, 12, px, py, 1, -318, 1);
    px = bx + 296;
    py = y + 80 + c->s.digit[0] * 238 / 76;
    cur = lSzDuel_DrawWindow_Frame_Pipe(cur, -1, -1, 13, px, py, 1, 1, 1);
    px = bx + 16;
    py = y + 382;
    cur = lSzDuel_DrawWindow_ExBoard_Pipe(cur, 2, px, py, -236, -50, -1, 0);
    px = bx + 1772;
    py = y + 2210;
    cur = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 1970, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    if (show) {
        px = bx + 1749;
        py = y + 2215;
        cur = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 2610, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
        px = bx + 1751;
        py = y + 2234;
        last = lSzDuel_DrawWindow_ExIcon_Pipe(cur, duelIcons + 2540, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
        px = bx + 44;
        py = y + 413;
        cur = SzDuel_DrawWindow_Font_Pipe(last, px, py, 1, 0, strlen(back), back, 0);
    }
    return cur;
}
#pragma optimization_level reset

/* Draws the trunk cursor on row `row`, with the action it would do. */
s32 lSzDuel_DrawBuildDeck_BagCursor_Pipe(s32 id, s32 left, s32 top, s32 row) {
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe(s32, s32, s32, s32, s32, s32, s8 *, s32);)
#ifndef DOTR_DREAMCAST
    extern s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32, void *, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32);
#endif
    extern char D_002BEFE7[];
    extern char D_002BEFEC[];
    extern char D_002BEFF3[];
    extern char D_002BEFFB[];
    extern s32 D_00290A62;
    extern s32 D_00290A58;
    extern s32 D_00290A4E;
#ifdef DOTR_DREAMCAST
    extern u8 D_00290A76[];
#else
    extern s32 D_00290A76;
#endif
    extern s32 D_00290864;
    extern u8 BuildDeckHorizontalCursorIndex;
    u8 *state = duelState.b;
    s32 flag = (BuildDeckHorizontalCursorIndex == 3) ? 1 : 0;
    s8 *text1 = D_002BEFE7;
    s8 *text2 = D_002BEFEC;
    s8 *text3 = D_002BEFF3;
    s8 *text4 = D_002BEFFB;
    s32 hint = 0;
    s32 x;
    s32 y;
    s32 sx;
    s32 sy;
    s32 px;
    s32 py;

    x = left + 8;
    y = top + 0x70 + row * 0x36;
    sx = x + 0x6C0;
    sy = y + 0x720;
    id = lSzDuel_DrawWindow_Frame_Pipe(id, -1, 4, 6, x - 2, y - 2, -0x130, -0x36, 1);
    if (*(u16 *)(state + 0xC96) != 0) {
        return id;
    }
    id = lSzDuel_DrawWindow_Frame_Pipe(id, 0xD, -1, 7, x, y + 0x36, -0x130, -0x14, 1);
    px = sx + 5;
    py = sy + 0x38;
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A62, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A58, px + 0x11, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    px = x + 0x2C;
    py = y + 0x3B;
    id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text1), text1,
                       hint != 0 ? DECK_RGB(D_002BE944) : 0);
    if (flag) {
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A4E, sx + 0x6B, sy + 0x38, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0x81;
        id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text2), text2,
                           hint != 0 ? DECK_RGB(D_002BE944) : 0);
    } else {
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A4E, sx + 0x5B, sy + 0x38, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0x71;
        id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text3), text3,
                           hint != 0 ? DECK_RGB(D_002BE944) : 0);
    }
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A76, sx + 0xC9, sy + 0x38, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    px = x + 0xDF;
    py = y + 0x3B;
    id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text4), text4,
                       hint != 0 ? DECK_RGB(D_002BE944) : 0);
    return lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290864, sx + 0x11B, sy + 0x38, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
}

/* Draws the deck cursor on row `row`, with the action it would do. */
s32 lSzDuel_DrawBuildDeck_DeckCursor_Pipe(s32 id, s32 left, s32 top, s32 row) {
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe(s32, s32, s32, s32, s32, s32, s8 *, s32);)
#ifndef DOTR_DREAMCAST
    extern s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32, void *, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32, s32);
#endif
    extern char D_002BEFE7[];
    extern char D_002BEFEC[];
    extern char D_002BEFF3[];
    extern s32 D_00290A62;
    extern s32 D_00290A58;
    extern s32 D_00290A4E;
    extern u8 BuildDeckHorizontalCursorIndex;
    u8 *state = duelState.b;
    s32 flag = (BuildDeckHorizontalCursorIndex == 4) ? 1 : 0;
    s8 *text1 = D_002BEFE7;
    s8 *text2 = D_002BEFEC;
    s8 *text3 = D_002BEFF3;
    s32 hint = 0;
    s32 x;
    s32 y;
    s32 sx;
    s32 sy;
    s32 px;
    s32 py;

    x = left + 0x148;
    y = top + 0x70 + row * 0x36;
    sx = x + 0x6C0;
    sy = y + 0x720;
    id = lSzDuel_DrawWindow_Frame_Pipe(id, -1, 4, 6, x - 2, y - 2, -0x130, -0x36, 1);
    if (*(u16 *)(state + 0xC96) != 0) {
        return id;
    }
    id = lSzDuel_DrawWindow_Frame_Pipe(id, 0xD, -1, 7, x, y + 0x36, -0x130, -0x14, 1);
    px = sx + 5;
    py = sy + 0x38;
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A62, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A58, px + 0x11, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
    px = x + 0x2C;
    py = y + 0x3B;
    id = SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text1), text1,
                       hint != 0 ? DECK_RGB(D_002BE944) : 0);
    if (flag) {
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A4E, sx + 0x6B, sy + 0x38, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0x81;
        py = y + 0x3B;
        return SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text2), text2,
                             hint != 0 ? DECK_RGB(D_002BE944) : 0);
    } else {
        id = lSzDuel_DrawWindow_ExIcon_Pipe(id, &D_00290A4E, sx + 0x5B, sy + 0x38, 0, 1, 0, 0, 0, 0, 1, 0, -1, 0x80);
        px = x + 0x71;
        py = y + 0x3B;
        return SzDuel_DrawWindow_Font_Pipe(id, px, py, 1, 0, func_0019BEF0((char *)text3), text3,
                             hint != 0 ? DECK_RGB(D_002BE944) : 0);
    }
}

/* Draws the reincarnation dialog: pick cards to give up for new ones. */
s32 lSzDuel_DrawBuildDeck_Reincarnation_Pipe(s32 packet, s32 left, s32 top) {
    extern s32 lSzDuel_DrawDialog_Window_Pipe();
    DECK_EE(extern s32 SzDuel_DrawWindow_Font_Pipe();)
    extern s32 SzMsg_DrawX_Pipe();
    extern char D_002BEF9D[];
    extern u16 D_0031811A;
    extern u8 BuildDeckVerticalCursorIndex;
    s32 text0;
    char *text1;
    char *text2;
    s32 table;
    u8 *state;
    s32 icon;
    s32 res;
    s32 *info;

    state = duelState.b;
    text0 = (s32)D_002BEF9D;
    text1 = D_002BEF6F;
    text2 = D_002BEF73;
    table = *(u16 *)((u8 *)D_00317B68 + (D_0031811A + BuildDeckVerticalCursorIndex) * 2);
    icon = SzDuel_GetMsgName(table);
    packet = lSzDuel_DrawDialog_Window_Pipe(packet, 2, table, icon, left + 0x140, top + 0x48, -0x1CC, 0x130,
                         func_0019BEF0((char *)text0), text0, 0);
    res = RhText_SetTextureFlush(SzMsg_LoadFont_Pipe(packet, 1, 0x92, 0, 0x16));
    info = SzMsg_GetInfo(1);
    res = SzMsg_DrawX_Pipe(res, 1, (left + 0x140) - (info[3] >> 1), (top + 0x154) - (info[4] + 0xC), 0,
                        DECK_WORD(SzMsg_DrawRect_Pipe));
    SzMsg_Free(1);
    res = SzDuel_DrawWindow_Font_Pipe(res, left + 0xCD, top + 0x154, 2, 3, func_0019BEF0(text1), text1,
                        D_003181C6 != 0 ? 0 : DECK_RGB(D_002BE944));
    return SzDuel_DrawWindow_Font_Pipe(res, left + 0x1B3, top + 0x154, 2, 3, func_0019BEF0(text2), text2,
                  state[0xD36] != 0 ? DECK_RGB(D_002BE944) : 0);
}
#endif

#ifdef DOTR_DREAMCAST
/* Native renderer entry for the picture layer of the result dialog. */
int dotr_native_reincarnation_pictures(int left, int top, dotr_native_picture_t out[3]) {
    extern struct Entry_001BA520 *D_00317B60;
    const u8 *state = duelState.b;
    unsigned active = state[0xd57];
    unsigned extent = state[0xd36];
    if(!out || !D_00317B60 || (active < 3 && extent > 128))
        return -1;
    if(left < -1728 || left > 4095 - 1728 - 0x18c - 128 ||
       top < -1824 || top > 4095 - 1824 - 0xbb - 128)
        return -1;
    const u16 *cards = (const u16 *)((const u8 *)D_00317B60 + 0x20);
    unsigned depth = *(const u32 *)(state + 0xc58) & 0xffffff;
    for(unsigned i = 0; i < 3; ++i) {
        out[i] = (dotr_native_picture_t) {
            .row = cards[i],
            .extent = i < active ? 128 : i == active ? extent : 0,
            .left = left + 0x74 + i * 0x8c,
            .top = top + 0xbb,
            .depth = depth,
            .reveal = i == active
        };
    }
    return 0;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws the three cards reincarnation gave. */
s32 lSzDuel_DrawBuildDeck_ReincarnationDone_Pipe(s32 packet, s32 left, s32 top) {
    u8 *state;
    char *text;
    u16 *cards;
    s32 icon;
    s32 color0;
    s32 color1;
    s32 result;
#ifdef DOTR_DREAMCAST
    extern char D_002BEF9D[];
#else
    extern char D_002BEF9D;
#endif
    extern struct Entry_001BA520 *D_00317B60;
    extern s32 lSzDuel_DrawDialog_Window_Pipe();
    extern s32 lSzDuel_DrawWindow_PicItem_Pipe();
    extern s32 ExClampMode_Pipe();
    extern s64 ExGetRegVal();

    state = duelState.b;
#ifdef DOTR_DREAMCAST
    text = D_002BEF9D;
#else
    text = &D_002BEF9D;
#endif
    cards = (u16 *)((u8 *)D_00317B60 + 0x20);
    icon = -1;
    if ((s32) D_003181C6 >= 0x80) {
        icon = 0x93;
        if ((s32)state[0xD57] < 3) {
            icon = SzDuel_GetMsgName(cards[(u8)state[0xD57]]);
        }
    }
    packet = lSzDuel_DrawDialog_Window_Pipe(packet, 2, -1, icon, left + 0x140, top + 0x5D,
                         -0x1CC, 0x106, func_0019BEF0(text),
                         DECK_WORD(text), (s32)state[0xD36] < 0x80 ? 0 : 1);
    if (state[0xD57] == 0) {
        packet = ExClampMode_Pipe(packet, ((s64)state[0xD36] << 14) | 0xA |
                                   ((s64)state[0xD36] << 34));
        color0 = color1 = state[0xD36];
    } else {
        color1 = color0 = 0x80;
    }
    packet = lSzDuel_DrawWindow_PicItem_Pipe(packet, cards[0], left + 0x74, top + 0xBB,
                         color0, color1, *(s32 *)(state + 0xC58));
    if ((s32)state[0xD57] <= 0) {
        color0 = color1 = 0;
    } else if (state[0xD57] == 1) {
        packet = ExClampMode_Pipe(packet, ((s64)state[0xD36] << 14) | 0xA |
                                   ((s64)state[0xD36] << 34));
        color0 = color1 = state[0xD36];
    } else {
        color1 = color0 = 0x80;
    }
    packet = lSzDuel_DrawWindow_PicItem_Pipe(packet, cards[1], left + 0x100, top + 0xBB,
                         color0, color1, *(s32 *)(state + 0xC58));
    if ((s32)state[0xD57] < 2) {
        color0 = color1 = 0;
    } else if (state[0xD57] == 2) {
        packet = ExClampMode_Pipe(packet, ((s64)state[0xD36] << 14) | 0xA |
                                   ((s64)state[0xD36] << 34));
        color0 = color1 = state[0xD36];
    } else {
        color1 = color0 = 0x80;
    }
    result = lSzDuel_DrawWindow_PicItem_Pipe(packet, cards[2], left + 0x18C, top + 0xBB,
                           color0, color1, *(s32 *)(state + 0xC58));
    if ((s32)state[0xD57] < 3) {
        result = ExClampMode_Pipe(result, ExGetRegVal(0, 4));
    }
    return result;
}

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

typedef unsigned int DotrCaptionWord;
#ifdef DOTR_DREAMCAST
#define func_001B0CE0_b(p,s,i,f,x,y,w,h,n,t,fit) lSzDuel_DrawDialog_Window_Pipe(p,s,i,f,x,y,w,h,n,(s32)(t),fit)
#else
extern DotrCaptionWord func_001B0CE0_b(DotrCaptionWord cursor, int a1, int a2, int texture, int x, int y, int w, int h, ...);
#endif
extern char D_002BF000[];
typedef int DotrCaptionAddress_1c0a30;
struct DotrCaptionControl_1c0a30 {
    char unknown_000[0x6d0];
    DotrCaptionAddress_1c0a30 work;
    char unknown_6d4[4];
    unsigned short *list_cards;
    unsigned short *deck_cards;
    char unknown_6e0[0xc58 - 0x6e0];
    int pic_z;
    char unknown_c5c[0xc8a - 0xc5c];
    unsigned short list_cursor;
    char unknown_c8c[2];
    unsigned short deck_cursor;
    char unknown_c90[2];
    short slide;
    char unknown_c94[0xcc2 - 0xc94];
    char pass[8];
    char unknown_cca[0xd36 - 0xcca];
    unsigned char choice;
    char unknown_d37[0xd57 - 0xd37];
    unsigned char step;
    char unknown_d58[0xd5c - 0xd58];
    unsigned char side;
    unsigned char mode;
    unsigned char list_top;
    unsigned char deck_top;
    unsigned char grid_top;
    unsigned char grid_col;
    unsigned char grid_row;
};
extern struct DotrCaptionControl_1c0a30 D_00317490_1c0a30;
struct DotrCaptionMsgInfo {
    int unknown_00[3];
    int width;
    int height;
};
extern char D_00290080_1c0a30[];
#ifdef DOTR_DREAMCAST
#define func_001FEAB0_b SzMsg_GetInfo
#define func_001FE7D0_b(p,i,x,y,e,fn) SzMsg_DrawX_Pipe(p,i,x,y,(s32)(e),(s32)(fn))
#define func_001FDFE0_b SzMsg_DrawRect_Pipe
#define func_001B3CC0_1c0a30 lSzDuel_DrawWindow_ExIcon_Pipe
#define func_001B4780_1c0a30 lSzDuel_DrawWindow_Frame_Pipe
#else
extern struct DotrCaptionMsgInfo *func_001FEAB0_b(int index);
extern DotrCaptionWord func_001FE7D0_b(DotrCaptionWord cursor, int index, int x, int y, void *e, void (*function)(void));
extern void func_001FDFE0_b(void);
extern DotrCaptionWord func_001B3CC0_1c0a30(DotrCaptionWord cursor, char *def, int x, int y, int a4, int a5, int a6, int a7,
                                             int a8, int a9, int a10, int a11, int a12, int a13);
extern DotrCaptionWord func_001B4780_1c0a30(DotrCaptionWord cursor, int a1, int a2, int a3, int x, int y, int a6, int a7, long a8);
#endif

/* Draws the password entry dialog with its eight digits. */
unsigned int lSzDuel_DrawBuildDeck_Password_Pipe(unsigned int cursor, int x, int y)
{
    char *text = D_002BF000 + 2;
    struct DotrCaptionMsgInfo *info;
    int px;
    int py;

    cursor = func_001B0CE0_b(cursor, 2, -1, 148, x + 320, y + 142, 346, 164, func_0019BEF0(text), text, 0L);
    cursor = SzDuel_DrawWindow_Font_Pipe(cursor, x + 320, y + 236, 2, 2, 8, D_00317490_1c0a30.pass, 0);
    px = x + 230 + D_00317490_1c0a30.choice * 22;
    py = y + 231;
    cursor = func_001B4780_1c0a30(cursor, -1, -1, 7, px, py, -26, -28, 1L);
    cursor = SzMsg_LoadFont_Pipe(cursor, 1, 170, 0, 22);
    cursor = SzMsg_LoadFont_Pipe(cursor, 2, 173, 0, 44);
    cursor = RhText_SetTextureFlush(cursor);
    info = func_001FEAB0_b(1);
    cursor = func_001FE7D0_b(cursor, 1, x + 234 - (info->width >> 1), y + 272, 0, func_001FDFE0_b);
    px = x + 1914 - (info->width >> 1);
    py = y + 2096;
    cursor = func_001B3CC0_1c0a30(cursor, D_00290080_1c0a30 + 2490, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    px = x + 1938 - (info->width >> 1);
    cursor = func_001B3CC0_1c0a30(cursor, D_00290080_1c0a30 + 2480, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
    info = func_001FEAB0_b(2);
    px = x + 406 - (info->width >> 1);
    py = y + 272;
    cursor = func_001FE7D0_b(cursor, 2, px, py, 0, func_001FDFE0_b);
    px = x + 2110 - (info->width >> 1);
    py = y + 2096;
    return func_001B3CC0_1c0a30(cursor, D_00290080_1c0a30 + 2500, px, py, 0, 1, 0, 0, 0, 0, 1, 0, -1, 128);
}

/* Draws the dialog showing the card a password gave. */
s32 lSzDuel_DrawBuildDeck_PasswordSuccess_Pipe(s32 packet, s32 left, s32 top) {
    s32 text;
    u16 *cards;
    s32 name;
    s32 width;
    s32 result;
    f32 scale;
    extern struct Entry_001BA520 *D_00317B60;
    extern s32 lSzDuel_DrawDialog_Window_Pipe();
    extern s32 lSzDuel_DrawWindow_PicItem_Pipe();
    extern s32 SzMsg_DrawX_Pipe();
    DECK_EE(extern s32 SzMsg_DrawRatioX_Pipe(s32, s32, s32, s32, f32, f32, s32, void (*)(void));)

    text = (s32)D_002BF002;
    cards = (u16 *)((u8 *)D_00317B60 + 0x20);
    name = SzDuel_GetMsgName(cards[0]);
    scale = 1.0f;
    packet = lSzDuel_DrawDialog_Window_Pipe(packet, 2, -1, -1, left + 0x140, top + 0x41, 0x1CC, 0x13E,
                         func_0019BEF0((char *)text), text, 1);
    result = RhText_SetTextureFlush(SzMsg_LoadFont_Pipe(SzMsg_LoadFont_Pipe(
        lSzDuel_DrawWindow_PicItem_Pipe(packet, cards[0], left + 0x100, top + 0xB5, 0x80, 0x80, duelState.s.depth),
        1, 0x95, 0, 0x16), 2, name, 0, 0x42));
    result = SzMsg_DrawX_Pipe(result, 1, (left + 0x140) - (((s32 *)SzMsg_GetInfo(1))[3] >> 1),
                           top + 0x7D, 0, DECK_WORD(SzMsg_DrawRect_Pipe));
    width = ((s32 *)SzMsg_GetInfo(2))[3];
    if (width > 0x1B4) {
        scale = 436.0f / (f32)width;
    }
    result = SzMsg_DrawRatioX_Pipe(result, 2, (left + 0x140) - (s32)(((f32)width * scale) / 2.0f),
                           top + 0x141, scale, 1.0f, 0, DECK_CALLBACK(SzMsg_DrawRect_Pipe));
    SzMsg_Free(1);
    SzMsg_Free(2);
    return result;
}

/* Draws the dialog for a wrong password. */
s32 lSzDuel_DrawBuildDeck_PasswordFail_Pipe(s32 packet, s32 left, s32 top) {
    s32 text = (s32)D_002BF002;

    return lSzDuel_DrawDialog_Window_Pipe(packet, 2, -1, 0x96, left + 0x140, top + 0x8D,
                  0x1CC, 0xA6, func_0019BEF0((char *)text), text, 1);
}

/* Draws the dialog for a password already used. */
s32 lSzDuel_DrawBuildDeck_PasswordDone_Pipe(s32 packet, s32 left, s32 top) {
    s32 text = (s32)D_002BF002;

    return lSzDuel_DrawDialog_Window_Pipe(packet, 2, -1, 0x97, left + 0x140, top + 0x8D,
                  0x1CC, 0xA6, func_0019BEF0((char *)text), text, 1);
}

/* Draws the warning dialog shown when the deck cannot be used. */
s32 lSzDuel_DrawBuildDeck_Caution_Pipe(s32 packet, s32 left, s32 top) {
    s32 text = (s32)D_002BEF67;

    return lSzDuel_DrawDialog_Window_Pipe(packet, 2, -1, 0x7C, left + 0x140, top + 0xA3,
                  0x140, 0x7A, func_0019BEF0((char *)text), text, 1);
}
#endif

typedef struct {
    f32 x, y, z, w;
} Quad_001C1090;

typedef struct {
    Quad_001C1090 v[9];
} Block_001C1090;

typedef struct {
    f32 x, y, z;
} Vec3_001C1090;

extern Quad_001C1090 D_00291370;
extern Block_001C1090 D_00291380;
extern Quad_001C1090 D_00291410;
extern Vec3_001C1090 D_00291420;

/* Opens the 3D card viewer on monster `card` (or keeps the current one for -1): loads its model and sets the
   camera. */
void SzDuel_Init3DView(s32 card) {
    u8 *duel = duelState.b;
    s32 i;
    Quad_001C1090 a;
    Block_001C1090 b;
    Quad_001C1090 c;
    Vec3_001C1090 d;
    extern s32 SzModel_SetAnimSpeed(s32, f32);
    extern s32 SzView_SetStraightLight();

    if (card >= 0) {
        s32 id = SzDuel_New2Xax(card);

        SzModel_Load(0x1D, -1, id, 1);
        SzSound_TransferSEGrp(2, id, 0);
        return;
    }
    a = D_00291370;
    b = D_00291380;
    c = D_00291410;
    d = D_00291420;
    for (i = 0; i < 0x54; i++) {
        SzModel_SetDrawFlag(i, 0);
    }
    for (i = 0; i < 0x28; i++) {
        SzModel_SetDrawFlag(i + 0x22, 1);
    }
    SzModel_SetDrawFlag(0x1D, 1);
    SzModel_SetScale(0x1D, NULL);
    SzModel_SetRot(0x1D, &a);
    SzModel_SetRotC(0x1D, &a);
    SzModel_SetPos(0x1D, &c);
    SzModel_SetDeform(0x1D, 0);
    SzModel_SetDeformRatio(0x1D, 0);
    SzModel_SetAnimDirect(0x1D, 0);
    SzModel_SetAnimDir(0x1D, 1);
    SzModel_SetAnimSpeed(0x1D, 1.0f);
    SzModel_SetRgba(0x1D, 0, NULL);
    SzModel_SetFilter(0x1D, 1, NULL);
    SzModel_SetIntensity(0x1D, &d.x);
    SzView_SetStraightLight(0, 4, DECK_WORD(&b));
    SzView_SetCP(0, &c);
    duel[0xD35] = 0;
}

/* Closes the 3D card viewer. */
void SzDuel_Term3DView(void) {
    SzModel_Preset(0x1D, -1, 0x3E7);
    SzView_SetPointLight(0, 4, 0);
}

typedef struct Vec4_001C12B0 {
    f32 x, y, z, w;
} Vec4_001C12B0;

/* An analog stick value with its centre dead zone (48) taken out. */
static inline s32 deadzone_001C12B0(s32 value) {
    if (Abs(value) >= 48) {
        value -= value > 0 ? 48 : -48;
    } else {
        value = 0;
    }
    return value;
}

/* The absolute value of a float. */
static inline f32 absf_001C12B0(f32 value) {
    return value >= 0.0f ? value : -value;
}

/* The larger of a and b. */
static inline f32 max_001C12B0(f32 a, f32 b) {
    return a > b ? a : b;
}

/* value kept between minimum and maximum. */
static inline f32 clamp_001C12B0(f32 value, f32 minimum, f32 maximum) {
    return max_001C12B0(value, minimum) < maximum ?
           max_001C12B0(value, minimum) : maximum;
}

/* Runs the 3D card viewer: turns and zooms the camera with the sticks, changes the card, leaves on cancel. */
void SzDuel_Act3DView(void) {
    DECK_EE(extern u32 SzPad_GetPressInfo();)
    DECK_EE(extern s32 SzModel_GetModelNo();)
    extern Vec4_001C12B0 cameraSPX;
#ifdef DOTR_DREAMCAST
    extern struct DotrView3dLight cardViewerLight;
#else
    extern f32 cardViewerLight[];
#endif
    f32 yaw = 0.0f;
    f32 pitch = 0.0f;
    f32 distance = 0.0f;
    Vec4_001C12B0 camera;

    SzModel_ReqSE(2, 0x1D);
    if (SzPad_Check(0, 0, 0x20)) {
        SzSound_PlaySE(0, 5);
        SzGame_Pop();
    }
    if (SzPad_IsAnalog(0)) {
        s32 x = (u8)SzPad_GetAnalogInfo(0, 3) - 128;
        s32 y = (u8)SzPad_GetAnalogInfo(0, 2) - 128;
        s32 z = (u8)SzPad_GetAnalogInfo(0, 1) - 128;
        SzPad_GetAnalogInfo(0, 0);
        x = deadzone_001C12B0(x);
        y = deadzone_001C12B0(y);
        z = deadzone_001C12B0(z);
        yaw -= 0.024543693f * (f32)y / 40.0f;
        pitch -= 0.024543693f * (f32)x / 40.0f;
        distance += 2.0f * (f32)z / 40.0f;
    }
    if (SzPad_IsPress(0)) {
        yaw += 0.024543693f * (f32)SzPad_GetPressInfo(0, 1) / 64.0f;
        yaw -= 0.024543693f * (f32)SzPad_GetPressInfo(0, 0) / 64.0f;
        pitch += 0.024543693f * (f32)SzPad_GetPressInfo(0, 2) / 64.0f;
        pitch -= 0.024543693f * (f32)SzPad_GetPressInfo(0, 3) / 64.0f;
        distance += 2.0f * (f32)SzPad_GetPressInfo(0, 8) / 64.0f;
        distance -= 2.0f * (f32)SzPad_GetPressInfo(0, 9) / 64.0f;
    } else {
        if (SzPad_Check(0, 1, 0x8000)) {
            yaw += 0.024543693f;
        }
        if (SzPad_Check(0, 1, 0x2000)) {
            yaw -= 0.024543693f;
        }
        if (SzPad_Check(0, 1, 0x1000)) {
            pitch += 0.024543693f;
        }
        if (SzPad_Check(0, 1, 0x4000)) {
            pitch -= 0.024543693f;
        }
        if (SzPad_Check(0, 1, 4)) {
            distance += 2.0f;
        }
        if (SzPad_Check(0, 1, 8)) {
            distance -= 2.0f;
        }
    }
    if (!(absf_001C12B0(yaw) <= 0.000001f &&
          absf_001C12B0(pitch) <= 0.000001f &&
          absf_001C12B0(distance) <= 0.000001f)) {
        f32 minimum;
        camera = *(Vec4_001C12B0 *)SzView_GetLook(0);
        minimum = (f32)SzDuel_GetCamDist(SzDuel_Xax2New(SzModel_GetModelNo(0x1D)));
        camera.x = clamp_001C12B0(camera.x + distance, minimum, 300.0f);
        camera.y = func_001A6C30(6.2831855f + (camera.y + yaw), 6.2831855f);
        camera.z = clamp_001C12B0(camera.z + pitch, -0.3926991f, 1.3744469f);
        SzView_SetLookSP(0, (f32 *)&camera);
        cameraSPX = *(Vec4_001C12B0 *)SzView_GetSP(0);
#ifdef DOTR_DREAMCAST
        SzView_SetPointLight(0, 4, (s32)&cardViewerLight);
#else
        SzView_SetPointLight(0, 4, (s32)cardViewerLight);
#endif
    }
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws the 3D card viewer. */
void SzDuel_Draw3DView(void) {
    RhBase_SetVifPacketArea(SzDuel_Draw3DView_Pipe(RhBase_GetVifPacketArea()));
}
#endif

struct DotrView3dVector {
    float x;
    float y;
    float z;
    float w;
};
struct DotrView3dAngles {
    int x;
    int y;
    int z;
    int w;
};
struct DotrView3dLight {
    float unknown_00[4];
    struct DotrView3dVector position;
    float unknown_20;
    float unknown_24;
    float unknown_28[2];
};
struct DotrView3dControl {
    unsigned char unknown_0000[0xd35];
    unsigned char unknown_d35;
};
extern struct DotrView3dVector D_00291460;
extern struct DotrView3dAngles D_00291470;
extern struct DotrView3dVector D_00291480;
extern struct DotrView3dLight cardViewerLight; /* original: gSzDuel_PointLight */
extern struct DotrView3dControl D_00317490_b;
#ifdef DOTR_DREAMCAST
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
static s32 deck_fade_cursor(s32 packet, f32 *position, u8 alpha, f32 width, f32 height);
#endif
#define func_001FAF60_b SzView_GetLook
#define func_001F9D30_b SzView_GetCP
#define func_001F2920_b SzModel_GetModelNo
#define func_001F9AD0_b SzView_GetSP
#define func_001F9940_b(i,p,l) SzView_SetPointLight(i,p,(s32)(l))
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
/* The original packet caller is an adapter, not the retained scene API. */
static int viewer_pipe_model(void *context, unsigned slot, const float pos[4], const int rot[4]) {
    int *packet = context;
    if (slot == 29)
        *packet = SzModel_Draw_Pipe(*packet, slot, 0, 0, 0, 0, 0);
    else
        *packet = SzModel_DrawWithOutCalc_Pipe(*packet, slot, (s32)pos, (s32)rot, 0, 0, 0);
    return 0;
}

static int viewer_pipe_fade(void *context, const float pos[4], unsigned alpha, float width, float depth) {
    int *packet = context;
    *packet = deck_fade_cursor(*packet, (float *)pos, alpha, width, depth);
    return 0;
}
#endif
#else
extern void *func_001FAF60_b(int index);
extern void *func_001F9D30_b(int index);
extern int func_001F2920_b(int index);
extern void *func_001F9AD0_b(int index);
extern int func_001F9940_b(int index, int position, struct DotrView3dLight *in);
extern int func_001EFA80_b(int cursor, int index, struct DotrView3dVector *c,
                                        void *d, int e, int f, int g);
extern int func_001C1FE0_b(int a, struct DotrView3dVector *centre, int alpha,
                                      float dx, float dz);
extern int func_001EE4B0_b(int cursor, int index, int c, void *d, int e, int f, int g);
#endif
#define VIEW3D_MAX(a, b) (((a) > (b)) ? (a) : (b))
#define VIEW3D_MIN(a, b) (((a) < (b)) ? (a) : (b))

#ifdef DOTR_DREAMCAST
int dotr_viewer_apply_camera(unsigned xax, const float pivot[3], const float *previous_y) {
    if (!pivot || xax >= 0x356 || (previous_y && !__builtin_isfinite(*previous_y)))
        return -EINVAL;
    if (SzModel_IsModelLoading(29) || !SzModel_IsModelDisp(29))
        return -EAGAIN;
    if (SzModel_GetModelNo(29) != (int)xax)
        return -ESTALE;
    if (duelState.b[0xd35]) {
        if (!previous_y)
            return 0;
        const void *target = (const void *)SzView_GetCP(0);
        if (!target)
            return -ENODATA;
        struct DotrView3dVector cp;
        __builtin_memcpy(&cp, target, sizeof(cp));
        cp.y += VIEW3D_MIN(VIEW3D_MAX(*previous_y - cp.y, -1.0f), 1.0f);
        return SzView_SetCP(0, &cp) ? 0 : -EIO;
    }

    const int distance = SzDuel_GetCamDist(SzDuel_Xax2New(xax));
    if (distance <= 0 || !__builtin_isfinite(pivot[0]) || !__builtin_isfinite(pivot[1]) ||
        !__builtin_isfinite(pivot[2]))
        return -EBADMSG;
    struct DotrView3dVector centre = {-pivot[0], -pivot[1], -pivot[2], 1.0f};
    struct DotrView3dVector look = D_00291480;
    look.x = (float)distance;
    if (!SzModel_SetPos(29, &centre) || !SzView_SetLookSP(0, &look.x))
        return -EIO;
    const void *origin = (const void *)SzView_GetSP(0);
    if (!origin)
        return -ENODATA;
    cardViewerLight.unknown_20 = look.x;
    cardViewerLight.unknown_24 = 2.0f * look.x;
    __builtin_memcpy(&cardViewerLight.position, origin, sizeof(cardViewerLight.position));
    if (!SzView_SetPointLight(0, 4, (s32)&cardViewerLight))
        return -EIO;
    duelState.b[0xd35] = 1;
    return 0;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws the 3D card viewer: the monster model fitted to the view, and its name. */
int SzDuel_Draw3DView_Pipe(int cursor)
{
    struct DotrView3dControl *control = &D_00317490_b;
#ifndef DOTR_DREAMCAST
    struct DotrView3dVector pos = D_00291460;
    struct DotrView3dAngles rot = D_00291470;
#endif
    struct DotrView3dVector centre;
    struct DotrView3dVector cp;
    struct DotrView3dVector look;
    float dist;
#ifndef DOTR_DREAMCAST
    int i;
    int j;
#endif

    if (SzModel_IsModelDisp(29)) {
        func_001FAF60_b(0);
        SzModel_GetRadius(29);
        if (control->unknown_d35 != 0) {
            if (SzModel_GetCenter(29, &centre)) {
                cp = *(struct DotrView3dVector *)func_001F9D30_b(0);
                cp.y += VIEW3D_MIN(VIEW3D_MAX(centre.y - cp.y, -1.0f), 1.0f);
                SzView_SetCP(0, &cp);
            }
        } else {
            if (SzModel_GetCenterOfs(29, &centre.x)) {
                dist = (float)SzDuel_GetCamDist(SzDuel_Xax2New(func_001F2920_b(29)));
                look = D_00291480;
                centre.x *= -1.0f;
                centre.y *= -1.0f;
                centre.z *= -1.0f;
                look.x = dist;
                SzModel_SetPos(29, &centre);
                SzView_SetLookSP(0, &look.x);
                cardViewerLight.unknown_20 = dist;
                cardViewerLight.unknown_24 = 2.0f * dist;
                cardViewerLight.position = *(struct DotrView3dVector *)func_001F9AD0_b(0);
                func_001F9940_b(0, 4, &cardViewerLight);
            }
            control->unknown_d35++;
        }
    }
#ifdef DOTR_DREAMCAST
    const dotr_viewer_scene_sink_t sink = {viewer_pipe_model, viewer_pipe_fade, &cursor};
    dotr_viewer_visit_scene(&sink);
    return cursor;
}
#endif
#endif

#ifdef DOTR_DREAMCAST
int dotr_viewer_visit_scene(const dotr_viewer_scene_sink_t *sink) {
    if (!sink || !sink->model || !sink->fade)
        return -EINVAL;
    float pos[4] = {D_00291460.x, D_00291460.y, D_00291460.z, D_00291460.w};
    int rot[4] = {D_00291470.x, D_00291470.y, D_00291470.z, D_00291470.w};
    int status;
    for (int i = 5; i >= -5; --i) {
        pos[1] = (float)(i * 500);
        status = sink->model(sink->context, 38, pos, NULL);
        if (status < 0) return status;
    }
    for (int i = 5; i >= -5; --i) {
        pos[1] = (float)(i * 500);
        for (int j = 0; j < 12; ++j) {
            rot[1] = j * 0x10000 / 12;
            status = sink->model(sink->context, 36, pos, rot);
            if (status < 0) return status;
        }
    }
    pos[1] = 0;
    for (int j = 0; j < 6; ++j) {
        rot[1] = j * 0x10000 / 6;
        status = sink->model(sink->context, 37, pos, rot);
        if (status < 0) return status;
    }
    for (int side = 1; side >= -1; side -= 2) {
        for (int i = 0; i < 5; ++i) {
            pos[1] = (float)(side * (2500 - i * 100));
            status = sink->fade(sink->context, pos, 16, 1500.0f, 1500.0f);
            if (status < 0) return status;
        }
    }
    pos[1] = -500.0f;
    for (unsigned slot = 34; slot <= 35; ++slot) {
        status = sink->model(sink->context, slot, pos, NULL);
        if (status < 0) return status;
    }
    return sink->model(sink->context, 29, NULL, NULL);
#else
    for (i = 5; i >= -5; i--) {
        pos.y = (float)(i * 500);
        cursor = func_001EFA80_b(cursor, 38, &pos, 0, 0, 0, 0);
    }
    for (i = 5; i >= -5; i--) {
        pos.y = (float)(i * 500);
        for (j = 0; j < 12; j++) {
            rot.y = j * 0x10000 / 12;
            cursor = func_001EFA80_b(cursor, 36, &pos, &rot, 0, 0, 0);
        }
    }
    pos.y = 0.0f;
    for (j = 0; j < 6; j++) {
        rot.y = j * 0x10000 / 6;
        cursor = func_001EFA80_b(cursor, 37, &pos, &rot, 0, 0, 0);
    }
    for (i = 0; i < 5; i++) {
        pos.y = (float)(2500 - i * 100);
        cursor = func_001C1FE0_b(cursor, &pos, 16, 1500.0f, 1500.0f);
    }
    for (i = 0; i < 5; i++) {
        pos.y = (float)(-2500 + i * 100);
        cursor = func_001C1FE0_b(cursor, &pos, 16, 1500.0f, 1500.0f);
    }
    pos.y = -500.0f;
    cursor = func_001EFA80_b(cursor, 34, &pos, 0, 0, 0, 0);
    cursor = func_001EFA80_b(cursor, 35, &pos, 0, 0, 0, 0);
    return func_001EE4B0_b(cursor, 29, 0, 0, 0, 0, 0);
#endif
}
#undef VIEW3D_MAX
#undef VIEW3D_MIN

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
typedef struct Vertex_001C1FE0 {
    f32 x, y, z;
    u8 pad0C[0xC];
    u8 r, g, b, a;
    f32 q;
    u8 pad20[0x10];
} Vertex_001C1FE0;

typedef struct Prim_001C1FE0 {
    u16 flags;
    u16 kind;
    u32 pad;
    u64 value;
    u64 alpha;
    u64 tex0;
    u64 tex1;
    u64 clamp;
} Prim_001C1FE0;

/* Fills a primitive header. */
static inline void initPrim_001C1FE0(s32 kind, void *prim) {
    ((Prim_001C1FE0 *)prim)->kind = kind;
    ((Prim_001C1FE0 *)prim)->flags = 0;
    ((Prim_001C1FE0 *)prim)->value = 0;
    ((Prim_001C1FE0 *)prim)->pad = 0;
}

/* Draws a fading square board under a model. */
#ifdef DOTR_DREAMCAST
static s32 deck_fade_cursor(s32 packet, f32 *position, u8 alpha, f32 width, f32 height) {
#else
void lSzDuel_DrawFadeBoard_Pipe(s32 packet, f32 *position, u8 alpha, f32 width, f32 height) {
#endif
    DECK_EE(extern s32 ExSortNode_Pipe(s32, void *, s32, s32, s32, s32);)
    void *scratchpad = (void *)SCRATCHPAD_ADDR;
    Vertex_001C1FE0 *vertices = (Vertex_001C1FE0 *)((u8 *)scratchpad + 0x2000);
    s32 count;
    Prim_001C1FE0 prim;

    vertices[0].r = 0x80;
    vertices[0].g = 0x80;
    vertices[0].b = 0x80;
    vertices[0].a = alpha;
    vertices[0].q = 1.0f;
    vertices[0].x = position[0] - width;
    vertices[0].y = position[1];
    vertices[0].z = position[2] - height;
    vertices[1].x = position[0] + width;
    vertices[1].y = position[1];
    vertices[1].z = position[2] - height;
    vertices[2].x = position[0] + width;
    vertices[2].y = position[1];
    vertices[2].z = position[2] + height;
    vertices[3].x = position[0] - width;
    vertices[3].y = position[1];
    vertices[3].z = position[2] + height;
    vertices[4].x = position[0] - width;
    vertices[4].y = position[1];
    vertices[4].z = position[2] - height;
    count = Ex3d_NodeL2V(0, 5, vertices, 0xAA, scratchpad, 0, 0);
    Ex3d_NodeV2S(NULL, count, vertices);
    initPrim_001C1FE0(5, &prim);
    ExAssignAlpha(&prim, ExGetAlphaVal(2));
#ifdef DOTR_DREAMCAST
    return ExSortNode_Pipe(packet, &prim, count, (s32)vertices, 0, 0);
}

void lSzDuel_DrawFadeBoard_Pipe(s32 packet, f32 *position, u8 alpha, f32 width, f32 height) {
    (void)deck_fade_cursor(packet, position, alpha, width, height);
#else
    ExSortNode_Pipe(packet, &prim, count, (s32)vertices, 0, 0);
#endif
}
#endif
