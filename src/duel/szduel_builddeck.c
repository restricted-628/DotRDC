/* The duel screen, part 3 of 12: building a deck (sorting, passwords, reincarnation). */

#include "common.h"
#include "dreamcast/gallery_selection.h"
#include "dreamcast/viewer_scene.h"
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
#include "dreamcast/viewer_entry.h"
#endif
#include <errno.h>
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

struct DotrView3dLight;
/* The two visible columns belong to a single deck editor. Recount the
 * 854 x 9 inventory slots only at entry or after a possible edit. */
static int deck_bag_total = -1;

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
    deck_bag_total = -1;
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
    deck_bag_total = -1;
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

/* Native portraits and card art are leased by the frame, not overwritten
 * by reincarnation. Unrelated reads must not disable its button or hint. */
static int can_reincarnate(s32 player, s32 copies) {
#ifndef DOTR_DREAMCAST_DECK_EDIT
    if (SzFile_InqRequestEx() != 0)
        return 0;
#endif
    return copies > 0 && Taku_Get_Duel5_flg() >= 5 &&
        (lSzDuel_IsDeckReady(player, 0) || lSzDuel_IsDeckReady(player, 1) ||
         lSzDuel_IsDeckReady(player, 2));
}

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
#ifndef DOTR_DREAMCAST_DECK_EDIT
    if ((SzFile_InqRequestEx() == 0) && (d->dirty != 0)) {
        SzText_LoadMerge(player + 5, 1);
        d->dirty = 0U;
    }
#endif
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
#if defined(DOTR_DREAMCAST_FIRST_PRACTICE)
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
            usable = can_reincarnate(player, usable);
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
                            deck_bag_total = -1;
                            if (*d->deckList != 0x3E7) {
                                SzData_PullDeckLeader((s32) player, slot);
                                *d->deckList = 0x3E7;
                            }
                            if (SzData_PushDeckLeader((s32) player, slot, (s32) card) != 0) {
                                *d->deckList = card;
                                lSzDuel_ReqGhostCard(card, (s32) d->trunkRow, 1, 0, 0);
#ifndef DOTR_DREAMCAST_DECK_EDIT
                                SzText_Free(2, (s32) player);
                                d->dirty = 1U;
#endif
                            }
                            SzSound_PlaySE(0, 4);
                        } else {
                            SzSound_PlaySE(0, 6);
                        }
                    } else {
                        SzSound_PlaySE(0, 6);
                    }
                } else if (SzPad_Check(0, 2, 0xC0) != 0) {
                    deck_bag_total = -1;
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
#if defined(DOTR_DREAMCAST_FIRST_PRACTICE)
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
                d->dirty = 1U;
#endif
                SzSound_PlaySE(0, 9);
            } else if (SzPad_Check(0, 2, 0xC0) != 0) {
                deck_bag_total = -1;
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
                        d->dirty = 1U;
#endif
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
#if defined(DOTR_DREAMCAST_FIRST_PRACTICE)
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
                deck_bag_total = -1;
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

static s32 bag_cmp(const void *a,const void *b) { return lSzDuel_SortFunc1((s32)a,(s32)b); }
static s32 deck_cmp(const void *a,const void *b) { return lSzDuel_SortFunc2((s32)a,(s32)b); }
#define BAG_COMPARE DECK_CALLBACK(bag_cmp)
#define DECK_COMPARE DECK_CALLBACK(deck_cmp)
/* Sorts the trunk list by the chosen sort keys. */
void lSzDuel_SortBag(void) {
    func_00199BC0(D_00317B68, 0x356, 2, BAG_COMPARE);
}

/* Sorts the deck list by the chosen sort keys. */
void lSzDuel_SortDeck(void) {
    func_00199BC0(D_00317B6C + 2, 0x28, 2, DECK_COMPARE);
}

#define DECK_KEY(i) ((s32 (*)(u16 *,u16 *))sortCompareFuncs[i])
#define DECK_ELEMENT(p) ((u16 *)(p))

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

/* Draws the basic page of the card-detail window: picture, number, name, type, attribute, level, attack and
   defence. */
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


    extern Vec4_001C12B0 cameraSPX;
    extern struct DotrView3dLight cardViewerLight;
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
        SzView_SetPointLight(0, 4, (s32)&cardViewerLight);
    }
}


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
#define func_001FAF60_b SzView_GetLook
#define func_001F9D30_b SzView_GetCP
#define func_001F2920_b SzModel_GetModelNo
#define func_001F9AD0_b SzView_GetSP
#define func_001F9940_b(i,p,l) SzView_SetPointLight(i,p,(s32)(l))
#define VIEW3D_MAX(a, b) (((a) > (b)) ? (a) : (b))
#define VIEW3D_MIN(a, b) (((a) < (b)) ? (a) : (b))

int dotr_viewer_apply_camera(unsigned xax, const float pivot[3], const float *previous_y) {
    if (!pivot || xax >= 0x356)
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
    if (distance <= 0)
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
}
#undef VIEW3D_MAX
#undef VIEW3D_MIN
