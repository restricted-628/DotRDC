/* The default computer AI (duelistControllerDefault): Simon McMooran (duelist 0), the Stonehenge duelists and every duelist without its own AI. */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "rules/exodia_count.h"
#endif
#include "ai_calls.h"
#include "ai_duel_calls.h"

AI_PS2_DECL(s32 TaLogic_GetInputQueFromMinimumTask_b(void *, void *, s32);)

#define MAX_0016B3C0(a, b) ((a) > (b) ? (a) : (b))
#define MIN_0016B3C0(a, b) ((a) < (b) ? (a) : (b))

/* The unit of side `nSide` controlled by the opponent that this duelist wants back. */
s32 TaLogicCom_Default_GetRevoltObj(s32 nSide) {
    extern s32 SzDuel_GetUnitCurseRest(s32, s32);
    extern s32 SzDuel_GetUnitSpellRest(s32, s32);
    s32 pos;
    s32 x0;
    s32 y0;
    u16 *p;
    s32 x;
    s32 y;
    s32 bestPos;
    s32 i;
    s32 best;
    u32 obj;
    s32 score;
    s32 cur;
    s32 found;
    u16 list[22];

    pos = SzDuel_GetUnitLoc(nSide == 0 ? 1 : 0, 0);
    if (Ta_SearchUncTypeNaturalEffectUserNum(0x39) > 0) {
        return -1;
    }
    obj = Ta_RemoveObjFromFlagLst(SearchUnitByRange(0, 0, nSide, 2, 0x21, 0xE), nSide);
    p = list;
    for (i = 0; i < 22; i++) {
        p[i] = 0xFFFF;
    }
    TaLogic_GetUnitCtlLst(nSide == 0 ? 1 : 0, list, 0x34, 0);
    found = -1;
    bestPos = found;
    best = 1;
    i = 0;
    AI_SNAPSHOT_UNITS(list);
    if (i < AI_UNIT_LIMIT(list)) {
        x0 = pos >> 8;
        y0 = pos & 0xFF;
        do {
            cur = SzDuel_GetUnitLoc(*p >> 8, *p & 0xFF);
            x = cur >> 8;
            y = cur & 0xFF;
            if (MAX_0016B3C0(y0, y) - MIN_0016B3C0(y0, y) + (MAX_0016B3C0(x0, x) - MIN_0016B3C0(x0, x)) == 1) {
                if (SzDuel_GetUnitStatus(*p >> 8, *p & 0xFF, 1) == 0 &&
                    SzDuel_GetUnitCurseRest(*p >> 8, *p & 0xFF) == 0 &&
                    SzDuel_GetUnitSpellRest(*p >> 8, *p & 0xFF) == 0) {
                    if ((score = TaUtil_GetUnitAP(*p >> 8, *p & 0xFF, y, x)) >= best) {
                        bestPos = *p;
                        if (bestPos == Ta_GetUnitOwnerIDFromLstCount(obj, 0)) {
                            found = bestPos;
                        }
                        best = score;
                    }
                }
            }
            p++;
            i++;
        } while (i < AI_UNIT_LIMIT(list));
    }
    if (bestPos < 0) {
        return -1;
    }
    return ((u16)bestPos << 16) | (u16)found;
}

/* Whether this duelist opens (turns face up) unit (nSide, nID) now: 0 no, 1 or 2 by its kind. */
s32 TaLogicCom_Default_IsOpenUnit(s32 nSide, s32 nID, void *pInfo) {
    s32 mask = 0;
    s32 count = 0;
    s32 owner;
    s32 *effect;
    s32 card;
    s32 position;
    s32 i;
    s32 y;
    s32 x;
    s32 y55;
    s32 x55;
    s32 index55;
    s32 value;
    s32 otherCount;
    s32 otherMask;
    s32 otherIndex;
    s32 handIndex;
    u32 word;
    s16 buffer[24];
    extern s32 SzDuel_GetUnitCardNo();
    extern s32 SzDuel_GetUnitCurseRest();
    AI_PS2_DECL(extern s32 SzDuel_GetGraveCount();)
    AI_PS2_DECL(extern s32 SzData_GetRank();)

    card = AI_CARD_NO(nSide,nID);
    position = SzDuel_GetUnitLoc(nSide, nID);
    owner = Ta_IsUnitControl(nSide, nID);
    effect = SzDuel_GetUnitEffect(nSide, nID, 0);
    TaUtil_GetUnitLst(owner, 2, buffer);
    if (SzDuel_GetUnitStatus(nSide, nID, 4)) {
        return 0;
    }
    if (TaLogicCom_Default_IsExzParts(card) == 1) {
        if (TaLogic_Default_IsTactixExz(owner) == 1 && TaLogic_Default_IsExzodia(owner) == 4) {
            return 1;
        }
    }

    switch (SzDuel_GetUnitKind(nSide, nID) >> 5) {
    case 5:
        if (TaLogic_GetActionReaction(nSide, nID, 0, 0, 6, 0) == 5) {
            return 2;
        }
        if (TaLogicCom_Default_IsDoCerem(Ta_IsUnitControl(nSide, nID), card) == 1 &&
            SzDuel_GetField(position & 0xFF, position >> 8) != 9) {
            return 1;
        }
        break;
    case 1:
        if (TaLogic_GetActionReaction(nSide, nID, 0, 0, 6, 0) == 5) {
            return 2;
        }
        if (effect == NULL) {
            return 2;
        }
        word = (u32)effect[0];
        switch (word >> 8) {
        case 0x17:
        case 0x49:
            if (TaLogicCom_Default_IsUseObjEffect(owner, (word >> 6) & 3, word & 0x3F) == 1) {
                return 1;
            }
            break;
        case 0x18:
            mask = SearchUnitByRange(0, 0, owner, 2, 0x34, 0xE);
            for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(mask); i++) {
                value = Ta_GetUnitOwnerIDFromLstCount(mask, i);
                if (SzDuel_GetUnitStatus(value >> 8, value & 0xFF, 4) == 1) {
                    count++;
                }
            }
            if (count > 5) {
                return 1;
            }
            break;
        case 2:
            value = TaLogic_GetLandChange(SzDuel_GetUnit(nSide, nID), position & 0xFF,
                                 position >> 8, *(u8 *)(effect + 1), 8, 2);
            if (value >= 0 && value == position) {
                return 1;
            }
            break;
        case 4:
            switch ((u32)effect[1] >> 16) {
            case 0x12:
                value = TaLogicCom_Default_GetUseXYRangeSpell(nSide, effect);
                if (value >= 0 && ((position & 0xFF) == (value & 0xFF) ||
                                  (position >> 8) == (value >> 8))) {
                    return 1;
                }
                break;
            case 0x13:
            default:
                if (TaLogicCom_Default_IsUseObjEffect(owner, (word >> 6) & 3, word & 0x3F) == 1) {
                    return 1;
                }
                break;
            }
            break;
        case 0xD:
            if (((word >> 6) & 3) == 1) {
                if (((u32)effect[1] >> 16) == 4) {
                    if (SzDuel_GetLP(owner) < 1201) {
                        return 1;
                    }
                    break;
                }
                return 1;
            }
            if ((word & 0x3F) == 0x32) {
                if (Ta_GetUnitNum(owner == 0 ? 1 : 0, 3) > 3) {
                    return 1;
                }
                break;
            }
            return 1;
        case 0x1F:
            if (card == 0x2DD && TaLogicCom_Default_GetRevoltObj(owner) >= 0) {
                return 1;
            }
            break;
        case 0x20:
            for (mask = 0; mask < 11; mask++) {
                if (SzDuel_GetUnitCurseRest(nSide, mask) == 0xFF) {
                    return 1;
                }
            }
            break;
        case 0x12:
            mask = SearchUnitByRange(0, 0, owner, 1, word & 0x3F, 0xE);
            if (Ta_GetUnitNumFrom22bitFlagList(mask) > 2) {
                return 1;
            }
            break;
        case 0x21:
            {
                s32 targetPosition;
                s32 sourcePosition;
                s32 targetY;

                TaLogic_GetUnitCtlLst2(owner == 0 ? 1 : 0, (u16 *)buffer, 0x1D, 0, 0);
                value = TaLogic_GetMaxApUnit((u16 *)buffer);
                nSide = value >> 8;
                nID = value & 0xFF;
                sourcePosition = SzDuel_GetUnitLoc(nSide, nID);
                TaLogic_GetUnitCtlLst(owner, (u16 *)buffer, 0x1D, 1);
                value = TaLogic_GetMaxApUnit((u16 *)buffer);
                card = value >> 8;
                targetY = value & 0xFF;
                targetPosition = SzDuel_GetUnitLoc(card, targetY);
                TaUtil_GetUnitLst(owner, 1, buffer);
                owner = sourcePosition & 0xFF;
                count = sourcePosition >> 8;
                if (TaUtil_GetUnitAP(nSide, nID, owner, count) >= 2500) {
                    count = TaUtil_GetUnitAP(nSide, nID, owner, count);
                    if (TaUtil_GetUnitAP(card, targetY, targetPosition & 0xFF,
                                     targetPosition >> 8) < count) {
                        return 1;
                    }
                }
            }
            break;
        case 0x36:
            return 1;
        case 0x25:
            switch (word & 0x3F) {
            case 0x21:
                if (TaLogic_IsAttackedNow(nSide, nID, 0) == 1) {
                    return 1;
                }
                break;
            case 0x22:
                if (TaLogic_IsAttackedNow(owner, 0, 0) == 1) {
                    return 1;
                }
                break;
            case 0x34:
            default:
                if (TaLogic_IsAttackedNow(owner, 0, 0) == 1) {
                    return 1;
                }
                break;
            }
            break;
        case 0x26:
            if (SzDuel_InqHandPhase(owner) == 0) {
                return 1;
            }
            break;
        case 0x27:
            if (SzDuel_GetSummonPower(owner) < 4) {
                return 1;
            }
            break;
        case 0x28:
            if (TaLogic_IsAttackedNow(owner, 0, 0) == 1) {
                return 1;
            }
            break;
        }
        break;
    case 0:
        if (TaUtil_IsExMonster(nSide, nID) == 0) {
            return 2;
        }
        effect = Ta_GetUnitEffect(nSide, nID, 2);
        if (effect == NULL) {
            return 2;
        }
        word = (u32)effect[0];
        switch (word >> 8) {
        case 0xC:
        case 0x34:
        case 0xD:
        case 0xE:
        case 0x22:
        case 0x3B:
        case 0x56:
        case 0x43:
        case 0xF:
            return 1;
        case 0xB:
        case 0x4E:
        case 0x12:
        case 0x4D:
        case 6:
            mask = SearchUnitByRange(0, 0, nSide, 1, word & 0x3F, 0xE);
            if ((u32)mask > 1) {
                return 1;
            }
            break;
        case 0x13:
        case 0x17:
            if (((word >> 6) & 1) &&
                SearchUnitByRange(0, 0, nSide, 1, word & 0x3F, 0xE) != 0) {
                return 2;
            }
            mask = TaLogic_RemoveHideUnit(SearchUnitByRange(0, 0, nSide, 2,
                                            (u32)effect[0] & 0x3F, 0xE));
            if ((u32)mask > 2) {
                return 1;
            }
            break;
        case 0x47:
            mask = SearchUnitByRange(0, 0, nSide, 2, 0x34, 0xE);
            for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(mask); i++) {
                value = Ta_GetUnitOwnerIDFromLstCount(mask, i);
                x = value >> 8;
                y = value & 0xFF;
                if (SzDuel_GetUnitCurseRest(x, y) > 0 && SzDuel_GetUnitCurseRest(x, y) != 0xFF) {
                    return 1;
                }
            }
            break;
        case 0x53:
            for (handIndex = 0; handIndex < SzDuel_GetGraveCount(nSide); handIndex++) {
                if ((TaHand_GetCardKind(SzDuel_InqGrave(nSide, handIndex)) >> 5) == 0) {
                    count++;
                }
            }
            for (handIndex = 0; handIndex < SzDuel_GetGraveCount(nSide == 0 ? 1 : 0); handIndex++) {
                if ((TaHand_GetCardKind(SzDuel_InqGrave(nSide == 0 ? 1 : 0, handIndex)) >> 5) == 0) {
                    count++;
                }
            }
            if (count > 5) {
                return 1;
            }
            break;
        case 0x54:
            mask = SearchUnitByRange(0, 0, nSide, 3, 0x21, 0xE);
            value = Ta_GetUnitOwnerIDFromLstCount(mask, 0);
            if (nSide == Ta_IsUnitControl(value >> 8, value & 0xFF) &&
                value != ((nSide << 8) | nID)) {
                return 1;
            }
            break;
        case 0x55:
            mask = SearchUnitByRange(0, 0, nSide, 1, 0x34, 0xE);
            for (index55 = 0; index55 < Ta_GetUnitNumFrom22bitFlagList(mask); index55++) {
                value = Ta_GetUnitOwnerIDFromLstCount(mask, index55);
                x55 = value >> 8;
                y55 = value & 0xFF;
                if (SzDuel_GetUnitCurseRest(x55, y55) > 0 && SzDuel_GetUnitCurseRest(x55, y55) != 0xFF) {
                    return 1;
                }
            }
            break;
        case 0x58:
            if ((s32)SzData_GetRank(nSide == 0 ? 1 : 0,
                            SzDuel_GetUnitCardNo(nSide == 0 ? 1 : 0, 0)) >= 6) {
                return 1;
            }
            break;
        }
        effect = Ta_GetUnitEffect(nSide, nID, 3);
        if (effect == NULL) {
            return 2;
        }
        word = (u32)effect[0];
        switch (word >> 8) {
        case 0x12:
            if (((u32)effect[1] >> 16) == 0x16) {
                mask = SearchUnitByRange(0, 0, owner, 1, word & 0x3F, 0x16);
            } else {
                mask = SearchUnitByRange(0, 0, owner, 1,
                                    (((u32)effect[1] >> 16) << 16) | (word & 0x3F), 0xE);
            }
            if (Ta_GetUnitNumFrom22bitFlagList(mask) > 2) {
                return 1;
            }
            break;
        case 0x33:
            mask = SearchUnitByRange(0, 0, owner, 1,
                                (((u32)effect[1] >> 16) << 16) | (word & 0x3F), 0xE);
            if (Ta_GetUnitNumFrom22bitFlagList(mask) > 2) {
                return 1;
            }
            break;
        case 0x17:
            if ((word & 0x3F) == 0x1A) {
                return 2;
            }
            if (TaLogicCom_Default_IsUseObjEffect(owner, (word >> 6) & 3, word & 0x3F) == 1) {
                return 1;
            }
            break;
        case 0xD:
            return 1;
        case 0x23:
            if (TaLogicCom_Default_IsUseObjEffect(owner, (word >> 6) & 3, word & 0x3F) == 1) {
                return 1;
            }
            break;
        case 0x18:
            mask = SearchUnitByRange(0, 0, owner, 1, word & 0x3F, 0xE);
            for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(mask); i++) {
                value = Ta_GetUnitOwnerIDFromLstCount(mask, i);
                if (SzDuel_GetUnitStatus(value >> 8, value & 0xFF, 4) == 1) {
                    count++;
                }
            }
            if (count > 2) {
                return 2;
            }
            otherCount = 0;
            otherMask = SearchUnitByRange(0, 0, owner, 2, (u32)effect[0] & 0x3F, 0xE);
            for (otherIndex = 0; otherIndex < Ta_GetUnitNumFrom22bitFlagList(otherMask); otherIndex++) {
                value = Ta_GetUnitOwnerIDFromLstCount(otherMask, otherIndex);
                if (SzDuel_GetUnitStatus(value >> 8, value & 0xFF, 4) == 1) {
                    otherCount++;
                }
            }
            if (otherCount > 5) {
                return 1;
            }
            break;
        case 4:
            if ((word & 0x3F) == 0x1A) {
                return 2;
            }
            if ((word & 0x3F) == 0x30) {
                if (TaLogicCom_Default_IsUseObjEffect(owner, (word >> 6) & 3, word & 0x3F) == 1) {
                    return 1;
                }
            } else if (((u32)effect[1] >> 16) != 0) {
                value = SzDuel_GetUnitLoc(nSide, nID);
                mask = SearchUnitByRange(value & 0xFF, value >> 8, owner,
                                    ((u32)effect[0] >> 6) & 3, (u32)effect[0] & 0x3F,
                                    (u32)effect[1] >> 16);
            } else {
                mask = SearchUnitByRange(0, 0, owner, (word >> 6) & 3, word & 0x3F, 0xE);
            }
            for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(mask); i++) {
                value = Ta_GetUnitOwnerIDFromLstCount(mask, i);
                nSide = value >> 8;
                nID = value & 0xFF;
                if (owner == Ta_IsUnitControl(nSide, nID)) {
                    return 2;
                }
                if (SzDuel_GetUnitStatus(nSide, nID, 4)) {
                    count++;
                }
            }
            if (count > 1) {
                return 1;
            }
            break;
        case 0x1A:
            if (SzDuel_GetSummonPower(nSide) < 4) {
                return 1;
            }
            break;
        case 0x26:
            if (SzDuel_InqHandPhase(owner) == 0) {
                return 1;
            }
            break;
        case 0x1F:
            if (Ta_SearchUncTypeNaturalEffectUserNum(0x39) > 0) {
                return 2;
            }
            word = (u32)effect[0];
            if ((word & 0x3F) == 0x1A) {
                return 2;
            }
            mask = SearchUnitByRange(0, 0, owner, (word >> 6) & 3, word & 0x3F, 0xE);
            if (Ta_GetUnitNumFrom22bitFlagList(mask) > 2) {
                return 1;
            }
            break;
        case 0x3C:
            if (SearchUnitByRange(position & 0xFF, position >> 8, owner, 1,
                              ((u32)*(u16 *)(effect + 1) << 16) | (word & 0x3F), 1) &&
                Ta_GetSummonablePiece(owner == 0 ? 1 : 0, 1) >= 0) {
                return 1;
            }
            break;
        case 0x46:
            if (TaLogic_IsAttackedNow(owner, 0, 0) == 1) {
                return 1;
            }
            break;
        case 0xC:
            return 1;
        case 0x57:
            if (SzDuel_GetHandCount(owner) == 0) {
                return 1;
            }
            break;
        }
        break;
    }
    return 2;
}

/* Whether using unit (nSide, nID)'s effect now hits enough targets (`sKey`). */
s32 TaLogicCom_Default_IsUseObjEffect(s32 nSide, s32 nID, s32 sKey) {
    s32 best_other;
    s32 best_own;
    s32 list;
    s32 i;
    s32 card;
    s32 lo;
    s32 hi;
    s32 value;

    for (i = 0; i < 22; i++) {
    }
    best_own = -1;
    best_other = -1;
    list = SearchUnitByRange(0, 0, nSide, nID, sKey, 14);
    for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(list); i++) {
        card = Ta_GetUnitOwnerIDFromLstCount(list, i);
        hi = card >> 8;
        lo = card & 0xFF;
        if (nSide == Ta_IsUnitControl(hi, lo)) {
            value = TaUtil_GetUnitAP(hi, lo, SzDuel_GetUnitLoc(hi, lo) & 0xFF, SzDuel_GetUnitLoc(hi, lo) >> 8);
            if (best_own < value) {
                best_own = value;
            }
        } else {
            value = TaUtil_GetUnitAP(hi, lo, SzDuel_GetUnitLoc(hi, lo) & 0xFF, SzDuel_GetUnitLoc(hi, lo) >> 8);
            if (best_other < value) {
                best_other = value;
            }
        }
    }
    if (best_own < best_other && best_other > 2500) {
        return 1;
    }
    if (nID & 1) {
        if (Ta_GetUnitNumFrom22bitFlagList(SearchUnitByRange(0, 0, nSide, 1, sKey, 14)) > 0) {
            return 0;
        }
    }
    if (nID >> 1) {
        if (Ta_GetUnitNumFrom22bitFlagList(SearchUnitByRange(0, 0, nSide, 2, sKey, 14)) > 3) {
            return 1;
        }
    }
    return 0;
}

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct DotrStateItem;
extern int func_001DEE50_b(int index);
struct DotrScanEntry {
    unsigned char unknown_00[3];
    unsigned char unknown_03;
};
struct DotrScanPair {
    unsigned word;
};
struct DotrScanHeld {
    struct DotrScanEntry *entry;
    int unknown_04[23];
};
extern struct DotrScanPair *func_001E09E0_b(struct DotrScanHeld *held, int n);

/* Whether side `nSide` should use a revive card now. */
int TaLogicCom_IsUseRevive(int nSide, int mask, int mode)
{
    struct DotrScanHeld held;
    int i;
    int best;
    int result;
    int id;
    struct DotrScanPair *pair;
    int n;
    int r;
    
    int mid;
    int hi;

    best = 40;
    result = -1;
    mode = (unsigned)(mode - 29) < 2 ? mode : (func_0019A5C8() % 2 == 0 ? 29 : 30);
    if (mode == 29) {
        if (SzDuel_GetUnitMonsterCount(nSide) >= 5) {
            return -1;
        }
        r = TaLogic_GetMaxAPGraveCard(nSide, mask);
        hi = r >> 24;
        mid = r >> 16;
        id = SzDuel_InqGrave(hi, mid & 0xF);
        if (TaHand_GetCardKind(id) >> 5 == 0) {
            SzDuel_InitCardInfo((int *)&held, id);
            if (SzDuel_GetUnitAP2((struct DotrStateItem *)&held, 0) >= 2500) {
                return hi | (mid & 0xFF);
            }
        }
    } else {
        if (SzDuel_GetUnitSpellCount(nSide) >= 5) {
            return -1;
        }
        if (mask & 1) {
            for (i = 0; i < AI_BIND(func_001DEE50_b,SzDuel_GetGraveCount)(nSide); i++) {
                id = SzDuel_InqGrave(nSide, i);
                if (TaHand_GetCardKind(id) >> 5 != 0) {
                    SzDuel_InitCardInfo((int *)&held, id);
                    pair = AI_BIND(func_001E09E0_b,SzDuel_GetUnitConstEffect2)(&held, 0);
                    n = held.entry->unknown_03;
                    if (n >= best && pair->word >> 8 != 20) {
                        best = n;
                        result = nSide << 16 | i;
                    }
                }
            }
        }
        if ((mask >> 1) & 1) {
            for (i = 0; i < AI_BIND(func_001DEE50_b,SzDuel_GetGraveCount)(nSide == 0 ? 1 : 0); i++) {
                id = SzDuel_InqGrave(nSide == 0 ? 1 : 0, i);
                if (TaHand_GetCardKind(id) >> 5 != 0) {
                    SzDuel_InitCardInfo((int *)&held, id);
                    pair = AI_BIND(func_001E09E0_b,SzDuel_GetUnitConstEffect2)(&held, 0);
                    n = held.entry->unknown_03;
                    if (n >= best && pair->word >> 8 != 20) {
                        best = n;
                        result = i | (nSide == 0 ? 1 : 0) << 16;
                    }
                }
            }
        }
        return result;
    }
    return -1;
}

/* The square where side `nSide`'s range magic hits most, into `pLoc`. */
s32 TaLogicCom_Default_GetUseXYRangeSpell(s32 nSide, s32 *pLoc) {
    u16 cells[0x16];
    s32 first;
    s32 second;
    s32 pos;
    s32 y;
    s32 i;
    s32 list;
    s32 x;
    u8 count;
    s32 cell;
    s32 col;
    s32 row;
    s32 j;

    for (j = 0; j < 0x16; j++) {
        cells[j] = 0xFFFF;
    }
    switch (*pLoc & 0x3F) {
    case 0x1D:
        TaLogic_GetUnitCtlLst2((nSide == 0) ? 1 : 0, cells, 0x1D, 0, 0);
        first = TaLogic_GetMaxApUnit(cells);
        for (j = 0; j < 0x16; j++) {
            cells[j] = 0xFFFF;
        }
        TaLogic_GetUnitCtlLst(nSide, cells, 0x1D, 1);
        second = TaLogic_GetMaxApUnit(cells);
        if (first >= 0 && second >= 0) {
            pos = SzDuel_GetUnitLoc(first >> 8, first & 0xFF);
            if (TaLogic_IsUnitWin(first, second, pos & 0xFF, pos >> 8) >= 0) {
                return pos;
            }
        }
        break;
    case 0x1E:
        for (x = 0; x < 7; x++) {
            for (y = 0; y < 7; y++) {
                count = 0;
                list = SearchUnitByRange(x, y, nSide, 1, 0x34, 0x12);
                for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(list); i++) {
                    cell = Ta_GetUnitOwnerIDFromLstCount(list, i);
                    row = cell >> 8;
                    col = cell & 0xFF;
                    if (SzDuel_GetUnitStatus(row, col, 4) == 0) {
                        count++;
                    } else if ((SzDuel_GetUnitKind(row, col) >> 5) != 0) {
                        count++;
                    }
                }
                if (count > 2) {
                    return (y << 8) | x;
                }
            }
        }
        break;
    }
    return -1;
}

typedef struct {
    s32 unk0;
    s32 value;
} Data_0016CE00;

/* Whether side `nSide` can play ritual card `nCardNo` now (it has the units to give up). */
s32 TaLogicCom_Default_IsDoCerem(s32 nSide, s32 nCardNo) {
    extern u32 TaHand_GetCardAPDP();
    s32 state[4];
    s32 index;
    s32 mask;
    u32 limit;
    s32 low;
    s32 high;
    s32 encoded;
    s32 position;
    Data_0016CE00 *data;

    data = TaHand_GetCardEffect(nCardNo, 0);
    Ta_GetCeremSacrifice(state, data->value);
    limit = TaHand_GetCardAPDP(data->value) >> 16;
    if ((mask = Ta_GetSacrificeUnit(state, nSide)) < 0) {
        return 0;
    } else {
        for (index = 0; index < Ta_GetUnitNumFrom22bitFlagList(mask); index++) {
            encoded = Ta_GetUnitOwnerIDFromLstCount(mask, index);
            high = encoded >> 8;
            low = encoded & 0xFF;
            position = SzDuel_GetUnitLoc(high, low);
            if (TaUtil_GetUnitAP(high, low, position & 0xFF, position >> 8) >= limit) {
                return 0;
            }
        }
        return 1;
    }
}

/* Whether card `nCardNo` is an Exodia part. */
s32 TaLogicCom_Default_IsExzParts(s32 nCardNo) {
    return ((u32) (nCardNo - 0x36) < 4U) ? 1 : 0;
}

/* Whether side `nSide`'s deck plays the Exodia tactic. */
s32 TaLogic_Default_IsTactixExz(s32 nSide) {
    extern s32 SzDuel_GetUnitCardNo();

    if (SzDuel_GetUnitCardNo(nSide, 0) == 0x3A) {
        if (SzData_CheckDeck(nSide, SzData_GetCurrentDeck(nSide), 0x36) >= 0 && SzData_CheckDeck(nSide, SzData_GetCurrentDeck(nSide), 0x37) >= 0 && SzData_CheckDeck(nSide, SzData_GetCurrentDeck(nSide), 0x38) >= 0 && SzData_CheckDeck(nSide, SzData_GetCurrentDeck(nSide), 0x39) >= 0) {
            return 1;
        }
    }
    return 0;
}

/* How many Exodia limbs side `nSide` has ready on its summon squares (0..4; 0 unless its leader is Exodia's
   head). Only the matching PS2 source leaves found[] uncleared. */
s32 TaLogic_Default_IsExzodia(s32 nSide) {
#ifdef DOTR_DREAMCAST
    return dotr_exodia_count(nSide, 0);
#else
    extern s32 SzDuel_GetUnitCardNo();
    extern s32 SzDuel_GetUnitCurseRest();
    extern s32 SzDuel_GetUnitSpellRest();
    s32 i;
    s32 count;
    s32 j;
    s32 type;
    s32 v;
    s32 found[4];

    count = 0;
    if (SzDuel_GetUnitCardNo(nSide, 0) == 0x3A) {
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 8; j++) {
                v = Ta_GetSommonPiecePreference(nSide, j);
                if (SzDuel_GetMapUnit(v & 0xFF, v >> 8) != 0) {
                    v = SzDuel_GetMapUnitID(v & 0xFF, v >> 8);
                    if (v >= 0) {
                        type = SzDuel_GetUnitCardNo(v >> 8, v & 0xFF);
                        if (type == Ta_GetExzodiaPartsCardNo(i) &&
                            SzDuel_GetUnitCurseRest(v >> 8, v & 0xFF) == 0 &&
                            SzDuel_GetUnitSpellRest(v >> 8, v & 0xFF) == 0 &&
                            (v >> 8) == nSide) {
                            found[i] = 1;
                        }
                    }
                }
            }
            count += found[i];
        }
        return count;
    }
    return 0;
#endif
}
#pragma conditional_move off

/* This duelist's move: picks the next unit to act, gives it a task and turns that into input `pInput`; returns 1
   when it set one. */
s32 TaLogic_Default_GetMinimumTask(void *pCtl, void *pInput, s32 wCursorPos) {
    UnitTask *tasks = pCtl;
    s32 side;
    s32 found;
    s32 result;
    s32 index;

    side = SzDuel_GetTurnOwner();
    found = 0;
    if ((result = TaLogic_Default_GetNextActiveUnit(AI_PLAYER(tasks,pCtl), side, (s32)pInput)) < 0) {
        return 0;
    }
    index = TaLogic_GetActionUnitFromOwnerID(tasks, result & 0xFFFF);
    if (index < 0) {
        return 0;
    }
    if ((result >> 16) == 1) {
        TaLogic_InitRogicControl(&tasks[index], 1);
        return 1;
    }
    TaLogic_Default_CommandUnit(&tasks[index]);
    switch ((tasks[index].mission >> 8) & 0xFF) {
    case TASK_RUN:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            TaLogic_Default_GetMinimumTask_RunMission(AI_TASK_ID(&tasks[index]), side, pInput, 1);
            found = 1;
        }
        break;
    case TASK_ATTACK:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            if (TaLogic_Default_GetMinimumTask_AtkMission(&tasks[index], side, pInput, 1) < 0) {
                TaLogic_InitRogicControl(&tasks[index], 1);
                return 1;
            }
            found = 1;
        }
        break;
    case TASK_SUMMON:
        if (TaLogic_Default_GetMinimumTask_Summon(tasks[index].ownerId, side, (s32)pInput) < 0) {
            TaLogic_InitRogicControl(&tasks[index], 1);
            *(u8 *)((u8 *)pInput + 2) = 0xFF;
            *(s32 *)((u8 *)pInput + 0xC) = 0;
        } else {
            TaLogic_InitRogicControl(&tasks[index], 1);
            found = 1;
        }
        break;
    case TASK_MOVETOLOCATION:
    case 15:
    case 16:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            TaLogic_Default_GetMinimumTask_MoveMission(&tasks[index], side, pInput, 1, 0);
            found = 1;
        }
        break;
    case TASK_CONFIRMUNIT:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            TaLogic_Default_GetMinimumTask_MoveMission(&tasks[index], side, pInput, 1, 1);
            found = 1;
        }
        break;
    case TASK_ENCHANT:
        TaLogic_GetMinimumTask_EncMission(&tasks[index], side, pInput, 1, 0, TaLogic_Default_GetWarnHideLvl(side), 5, 1);
        found = 1;
        break;
    case TASK_REVIVE:
        TaLogic_Default_GetMinimumTask_ReviveMission(AI_TASK_ID(&tasks[index]), side, pInput, 1);
        found = 1;
        break;
    case TASK_REVOLT:
        TaLogic_Default_GetMinimumTask_RevoltMission(AI_TASK_ID(&tasks[index]), side, pInput, 1);
        found = 1;
        break;
    case TASK_DO_NOTHING:
        TaLogic_GetMinimumTask_DoNone(&tasks[index], side, pInput);
        found = 1;
        break;
    default:
        found = 0;
        break;
    }
    if (found == 1) {
        return 1;
    }
    found = 0;
    switch (tasks[index].mission & 0xFF) {
    case 5:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            TaLogic_Default_GetMinimumTask_RunMission(AI_TASK_ID(&tasks[index]), side, pInput, 0);
            found = 1;
        }
        break;
    case 2:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            if (TaLogic_Default_GetMinimumTask_AtkMission(&tasks[index], side, pInput, 0) < 0) {
                TaLogic_Default_GetMinimumTask_RunMission(AI_TASK_ID(&tasks[index]), side, pInput, 0);
            }
            found = 1;
        }
        break;
    case 10:
        if (TaLogic_Default_GetMinimumTask_Summon(tasks[index].ownerId, side, (s32)pInput) < 0) {
            TaLogic_InitRogicControl(&tasks[index], 0);
            *(u8 *)((u8 *)pInput + 2) = 0xFF;
            found = 1;
            *(s32 *)((u8 *)pInput + 0xC) = 0;
        } else {
            TaLogic_InitRogicControl(&tasks[index], 0);
            found = 1;
        }
        break;
    case 6:
    case 15:
    case 16:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            TaLogic_Default_GetMinimumTask_MoveMission(&tasks[index], side, pInput, 0, 0);
            found = 1;
        }
        break;
    case 3:
        if (SzDuel_GetUnitStatus(tasks[index].ownerId >> 8, tasks[index].ownerId & 0xFF, 0) == 0) {
            TaLogic_Default_GetMinimumTask_MoveMission(&tasks[index], side, pInput, 0, 1);
            found = 1;
        }
        break;
    case 9:
        TaLogic_GetMinimumTask_EncMission(&tasks[index], side, pInput, 0, 0, TaLogic_Default_GetWarnHideLvl(side), 5, 1);
        found = 1;
        break;
    case 12:
        TaLogic_Default_GetMinimumTask_ReviveMission(AI_TASK_ID(&tasks[index]), side, pInput, 0);
        found = 1;
        break;
    case 13:
        TaLogic_Default_GetMinimumTask_RevoltMission(AI_TASK_ID(&tasks[index]), side, pInput, 0);
        found = 1;
        break;
    case 14:
        TaLogic_GetMinimumTask_DoNone(&tasks[index], side, pInput);
        break;
    default:
        return 0;
    }
    if (found == 1) {
        return 1;
    }
    return 0;
}

/* Whether card `value` is an Exodia limb (0x36..0x39). */
static inline s32 check_0016D6A0(s32 value) {
    s32 result = 1;

    result = ((u32)(value - 0x36) < 4) ? result : 0;
    return result;
}
#pragma conditional_move reset

/* Gives a unit of this duelist its order for this turn (attack, run, move, summon, guard). */
s32 TaLogic_Default_CommandUnit(void *pCtl) {
    s32 result0;
    s32 result1;

    extern s32 SzDuel_GetUnitCardNo();
    AI_PS2_DECL(extern s32 TaLogic022_CommandEfcMonster(UnitTask *pCtl);)

    result0 = SzDuel_GetUnitCardNo(*(u16 *)pCtl >> 8, *(u16 *)pCtl & 0xFF);
    SzDuel_GetUnitLoc(*(u16 *)pCtl >> 8, *(u16 *)pCtl & 0xFF);
    result1 = Ta_IsUnitControl(*(u16 *)pCtl >> 8, *(u16 *)pCtl & 0xFF);
    if (SzDuel_GetUnit(*(u16 *)pCtl >> 8, *(u16 *)pCtl & 0xFF) != 0 &&
        SzDuel_GetUnitStatus(*(u16 *)pCtl >> 8, *(u16 *)pCtl & 0xFF, 0) == 0) {
        u16 code = *(u16 *)pCtl;

        if (code != 0xFFFF) {
            if ((code & 0xFF) == 0) {
                if (((s32 *)pCtl)[2] == -1) {
                    if (TaLogic_IsAttackedNow(code >> 8, code & 0xFF, 0) == 1) {
                        if (SzDuel_InqHandPhase(*(u16 *)pCtl >> 8) == 1) {
                            ((u16 *)pCtl)[2] = 0x50A;
                        } else {
                            ((u16 *)pCtl)[2] = 0x5FF;
                        }
                    } else {
                        if (SzDuel_InqHandPhase(*(u16 *)pCtl >> 8) == 1) {
                            ((u16 *)pCtl)[2] = 0xA05;
                        } else {
                            ((u16 *)pCtl)[2] = 0x5FF;
                        }
                    }
                }
            } else {
                s32 type = SzDuel_GetUnitKind(code >> 8, code & 0xFF) >> 5;

                switch (type) {
                case 0:
                    if (TaUtil_IsExMonster(*(u16 *)pCtl >> 8, *(u16 *)pCtl & 0xFF) == 1 ||
                        check_0016D6A0(result0) == 1) {
                        TaLogic022_CommandEfcMonster(pCtl);
                    } else {
                        TaLogic022_CommandBtlUnit(AI_RECORD_VIEW((u16 *)pCtl,pCtl));
                    }
                    break;
                case 2:
                    TaLogic_CommandEncUnit(pCtl, 5, 0, (u8)TaLogic_Default_GetWarnHideLvl(result1));
                    break;
                case 1:
                case 3:
                case 4:
                    TaLogic022_CommandSpellUnit(AI_RECORD_VIEW((u16 *)pCtl,pCtl));
                    break;
                default:
                    ((u16 *)pCtl)[2] = 0x5FF;
                    break;
                }
            }
            return 1;
        }
    }
    return 0;
}

/* The next unit of side `nSide` to act: first one that can attack now, then the others by task. */
s32 TaLogic_Default_GetNextActiveUnit(DuelPlayer *pCtl, s32 nSide, s32 pInput) {
    s32 i;
    s32 pos;
    s32 ret;
    s32 idx;
    u16 list[22];

    for (i = 0; i < 22; i++) {
        list[i] = 0xFFFF;
    }
    TaLogic_GetUnitCtlLst(nSide, list, 0x1D, 1);
    ret = TaLogic_GetAtkUnitNow(nSide, list, pCtl);
    if (ret >= 0) {
        return ret;
    }
    for (i = 0; i < 22; i++) {
        list[i] = 0xFFFF;
    }
    TaLogic_GetUnitCtlLst(nSide, list, 0x1E, 1);
    AI_FOR_UNITS(i, 0, list) {
        if ((SzDuel_GetUnitKind(list[i] >> 8, list[i] & 0xFF) >> 5) == 3 &&
            TaLogic_IsUnitReadyMove(list[i]) == 1 && TaLogic_IsPickUp(list[i]) == 1) {
            return list[i];
        }
    }
    pos = nSide << 8;
    idx = TaLogic_GetActionUnitFromOwnerID(pCtl, pos);
    TaLogic_Default_CommandUnit(&pCtl->taskList[idx]);
    if (((pCtl->taskList[idx].mission >> 8) & 0xFF) == 10) {
        if (SzDuel_InqHandPhase(nSide) == 1 && TaLogic_Default_GetMinimumTask_Summon(pos, nSide, pInput) >= 0) {
            return pos | 0x10000;
        }
        if (TaLogic_IsUnitReadyMove(pos & 0xFFFF) == 1) {
            return pos;
        }
    } else if (SzDuel_GetUnitStatus(nSide, 0, 0) == 0) {
        if (TaLogic_IsUnitReadyMove(pos & 0xFFFF) == 1) {
            return pos;
        }
    } else if (SzDuel_InqHandPhase(nSide) == 1 && TaLogic_Default_GetMinimumTask_Summon(pos, nSide, pInput) >= 0) {
        return pos | 0x10000;
    }
    for (i = 0; i < 22; i++) {
        list[i] = 0xFFFF;
    }
    TaLogic_GetUnitCtlLst(nSide, list, 0x1F, 1);
    AI_FOR_UNITS(i, 0, list) {
        if (TaLogic_IsUnitReadyMove(list[i]) == 1 && TaLogic_IsPickUp(list[i]) == 1) {
            return list[i];
        }
    }
    for (i = 0; i < 22; i++) {
        list[i] = 0xFFFF;
    }
    TaLogic_GetUnitCtlLst(nSide, list, 0x1F, 1);
    AI_FOR_UNITS(i, 0, list) {
        if (SzDuel_GetUnitStatus(list[i] >> 8, list[i] & 0xFF, 0) == 0 && TaLogic_IsPickUp(list[i]) == 1) {
            return list[i];
        }
    }
    return -1;
}

/* Orders a fighting unit (task `pTask`): straight at its goal when the path is open, else the nearest enemy it can
   beat. */
void TaLogic022_CommandBtlUnit(UnitTask *pTask) {
    AI_PS2_DECL(extern s32 TaLogic022_CommandAtkUnit();)
    s32 temp_s1;
    u16 temp_v0;
    u16 temp_v0_2;
    u16 temp_v0_3;
    u16 temp_v0_4;
    u16 temp_v0_5;
    u16 temp_v1;

    temp_v0 = pTask->ownerId;
    if (SzDuel_GetUnit((s32) temp_v0 >> 8, temp_v0 & 0xFF) != 0) {
        temp_v0_2 = pTask->ownerId;
        temp_s1 = ((Ta_GetCurrentSide((s32) temp_v0_2 >> 8, temp_v0_2 & 0xFF) == 0) ? 1 : 0) << 8;
        temp_v1 = pTask->ownerId;
        SzDuel_GetUnitLoc((s32) temp_v1 >> 8, temp_v1 & 0xFF);
        SzDuel_GetUnitLoc(temp_s1 >> 8, temp_s1 & 0xFF);
        temp_v0_3 = pTask->ownerId;
        SzDuel_GetUnit((s32) temp_v0_3 >> 8, temp_v0_3 & 0xFF);
        temp_v0_4 = pTask->ownerId;
        if (SzDuel_GetUnitAP((s32) temp_v0_4 >> 8, temp_v0_4 & 0xFF, 0) >= 0x9C4) {
            TaLogic022_CommandAtkUnit(pTask);
            return;
        }
        temp_v0_5 = pTask->ownerId;
        if (TaLogic022_IsEmptyCntrGuard((s32) temp_v0_5 >> 8, temp_v0_5 & 0xFF, 1) == 1) {
            TaLogic022_CommandLineUnit(AI_TASK_ID(pTask), 1);
            return;
        }
        AI_ONE_INPUT(TaLogic022_CommandAtkUnit, pTask, 1);
    }
}

typedef struct {
    u16 card;
    u8 flag;
    u8 pad3;
} Slot_0016DDA0;

typedef struct {
    u16 low;
    u16 high;
} DataHalves_0016DDA0;

typedef struct {
    u16 unitId; /* (side << 8) | unit */
    u8 pad2[2];
    u16 state;
    u8 pad6[2];
    union {
        u32 word;
        DataHalves_0016DDA0 halves;
    } data;
} Entry_0016DDA0;

/* Orders an attacking unit (task `pTask`). */
void TaLogic022_CommandAtkUnit(void *pTask) {
    AI_PS2_DECL(extern s32 TaLogic_IsRootOpen();)
    extern void TaLogic_InitIgnoreLst();
    AI_PS2_DECL(extern s32 TaLogic022_GetNearUnit();)
    Entry_0016DDA0 *entry = pTask;
    s32 pos;
    s32 other;
    s32 side;
    s32 player;
    s32 otherPos;
    s32 i;
    u8 work[0x70];
    Slot_0016DDA0 list[22];
    s16 countA;
    s16 countB;

    if (SzDuel_GetUnit(entry->unitId >> 8, entry->unitId & 0xFF) != 0) {
        side = Ta_GetCurrentSide(entry->unitId >> 8, entry->unitId & 0xFF);
        other = (side == 0 ? 1 : 0) << 8;
        pos = SzDuel_GetUnitLoc(entry->unitId >> 8, entry->unitId & 0xFF);
        otherPos = SzDuel_GetUnitLoc(other >> 8, other & 0xFF);
        player = SzDuel_GetUnit(entry->unitId >> 8, entry->unitId & 0xFF);
        for (i = 0; i < 22; i++) {
            list[i].card = 0xFFFF;
            list[i].flag = 0xFF;
        }
        ai_init_ignore(work);
        if (TaLogic_IsRootOpen(entry->unitId >> 8, entry->unitId & 0xFF, pos & 0xFF, pos >> 8,
                          other >> 8, other & 0xFF, otherPos & 0xFF, otherPos >> 8, 5) > 0) {
            entry->state = 0x2FF;
            entry->data.word = (other << 16) | entry->data.halves.low;
            return;
        }
        countB = 0;
        countA = 0;
        i = 1;
        while (1) {
            switch (TaLogic022_GetNearUnit(AI_WORD(entry), 0, player, pos & 0xFF, pos >> 8,
                                  side == 0 ? 1 : 0,
                                  (u8)i, TaLogic_Default_GetWarnHideLvl(side), AI_WORD(list), 0,
                                  AI_WORD(&countA), AI_WORD(&countB), 5, AI_WORD(work))) {
            case 3:
                entry->state = 0x6FF;
                entry->data.word = (pos << 16) | entry->data.halves.low;
                return;
            case 2:
                entry->state = 0x3FF;
                entry->data.word = (pos << 16) | entry->data.halves.low;
                return;
            case 1:
                return;
            case 0:
                entry->state = 0x3FF;
                entry->data.word = (pos << 16) | entry->data.halves.low;
                return;
            default:
                break;
            }
            i++;
            if (i > 5) {
                break;
            }
        }
        entry->state = 0x6FF;
        entry->data.word = (otherPos << 16) | entry->data.halves.low;
    }
}

/* The centre square guard unit (nSide, nID) should hold (`nMode` 1 scans 3 squares, else 4). */
s32 TaLogic022_IsEmptyCntrGuard(s32 nSide, s32 nID, s32 nMode) {
    s32 controllingSide;
    s32 unitId;
    s32 var_s3;
    s32 var_s4;
    s32 packed;

    if ((nMode & 0xFF) == 1) {
        var_s4 = 3;
    } else {
        var_s4 = 4;
    }
    packed = (nSide << 8) | nID;
    var_s3 = 1;
    for (;;) {
        unitId = SzDuel_GetMapUnitID(var_s3, var_s4);
        if (unitId != 0) {
            if (unitId == packed) {
                return 1;
            }
            controllingSide = Ta_IsUnitControl(unitId >> 8, unitId & 0xFF);
            if (controllingSide == Ta_IsUnitControl(nSide, nID)) {
                return 0;
            }
        }
        var_s3++;
        if (var_s3 > 5) {
            break;
        }
    }
    return 1;
}

typedef struct {
    u16 position;
    u8 flag;
    u8 pad;
} Slot_0016E0E0;

/* Orders a unit (task `pTask`) to hold its line of the board. */
void TaLogic022_CommandLineUnit(u16 *pTask, s32 nMode) {
    u8 work[112];
    Slot_0016E0E0 slots[22];
    s16 b;
    s16 a;
    s32 i;
    s32 target;
    s32 player;
    s32 enemy;
    s32 position;
    s32 enemyPos;
    s32 owner;
    u16 *record = pTask;
    AI_PS2_DECL(extern s32 TaLogic_IsRootOpen();)
    AI_PS2_DECL(extern s32 TaLogic022_GetNearUnit();)
    extern void TaLogic_InitIgnoreLst();

    if ((nMode & 0xFF) == 1) {
        target = 3;
    } else {
        target = 4;
    }
    SzDuel_GetUnitLoc((s32) record[0] >> 8, record[0] & 0xFF);
    if (SzDuel_GetUnit((s32) record[0] >> 8, record[0] & 0xFF) != 0) {
        player = Ta_GetCurrentSide((s32) record[0] >> 8, record[0] & 0xFF);
        enemy = (player == 0 ? 1 : 0) << 8;
        position = SzDuel_GetUnitLoc((s32) record[0] >> 8, record[0] & 0xFF);
        enemyPos = SzDuel_GetUnitLoc(enemy >> 8, enemy & 0xFF);
        owner = SzDuel_GetUnit((s32) record[0] >> 8, record[0] & 0xFF);
        ai_init_ignore(work);
        for (i = 0; i < 22; i++) {
            slots[i].position = 0xFFFF;
            slots[i].flag = 0xFF;
        }
        if (TaLogic_IsRootOpen((s32) record[0] >> 8, record[0] & 0xFF, position & 0xFF, position >> 8,
                          enemy >> 8, enemy & 0xFF, enemyPos & 0xFF, enemyPos >> 8, 2) > 0) {
            record[2] = 0x2FF;
            *(u32 *) (record + 4) = (enemy << 16) | record[4];
            return;
        }
        a = 0;
        b = 0;
        i = 1;
        while (1) {
            switch (TaLogic022_GetNearUnit(AI_WORD(record), 0, owner, position & 0xFF, position >> 8,
                                  Ta_GetCurrentSide((s32) record[0] >> 8, record[0] & 0xFF) == 0 ? 1 : 0, (u8) i,
                                  TaLogic_Default_GetWarnHideLvl(player), AI_WORD(slots), 0, AI_WORD(&b), AI_WORD(&a), 2, AI_WORD(work))) {
            case 3:
                record[2] = 0x6FF;
                *(u32 *) (record + 4) = (position << 16) | record[4];
                return;
            case 2:
                record[2] = 0x3FF;
                *(u32 *) (record + 4) = (position << 16) | record[4];
                return;
            case 1:
                return;
            case 0:
                record[2] = 0x3FF;
                *(u32 *) (record + 4) = (position << 16) | record[4];
                return;
            }
            i++;
            if (i > 2) {
                break;
            }
        }
        if ((position >> 8) == target) {
            switch ((u8) (record[2] >> 8)) {
            case 16:
                if ((position & 0xFF) > 1) {
                    *(u32 *) (record + 4) = ((position >> 8) << 24) | record[4];
                } else {
                    record[2] = 0xFFF;
                    *(u32 *) (record + 4) = ((((position >> 8) << 8) | 5) << 16) | record[4];
                }
                break;
            case 15:
                if ((position & 0xFF) < 5) {
                    *(u32 *) (record + 4) = ((((position >> 8) << 8) | 5) << 16) | record[4];
                } else {
                    record[2] = 0x10FF;
                    *(u32 *) (record + 4) = ((((position >> 8) << 8) | 1) << 16) | record[4];
                }
                break;
            default:
                if (func_0019A5C8() % 2 == 0) {
                    record[2] = 0x10FF;
                    *(u32 *) (record + 4) = ((((position >> 8) << 8) | 1) << 16) | record[4];
                } else {
                    record[2] = 0xFFF;
                    *(u32 *) (record + 4) = ((((position >> 8) << 8) | 5) << 16) | record[4];
                }
                break;
            }
            return;
        }
        record[2] = 0x6FF;
        *(u32 *) (record + 4) = record[4] | (((target << 8) | (position & 0xFF)) << 16);
    }
}

/* TaLogic_GetNearUnit with this duelist's view and strength settings. */
s32 TaLogic022_GetNearUnit(s32 pTask, s32 pTree, s32 pVarInfo, s32 nX, s32 nZ, s32 eSide, s32 bDist, s32 WarnLvl, s32 nUnitLst, u16 wUnitNum, s32 wSize, s32 wNodeCount, u8 bChase, s32 wIgnoreLst) {
    return TaLogic_GetNearUnit(pTask, pTree, pVarInfo, nX, nZ, eSide, bDist, WarnLvl,
                  nUnitLst, wUnitNum, wSize, wNodeCount, bChase,
                  0, 2500, wIgnoreLst);
}

typedef struct Candidate_0016E510 {
    u16 card;
    u8 index;
    u8 flags;
} Candidate_0016E510;

/* Whether side `player`'s leader is Exodia's head (0x3A) and its deck holds all four limbs. */
static inline s32 ready_0016E510(s32 player) {
    extern s32 SzDuel_GetUnitCardNo();

    if (SzDuel_GetUnitCardNo(player, 0) == 0x3A &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x36) >= 0 &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x37) >= 0 &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x38) >= 0 &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x39) >= 0) {
        return 1;
    }
    return 0;
}

/* Orders an effect monster (task `pTask`): where its effect does most. */
void TaLogic022_CommandEfcMonster(UnitTask *pTask) {
    u8 work[112];
    Candidate_0016E510 list[22];
    s16 first;
    s16 second;
    u16 length;
    s32 player;
    s32 position;
    s32 distance;
    s32 count;
    s32 type;
    s32 x;
    s32 y;
    s32 x55;
    s32 y55;
    s32 retry_y;
    s32 retry_x;
    s32 nearest_y;
    s32 nearest_x;
    s32 mask;
    s32 mask55;
    s32 nearest_mask;
    s32 i;
    s32 i55;
    s32 nearest_i;
    s32 attempt;
    s32 unitInfo;
    s32 cursor;
    u32 *effect;
    u32 *action;
    s32 ready;
    s32 nearest;
    s32 maxy;
    s32 miny;
    s32 maxx;
    s32 minx;
    s32 other;
    s32 result;
    s32 result55;
    s32 nearest_card;
    s32 nearest_position;
    s32 nearest_delta;
    s32 n;
    Candidate_0016E510 *p;
    extern s32 SzDuel_GetUnitCardNo();
    extern s32 TaLogic_Default_GetSommonPiecePreference();
    extern s32 SzDuel_GetUnitCurseRest();
    AI_PS2_DECL(extern s32 SzDuel_GetGraveCount();)
    AI_PS2_DECL(extern s32 SzData_GetRank();)
    extern s32 TaLogic_GetNearUnitL2();
    AI_PS2_DECL(extern s32 TaLogic_GetNearUnitL3();)
    extern void TaLogic_InitIgnoreLst();

    count = 0;
    player = Ta_IsUnitControl(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    type = SzDuel_GetUnitCardNo(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    position = SzDuel_GetUnitLoc(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    if ((unitInfo = SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF)) != 0) {
        p = list;
        length = 0;
        second = 0;
        first = 0;
        cursor = 0;
        n = 0;
        do {
            n++;
            p->card = 0xFFFF;
            p->index = 0xFF;
            p++;
        } while (n < 22);
        ai_init_ignore(work);
        if (((u32)(type - 0x36) < 4 ? 1 : 0) == 1) {
            ready = ready_0016E510(player);
            i = 0;
            if (ready == 1) {
                do {
                    if (position == TaLogic_Default_GetSommonPiecePreference(player, i)) {
                        pTask->mission = 0x6FF;
                        *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                    }
                    i++;
                } while (i < 9);
                pTask->mission = 0x6FF;
                *(u32 *)&pTask->goal.wGoal[0] = pTask->goal.wGoal[0] | (SzDuel_GetUnitLoc(player, 0) << 16);
                return;
            }
        }
        effect = Ta_GetUnitEffect(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 2);
        if (effect != NULL) {
            switch (effect[0] >> 8) {
            case 0xC:
            case 0x34:
            case 0xD:
            case 0xE:
            case 0x22:
            case 0x3B:
            case 0x56:
            case 0x43:
            case 0xF:
                pTask->mission = 0x3FF;
                *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                return;
            case 0xB:
            case 0x4E:
            case 0x12:
            case 0x4D:
            case 0x6:
                if ((u32)SearchUnitByRange(0, 0, player, 1, effect[0] & 0x3F, 14) > 1U) {
                    pTask->mission = 0x3FF;
                    *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                    return;
                }
                break;
            case 0x13:
            case 0x17:
                if (((effect[0] >> 6) & 1) && SearchUnitByRange(0, 0, player, 1, effect[0] & 0x3F, 14) != 0) {
                    if (SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF) != 0) {
                        other = (Ta_GetCurrentSide(pTask->ownerId >> 8, pTask->ownerId & 0xFF) == 0 ? 1 : 0) << 8;
                        SzDuel_GetUnitLoc(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
                        SzDuel_GetUnitLoc(other >> 8, other & 0xFF);
                        SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
                        if (SzDuel_GetUnitAP(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 0) >= 2500) {
                            TaLogic022_CommandAtkUnit(pTask);
                        } else if (TaLogic022_IsEmptyCntrGuard(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 1) == 1) {
                            TaLogic022_CommandLineUnit(AI_TASK_ID(pTask), 1);
                        } else {
                            TaLogic022_CommandAtkUnit(pTask);
                        }
                    }
                    return;
                }
                if ((u32)TaLogic_RemoveHideUnit(SearchUnitByRange(0, 0, player, 2, effect[0] & 0x3F, 14)) > 2U) {
                    pTask->mission = 0x3FF;
                    *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                    return;
                }
                break;
            case 0x47:
                mask = SearchUnitByRange(0, 0, player, 2, 0x34, 14);
                i = 0;
                if (0 < Ta_GetUnitNumFrom22bitFlagList(mask)) {
                    do {
                        result = Ta_GetUnitOwnerIDFromLstCount(mask, i);
                        y = result >> 8;
                        x = result & 0xFF;
                        if (SzDuel_GetUnitCurseRest(y, x) > 0 && SzDuel_GetUnitCurseRest(y, x) != 0xFF) {
                            pTask->mission = 0x3FF;
                            *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                            return;
                        }
                        i++;
                    } while (i < Ta_GetUnitNumFrom22bitFlagList(mask));
                }
                break;
            case 0x53:
                i = 0;
                if (0 < SzDuel_GetGraveCount(player)) {
                    do {
                        if ((TaHand_GetCardKind(SzDuel_InqGrave(player, i)) >> 5) == 0) {
                            count++;
                        }
                        i++;
                    } while (i < SzDuel_GetGraveCount(player));
                }
                i = 0;
                while (i < SzDuel_GetGraveCount((player == 0 ? 1 : 0))) {
                    if ((TaHand_GetCardKind(SzDuel_InqGrave((player == 0 ? 1 : 0), i)) >> 5) == 0) {
                        count++;
                    }
                    i++;
                }
                if (count > 5) {
                    pTask->mission = 0x3FF;
                    *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                    return;
                }
                break;
            case 0x54:
                result = Ta_GetUnitOwnerIDFromLstCount(SearchUnitByRange(0, 0, player, 3, 0x21, 14), 0);
                if (player == Ta_IsUnitControl(result >> 8, result & 0xFF) && result != pTask->ownerId) {
                    pTask->mission = 0x3FF;
                    *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                    return;
                }
                break;
            case 0x55:
                mask55 = SearchUnitByRange(0, 0, player, 1, 0x34, 14);
                i55 = 0;
                if (0 < Ta_GetUnitNumFrom22bitFlagList(mask55)) {
                    do {
                        result55 = Ta_GetUnitOwnerIDFromLstCount(mask55, i55);
                        y55 = result55 >> 8;
                        x55 = result55 & 0xFF;
                        if (SzDuel_GetUnitCurseRest(y55, x55) > 0 && SzDuel_GetUnitCurseRest(y55, x55) != 0xFF) {
                            pTask->mission = 0x3FF;
                            *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                            return;
                        }
                        i55++;
                    } while (i55 < Ta_GetUnitNumFrom22bitFlagList(mask55));
                }
                break;
            case 0x58:
                if ((s32)SzData_GetRank((player == 0 ? 1 : 0), SzDuel_GetUnitCardNo((player == 0 ? 1 : 0), 0)) >= 6) {
                    pTask->mission = 0x3FF;
                    *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                    return;
                }
                break;
            }
        }
        action = Ta_GetUnitEffect(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 3);
        if (SzDuel_GetUnitStatus(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 4) == 0 && action != NULL) {
            switch (action[0] >> 8) {
            case 0x17:
                if ((action[0] & 0x3F) == 0x1A && TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    pTask->mission = 0xBFF;
                    return;
                }
                break;
            case 0x14:
                pTask->mission = 0xCFF;
                return;
            case 0x4:
                if ((action[0] & 0x3F) == 0x1A && TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    pTask->mission = 0xBFF;
                    if ((action[1] >> 16) != 2) {
                        return;
                    }
                    result = (u16)SzDuel_GetUnitKind((u32)(u16)(*(u32 *)&pTask->goal.wGoal[0] >> 16) >> 8, (*(u32 *)&pTask->goal.wGoal[0] >> 16) & 0xFF);
                    if ((result >> 5) == 0 && (result & 0x1F) == 2) {
                        return;
                    }
                }
                break;
            case 0x16:
                if (TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    pTask->mission = 0xBFF;
                    return;
                }
                break;
            case 0x24:
                if (((action[0] & 0x3F) == 0x1A || (action[0] & 0x3F) == 0x1B) && TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    pTask->mission = 0xBFF;
                    return;
                }
                break;
            case 0x1F:
                if (Ta_SearchUncTypeNaturalEffectUserNum(0x39) <= 0 && (action[0] & 0x3F) == 0x1A && TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    pTask->mission = 0xBFF;
                    if ((action[1] >> 16) != 14) {
                        return;
                    }
                    result = (u16)SzDuel_GetUnitKind((u32)(u16)(*(u32 *)&pTask->goal.wGoal[0] >> 16) >> 8, (*(u32 *)&pTask->goal.wGoal[0] >> 16) & 0xFF);
                    if ((result >> 5) == 0 && (result & 0x1F) == 14) {
                        return;
                    }
                }
                break;
            case 0x25:
                attempt = 1;
                retry_y = position >> 8;
                retry_x = position & 0xFF;
                while (1) {
                    cursor = TaLogic_GetNearUnitL2(cursor, unitInfo, retry_x, retry_y, (player == 0 ? 1 : 0), (u8)attempt, 0, TaLogic_Default_GetWarnHideLvl(player), AI_WORD(list), AI_WORD(&length), AI_WORD(&first), AI_WORD(&second), AI_WORD(work));
                    result = TaLogic_GetNearUnitL3(AI_PTR(unitInfo), retry_x, retry_y, list, 5, 0x34, 0, 2, 0, TaLogic_Default_GetWarnHideLvl(player), length);
                    if (result >= 0) {
                        pTask->mission = 0x2FF;
                        *(u32 *)&pTask->goal.wGoal[0] = (result << 16) | pTask->goal.wGoal[0];
                        return;
                    }
                    attempt++;
                    if (attempt <= 5) {
                        continue;
                    }
                    break;
                }
                break;
            case 0x3C:
                nearest_mask = SearchUnitByRange(0, 0, player, 3, 0x26D, 14);
                distance = 7;
                nearest = -1;
                if (nearest_mask != 0) {
                    nearest_i = 0;
                    if (0 < Ta_GetUnitNumFrom22bitFlagList(nearest_mask)) {
                        nearest_y = position >> 8;
                        nearest_x = position & 0xFF;
                        do {
                            nearest_card = Ta_GetUnitOwnerIDFromLstCount(nearest_mask, nearest_i);
                            nearest_position = SzDuel_GetUnitLoc(nearest_card >> 8, nearest_card & 0xFF);
                            miny = nearest_y < (nearest_position >> 8) ? nearest_y : (nearest_position >> 8);
                            maxy = Max(nearest_position >> 8, nearest_y);
                            minx = nearest_x < (nearest_position & 0xFF) ? nearest_x : (nearest_position & 0xFF);
                            maxx = Max(nearest_position & 0xFF, nearest_x);
                            nearest_delta = (maxx - minx) + (maxy - miny);
                            if (nearest_delta < distance) {
                                distance = nearest_delta;
                                nearest = nearest_card;
                            }
                            nearest_i++;
                        } while (nearest_i < Ta_GetUnitNumFrom22bitFlagList(nearest_mask));
                    }
                    if (nearest >= 0) {
                        pTask->mission = 0xBFF;
                        *(u32 *)&pTask->goal.wGoal[0] = (nearest << 16) | pTask->goal.wGoal[0];
                        return;
                    }
                }
                break;
            case 0xC:
                pTask->mission = 0x3FF;
                *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                return;
            case 0x46:
                if (TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    pTask->mission = 0xBFF;
                }
                return;
            case 0x51:
                if (TaLogic_CommandGunnerUnit(pTask, 0) == 1) {
                    return;
                }
                break;
            }
        }
        action = Ta_GetUnitEffect(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 1);
        if (action != NULL) {
            switch (action[0] >> 8) {
            case 0x42:
                if (((action[0] >> 6) & 3) == 1) {
                    pTask->mission = 0x6FF;
                    *(u32 *)&pTask->goal.wGoal[0] = (position << 16) | pTask->goal.wGoal[0];
                }
                break;
            }
        }
        if (SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF) != 0) {
            other = (Ta_GetCurrentSide(pTask->ownerId >> 8, pTask->ownerId & 0xFF) == 0 ? 1 : 0) << 8;
            SzDuel_GetUnitLoc(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
            SzDuel_GetUnitLoc(other >> 8, other & 0xFF);
            SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
            if (SzDuel_GetUnitAP(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 0) >= 2500) {
                TaLogic022_CommandAtkUnit(pTask);
            } else if (TaLogic022_IsEmptyCntrGuard(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 1) == 1) {
                TaLogic022_CommandLineUnit(AI_TASK_ID(pTask), 1);
            } else {
                TaLogic022_CommandAtkUnit(pTask);
            }
        }
    }
}

/* Orders a face-down magic card (task `pTask`): whether and where to open it. */
void TaLogic022_CommandSpellUnit(UnitTask *pTask) {
    extern s32 SzDuel_GetUnitCardNo();
    extern s32 SzView_SetCamera();
    s32 id;
    s32 value;
    s32 *effect;
    s32 position;
    s32 result;
    u32 action;

    SzDuel_GetUnitKind(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    id = SzDuel_GetUnitCardNo(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    value = Ta_IsUnitControl(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    effect = Ta_GetUnitEffect(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 0);
    position = SzDuel_GetUnitLoc(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
    action = *(u32 *)effect;
    switch (action >> 8) {
    case 0x14:
        pTask->mission = 0xCFF;
        return;
    case 4:
        result = TaLogicCom_Default_GetUseXYRangeSpell(value, effect);
        if (result >= 0) {
            pTask->mission = 0x6FF;
            if (!(effect[0] & 0x3F)) {
                *(u32 *)&pTask->goal.wGoal[0] = pTask->goal.wGoal[0] | ((((position >> 8) << 8) | (result & 0xFF)) << 16);
            } else {
                *(u32 *)&pTask->goal.wGoal[0] = (result << 16) | pTask->goal.wGoal[0];
            }
            return;
        }
        break;
    case 2:
        result = TaLogic_GetLandChange(SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF),
            position & 0xFF, position >> 8, *((u8 *)effect + 4), 8, 2);
        if (result >= 0) {
            pTask->mission = 0x6FF;
            *(u32 *)&pTask->goal.wGoal[0] = (result << 16) | pTask->goal.wGoal[0];
            return;
        }
        break;
    case 0x25:
        if ((action & 0x3F) == 0x21) {
            if (SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF) != 0) {
                id = ((Ta_GetCurrentSide(pTask->ownerId >> 8, pTask->ownerId & 0xFF) == 0) ? 1 : 0) << 8;
                SzDuel_GetUnitLoc(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
                SzDuel_GetUnitLoc(id >> 8, id & 0xFF);
                SzDuel_GetUnit(pTask->ownerId >> 8, pTask->ownerId & 0xFF);
                if (SzDuel_GetUnitAP(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 0) >= 0x9C4) {
                    TaLogic022_CommandAtkUnit(pTask);
                } else {
                    if (TaLogic022_IsEmptyCntrGuard(pTask->ownerId >> 8, pTask->ownerId & 0xFF, 1) == 1) {
                        TaLogic022_CommandLineUnit(AI_TASK_ID(pTask), 1);
                    } else {
                        TaLogic022_CommandAtkUnit(pTask);
                    }
                }
            }
            return;
        }
        break;
    case 0x1F:
        if (id == 0x2DC) {
            pTask->mission = 0xDFF;
            return;
        }
        break;
    default:
        break;
    }
    pTask->mission = 0x5FF;
}

typedef struct {
    s16 id;
    u8 unk2;
    u8 pad3;
    s16 unk4;
    u8 pad6[6];
    s32 unkC;
} Ctx_0016F4D0;

typedef struct {
    u8 pad0[0x3C];
    u16 unk3C;
    u8 pad3E[0x22];
} Work_0016F4D0;

s32 TaLogic_GetNearCard2(void *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6, s32 arg7, s32 arg8,
                  s32 arg9);

/* The summon task for side `nSide`: which hand cards to play and where, into `pInput`; -1 when it plays none. */
s32 TaLogic_Default_GetMinimumTask_Summon(s32 wUnit, s32 nSide, s32 pInput) {
    s32 ret;
    s32 kind;
    Ctx_0016F4D0 *ctx = (Ctx_0016F4D0 *)pInput;
    Work_0016F4D0 work;
    s32 res;
    extern s32 TaLogic_GetUnitNum();

    ctx->id = wUnit;
    if (SzDuel_InqHandPhase(nSide) == 0) {
        return -1;
    }
    if (TaLogic_GetUnitNum(nSide, 0) == 5 && TaLogic_GetUnitNum(nSide, 1) == 5) {
        return -1;
    }
    kind = TaLogic022_IsHandPlay(nSide, &work);
    if (kind < 0) {
        return -1;
    }
    ctx->unk2 = 10;
    ctx->unkC = 2;
    wUnit = SzDuel_GetUnitLoc(wUnit >> 8, wUnit & 0xFF);
    if (kind == 0) {
        if (TaLogic022_SetComboQue(nSide, (u8 *)ctx, &work) >= 0) {
            ret = TaLogic_GetNearCard2(&work, wUnit & 0xFF, wUnit >> 8, nSide == 0 ? 1 : 0, 3, 0x1F, 2, 2, 0, TaLogic_Default_GetWarnHideLvl(nSide));
            if (ret < 0) {
                if (SzDuel_GetUnitMonsterCount(nSide) < 5) {
                    res = TaLogic022_GetSummonPiece(nSide, (u8)kind, &work, ret);
                    if (res < 0) {
                        return -1;
                    }
                    ctx->unk4 = res;
                    return 1;
                }
            } else {
                res = TaLogic022_GetSummonPiece(nSide, (u8)kind, &work, ret);
                if (res < 0) {
                    return -1;
                }
                ctx->unk4 = res;
                return 1;
            }
        }
    } else {
        ret = TaLogic_GetNearCard2(&work, wUnit & 0xFF, wUnit >> 8, nSide == 0 ? 1 : 0, 3, 0x1F, 2, 2, 0, TaLogic_Default_GetWarnHideLvl(nSide));
    }
    if (kind == 2) {
        TaLogic022_SetSpecialComboQue(nSide, ctx, &work);
        res = TaLogic022_GetSummonPiece(nSide, (u8)kind, &work, ret);
        if (res < 0) {
            return -1;
        }
        ctx->unk4 = res;
        return 1;
    }
    if (TaLogic022_GetSpellPlay(nSide, (u8 *)ctx, &work, work.unk3C) < 0) {
        return -1;
    }
    res = TaLogic022_GetSummonPiece(nSide, (u8)kind, &work, ret);
    if (res < 0) {
        return -1;
    }
    ctx->unk4 = res;
    return 1;
}

/* Whether every unit of flag list `mask` is weaker than `threshold`. */
static inline s32 check_0016F760(s32 mask, u32 threshold) {
    s32 high;
    s32 low;
    s32 j;
    s32 packed;
    s32 target;

    for (j = 0; j < Ta_GetUnitNumFrom22bitFlagList(mask); j++) {
            packed = Ta_GetUnitOwnerIDFromLstCount(mask, j);
            high = packed >> 8;
            low = packed & 0xFF;
            target = SzDuel_GetUnitLoc(high, low);
            if ((u32)TaUtil_GetUnitAP(high, low, target & 0xFF, target >> 8) >= threshold) {
                return 0;
            }
    }
    return 1;
}

/* Whether side `nSide` should play from its hand this turn (and what, into `pInput`). */
s32 TaLogic022_IsHandPlay(s32 nSide, void *pInput) {
    extern s32 TaLogic_GetUnitNum();
    extern u32 TaHand_GetCardAPDP();
    extern s32 SzDuel_GetUnitCurseRest();
    s32 cards[8];
    u8 scratch[32];
    s32 criteria[4];
    u8 mode0;
    u8 mode1;
    s32 outer;
    s32 *p;
    s32 *q;
    s32 scan;
    s32 i;
    s32 *last;
    s32 last_index;
    s32 ret;

    mode0 = TaLogic_GetUnitNum(nSide, 0);
    mode1 = TaLogic_GetUnitNum(nSide, 1);
    if (pInput == NULL) {
        return -1;
    }
    TaHand_GetNextHand(nSide, cards);
    if (mode0 == 5) {
        if (TaLogic022_GetSpellPlay(nSide, scratch, pInput, 999) >= 0) {
            ret = 1;
        } else {
            ret = -1;
        }
        return ret;
    }
    if (mode1 == 5) {
        s32 index;
        s32 *card;

        index = 0;
        if (index < TaHand_GetNextHandNum(nSide)) {
            card = cards;
            do {
                if ((TaHand_GetCardKind(*card) >> 5) == 0 &&
                    TaHand_CanAffordSummonCost(nSide, *card) == 1) {
                    SzDuel_InitCardInfo(pInput, cards[index]);
                    return 0;
                }
                card++;
                index++;
            } while (index < TaHand_GetNextHandNum(nSide));
        }
        return -1;
    }

    outer = 0;
    if (outer < TaHand_GetNextHandNum(nSide)) {
        p = cards;
        do {
            if ((TaHand_GetCardKind(*p) >> 5) == 5) {
                s32 *record;
                u32 threshold;
                s32 mask;
                s32 ok;

                record = TaHand_GetCardEffect(*p, 0);
                Ta_GetCeremSacrifice(criteria, record[1]);
                threshold = TaHand_GetCardAPDP(record[1]) >> 16;
                if ((mask = Ta_GetSacrificeUnit(criteria, nSide)) < 0) {
                    ok = 0;
                } else {
                    ok = check_0016F760(mask, threshold);
                }
                if (ok == 1 &&
                    TaLogic022_GetSpecCardPlay(nSide, scratch, pInput, (u16)*p) >= 0) {
                    return 2;
                }
            }
            p++;
            outer++;
        } while (outer < TaHand_GetNextHandNum(nSide));
    }

    scan = 0;
    if (scan < TaHand_GetNextHandNum(nSide)) {
        q = cards;
        do {
            if (*q == 700 || *q == 702) {
                if (TaLogicCom_Default_GetUseXYRangeSpell(nSide, TaHand_GetCardEffect(*q, 0)) >= 0 &&
                    TaLogic022_GetSpecCardPlay(nSide, scratch, pInput, (u16)*q) >= 0) {
                    return 2;
                }
            }
            q++;
            scan++;
        } while (scan < TaHand_GetNextHandNum(nSide));
    }

    i = 0;
    do {
        if (SzDuel_GetUnitCurseRest(nSide, i) != 0 &&
            TaLogic022_GetSpecCardPlay(nSide, scratch, pInput, 796) >= 0) {
            return 2;
        }
        i++;
    } while (i < 11);

    i = 0;
    do {
        if (SzDuel_GetUnitCurseRest(nSide, i) != 0 &&
            TaLogic022_GetSpecCardPlay(nSide, scratch, pInput, 795) >= 0) {
            return 2;
        }
        i++;
    } while (i < 11);

    last_index = 0;
    if (last_index < TaHand_GetNextHandNum(nSide)) {
        last = cards;
        do {
            if ((TaHand_GetCardKind(*last) >> 5) == 0 &&
                TaHand_CanAffordSummonCost(nSide, *last) == 1) {
                SzDuel_InitCardInfo(pInput, cards[last_index]);
                return 0;
            }
            last++;
            last_index++;
        } while (last_index < TaHand_GetNextHandNum(nSide));
    }
    ret = TaLogic022_GetSpellPlay(nSide, scratch, pInput, 999);
    if (ret >= 0) {
        return ret;
    }
    return -1;
}

/* Whether side `nSide` holds card `nCardNo` and can summon it (its slot into `bCombo`, the card into `pCardInfo`);
   returns its kind group or -1. */
s32 TaLogic022_GetSpecCardPlay(s32 nSide, void *bCombo, void *pCardInfo, s32 nCardNo) {
    s32 entries[8];
    s32 i;

    TaHand_GetNextHand(nSide, entries);
    for (i = 0; i < TaHand_GetNextHandNum(nSide); i++) {
        if (((nCardNo & 0xFFFF) == entries[i]) && (TaHand_CanAffordSummonCost(nSide, entries[i]) == 1)) {
            *((s8 *)bCombo + 6) = i;
            SzDuel_InitCardInfo(pCardInfo, entries[i]);
            return TaHand_GetCardKind(entries[i]) >> 5;
        }
    }
    return -1;
}

/* Whether side `nSide` plays a magic or ritual card from its hand now (its slot into `bCombo`, the card into
   `pCardInfo`). */
s32 TaLogic022_GetSpellPlay(s32 nSide, u8 *bCombo, void *pCardInfo, s32 nMode) {
#ifdef DOTR_DREAMCAST
    return dotr_ai_spell_play(nSide, bCombo, pCardInfo, nMode);
#else
    s32 buf[8];
    s32 i;

    TaHand_GetNextHand(nSide, buf);
    if (pCardInfo == NULL) {
        return -1;
    }
    for (i = 0; i < 5; i++) {
        bCombo[i + 6] = 0xFF;
    }
    for (i = 0; i < TaHand_GetNextHandNum(nSide); i++) {
        if (nMode == buf[i] && nMode != 999) {
            bCombo[6] = i;
            SzDuel_InitCardInfo(pCardInfo, buf[i]);
            return 1;
        }
    }
    for (i = 0; i < TaHand_GetNextHandNum(nSide); i++) {
        if ((TaHand_GetCardKind(buf[i]) >> 5) != 0 && (TaHand_GetCardKind(buf[i]) >> 5) != 2) {
            bCombo[6] = i;
            SzDuel_InitCardInfo(pCardInfo, buf[i]);
            return 1;
        }
    }
    for (i = 0; i < TaHand_GetNextHandNum(nSide); i++) {
        if ((TaHand_GetCardKind(buf[i]) >> 5) != 0) {
            bCombo[6] = i;
            SzDuel_InitCardInfo(pCardInfo, buf[i]);
            return 1;
        }
    }
    return -1;
#endif
}

typedef struct Info_0016FEF0 {
    u8 pad00[8];
    u16 x;
    s16 y;
} Info_0016FEF0;

typedef struct Sprite_0016FEF0 {
    Info_0016FEF0 *info;
    u8 pad04[0x34];
    s16 x;
    s16 y;
} Sprite_0016FEF0;

/* Fills hand combination `bCombo` for side `nSide`: the best fusion or equip chain, its card into `pCardInfo`. */
s32 TaLogic022_SetComboQue(s32 nSide, u8 *bCombo, void *pCardInfo) {
    u16 *nodes[8];
    s32 entries[7];
    s16 a;
    s16 b;
    s32 i;
    s32 card;
    s32 value;
    s32 best;

    if (pCardInfo == NULL) {
        return -1;
    } else {
        s32 top;
        s32 *entry;
        u16 **node;

        TaHand_GetNextHand(nSide, entries);
        best = -1;
        top = -1;
        i = 0;
        if (i < TaHand_GetNextHandNum(nSide)) {
            entry = entries;
            node = nodes;
            do {
                b = 0;
                a = 0;
                card = *entry;
                *node = NULL;
                if ((TaHand_GetCardKind(card) >> 5) == 0) {
                    *node = TaLogic_GetFusionTree(nSide, (struct TreeTag *)*node, i & 0xFF, card & 0xFFFF, 0, (u16 *)&a, (u16 *)&b);
                    *node = TaLogic_GetFusionRes(*node);
                    value = TaLogic_GetEnchantQue(nSide, *node, 0, 0);
                    if (TaHand_CanAffordSummonCost(nSide, card) == 1) {
                        if (best < value) {
                            TaLogic_Default_ConvEmptyCombo(nSide, *node, entries);
                            TaLogic_CopyArray((u8 *)*node + 2, bCombo + 6);
                            SzDuel_InitCardInfo(pCardInfo, **node);
                            ((Sprite_0016FEF0 *)pCardInfo)->x = (value >> 16) - (((Sprite_0016FEF0 *)pCardInfo)->info->x & 0x1FFF);
                            ((Sprite_0016FEF0 *)pCardInfo)->y = (value & 0xFFFF) - (((Sprite_0016FEF0 *)pCardInfo)->info->y & 0x1FFF);
                            best = value;
                            if (top < value) {
                                top = value;
                            }
                        }
                    } else if (top < value) {
                        top = value;
                    }
                }
                entry++;
                node++;
                i++;
            } while (i < TaHand_GetNextHandNum(nSide));
        }
        return top;
    }
}

typedef struct {
    u16 id;
    u8 values[5];
} Info_001700D0;

/* Fills an empty combination: the hand card side `nSide` can summon with the best attack plus defence. */
void TaLogic_Default_ConvEmptyCombo(s32 nSide, void *pCardInfo, s32 *pResult) {
    Info_001700D0 *info = pCardInfo;
    u8 buf[5];
    s32 count;
    s32 i;
    s32 card;
    u8 level;
    u32 cost;
    extern u32 TaHand_GetCardAPDP();

    if (info != NULL) {
        level = TaHand_GetCardSummonCost2(info->id, nSide);
        for (i = 0; i < 5; i++) {
            buf[i] = 0xFF;
        }
        for (i = 0, count = 0; i < TaHand_GetNextHandNum(nSide); i++) {
            if ((u8)TaLogic_IsUseHandInCombo(i, info->values) == 0) {
                buf[count++] = i;
            }
        }
        if (count != 0) {
            for (i = 0; i < (u8)TaLogic_GetArrayLength(buf); i++) {
                card = pResult[buf[i]];
                if (card != 0x3E7 && TaLogic022_IsRefuseEmptyCombo(card) == 0 && level >= TaHand_GetCardSummonCost2(card, nSide)) {
                    cost = TaHand_GetCardAPDP(card);
                    if ((cost & 0xFFFF) + (cost >> 16) * 2 < 0xFA1 && TaHand_IsCardEffect(card) == 2 &&
                        (u16)TaLogic_GetHandFusion(info->id, (u16)card) == 0x3E7) {
                        TaLogic_AddEmptyCombo(info->values, buf[i]);
                    }
                }
            }
        }
    }
}

/* Whether card `card` is an Exodia limb (0x36..0x39). */
static inline s32 isSpecial_001702B0(s32 card) {
    return ((u32)(card - 0x36) < 4) ? 1 : 0;
}

/* Whether the turn owner's leader is Exodia's head (0x3A) and its deck holds all four limbs. */
static inline s32 hasAll_001702B0(void) {
    extern s32 SzDuel_GetUnitCardNo();
    s32 player = SzDuel_GetTurnOwner();

    if (SzDuel_GetUnitCardNo(player, 0) == 0x3A &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x36) >= 0 &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x37) >= 0 &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x38) >= 0 &&
        SzData_CheckDeck(player, SzData_GetCurrentDeck(player), 0x39) >= 0) {
        return 1;
    }
    return 0;
}

/* Whether this duelist keeps card `nCardNo` out of a summon (it is wanted for an equip). */
s32 TaLogic022_IsRefuseEmptyCombo(s32 nCardNo) {
    if (TaHand_GetCardKind(nCardNo) >> 5 != 0) {
        return 1;
    }
    if (TaHand_IsCardEffect(nCardNo) == 1) {
        return 1;
    }
    if (isSpecial_001702B0(nCardNo) == 1) {
        if (hasAll_001702B0() == 1) {
            return 1;
        }
    }
    return 0;
}

typedef struct {
    u8 pad0[6];
    u8 slot[5];
} Obj1_001703E0;

typedef struct {
    u8 pad0[0x38];
    s16 f38;
    s16 f3A;
    u16 id;
} Obj2_001703E0;

/* Fills hand combination `bCombo` for side `nSide` with this duelist's special combination, its card into
   `pCardInfo`. */
s32 TaLogic022_SetSpecialComboQue(s32 nSide, void *bCombo, void *pCardInfo) {
#ifdef DOTR_DREAMCAST
    return dotr_ai_special_combo(nSide, bCombo, pCardInfo, 1);
#else
    Obj1_001703E0 *o1 = bCombo;
    Obj2_001703E0 *o2 = pCardInfo;
    s32 list[8];
    s32 i;
    u8 k;

    for (i = 0; i < 5; i++) {
        o1->slot[i] = 0xFF;
    }
    TaHand_GetNextHand(nSide, list);
    if (o2 == NULL) {
        return -1;
    }
    for (i = 0; i < TaHand_GetNextHandNum(nSide); i++) {
        if (i != o1->slot[0] && i != o1->slot[1]) {
            if (o2->id == list[i] && TaHand_CanAffordSummonCost(nSide, list[i]) == 1) {
                o1->slot[0] = i;
            }
        }
    }
    k = 1;
    if ((TaHand_GetCardKind(list[o1->slot[0]]) >> 5) == 0) {
        for (i = 0; i < TaHand_GetNextHandNum(nSide); i++) {
            if (i != o1->slot[0] && i != o1->slot[1]) {
                if (Ta_GetHandEnchant(list[o1->slot[0]], list[i]) >= 0 && (TaHand_GetCardKind(list[i]) >> 5) == 2) {
                    if (list[i] != 0x31B && list[i] != 0x31C) {
                        o1->slot[k] = i;
                        k++;
                        o2->f38 += (s16)TaEnc_GetEncScore(list[i]);
                        o2->f3A += (s16)TaEnc_GetEncScore(list[i]);
                    }
                }
            }
        }
    }
    return 1;
#endif
}

/* Ta_GetSommonPiecePreference for this duelist. */
s32 TaLogic_Default_GetSommonPiecePreference(s32 nSide, u32 nPr) {
    return Ta_GetSommonPiecePreference(nSide, nPr);
}

typedef struct {
    u8 low : 4;
    u8 high : 4;
} Nibbles_00170620;

typedef struct {
    u8 pad[0x3E];
    u8 f3E;
} Card_00170620;

/* The square side `nSide` summons a card of kind `sKind` to. */
s32 TaLogic022_GetSummonPiece(s32 nSide, s32 sKind, void *pInput, s32 nMode) {
    extern s32 TaLogic_IsUnitWin4();
    AI_PS2_DECL(extern s32 TaLogic_GetInvadeRoot2(s32, void *, s32, s32, s32, s32, s32, s32, u8, u16);)
    AI_PS2_DECL(extern s32 TaLogic_GetRoot2(s32, void *, s32, s32, s32, s32, u16, u8);)
    Card_00170620 *card = pInput;
    Nibbles_00170620 entries[12];
    s32 id;
    s32 hi;
    s32 lo;
    s32 i;
    Nibbles_00170620 *entry;
    s32 pos;
    s32 cost;
    s32 bestId;
    s32 best;
    s32 y;
    s32 x;
    s32 j;
    s32 slot;

    if (card == NULL) {
        return -1;
    }
    entry = entries;
    i = 0;
    do {
        entry->low = entry->high = 15;
        entry++;
        i++;
    } while (i < 12);
    if ((u8)(card->f3E >> 5) == 0 && nMode >= 0) {
        best = 0xFF;
        bestId = 0xFFFF;
        pos = SzDuel_GetUnitLoc(nMode >> 8, nMode & 0xFF);
        for (i = 0; i < 8; i++) {
            id = Ta_GetSommonPiecePreference(nSide, i);
            if (id < 0) {
                continue;
            }
            lo = id & 0xFF;
            hi = id >> 8;
            if (SzDuel_GetField(lo, hi) == 8) {
                continue;
            }
            if (SzDuel_GetField(lo, hi) == 9 && Ta_IsVirus_Chk3(card, lo, hi) == 1) {
                continue;
            }
            if (SzDuel_GetMapUnit(lo, hi) != 0) {
                continue;
            }
            if (TaLogic_IsUnitWin4(AI_WORD(card), nMode, TaLogic_Default_GetWarnHideLvl(nSide), pos & 0xFF, pos >> 8, 0) > 0) {
                cost = TaLogic_GetInvadeRoot2((s32)card, AI_WORD(entries), lo, hi, pos & 0xFF, pos >> 8, nMode, 0, 3,
                                     TaLogic_Default_GetWarnHideLvl(nSide));
            } else {
                cost = TaLogic_GetRoot2((s32)card, AI_WORD(entries), lo, hi, pos & 0xFF, pos >> 8, nMode, 3);
            }
            if (TaLogic_GetMinGoalCount((u8 *)entries) > 0 && cost < best) {
                best = cost;
                bestId = id;
            }
        }
        if (bestId != 0xFFFF) {
            return bestId;
        }
    }
    for (j = 0; j < 8; j++) {
        slot = Ta_GetSommonPiecePreference(nSide, j);
        if (slot < 0) {
            continue;
        }
        x = slot & 0xFF;
        y = slot >> 8;
        if (SzDuel_GetField(x, y) == 8) {
            continue;
        }
        if (SzDuel_GetField(x, y) == 9 && Ta_IsVirus_Chk3(card, x, y) == 1) {
            continue;
        }
        if (SzDuel_GetMapUnitID(x, y) < 0) {
            return slot;
        }
    }
    return -1;
}

typedef struct Nibbles_00170940 {
    u8 low : 4;
    u8 high : 4;
} Nibbles_00170940;

typedef struct Result_00170940 {
    u16 source;
    u8 action;
    u8 pad3;
    u16 destination;
    u8 pad6[6];
    s32 value;
    u8 flags;
} Result_00170940;

/* Whether the unit should stay in defence at the move target. */
static inline s32 moveFlags_00170940(u16 *unit, u16 *move, s32 exact) {
    return TaLogic_IsDefStyleUnit(*unit >> 8, *unit & 0xFF, move[2], exact, 0);
}

/* The task of a unit running from danger (task `pTask`): the safest square in reach, into `pInput` (`fFirst` = 1
   for the unit's first-choice task). It reads its task through casts: as UnitTask fields the
   bytes differ. */
s32 TaLogic_Default_GetMinimumTask_RunMission(u16 *pTask, s32 nSide, void *pInput, u8 fFirst) {
    AI_PS2_DECL(extern s32 TaLogic_IsRunPassRoot(s32, s32, s32, s32, s32, s32, void *, u8);)
    s32 destination;
    s32 chosen;
    s32 bestScore;
    Nibbles_00170940 positions[12];
    s32 i;
    Nibbles_00170940 *p;

    destination = SzDuel_GetUnitLoc(*pTask >> 8, *pTask & 0xFF);
    p = positions;
    i = 0;
    do {
        p->low = p->high = 15;
        p++;
        i++;
    } while (i < 12);
    {
        s32 rawRange;
        s32 currentY;
        s32 score;
        s32 shiftedY;
        s32 targetY;
        s32 targetX;
        s32 currentX;
        u8 lowerX;
        u8 upperX;
        u8 lowerY;
        u8 upperY;
        u8 ability;
        u8 range;
        u16 unitFlags;

        unitFlags = TaLogic_Default_GetWarnHideLvl(nSide);
        targetX = destination & 0xFF;
        targetY = destination >> 8;
        if (TaLogic_GetUnitWarning(targetX, targetY, *pTask, 3, unitFlags, 0) == 0) {
            ((Result_00170940 *)pInput)->source = *pTask;
            ((Result_00170940 *)pInput)->action = 6;
            ((Result_00170940 *)pInput)->destination = destination;
            ((Result_00170940 *)pInput)->flags = moveFlags_00170940(pTask, pInput, 1);
            ((Result_00170940 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(*pTask >> 8, *pTask & 0xFF, pTask);
            TaLogic_InitRogicControl(pTask, fFirst);
            return 0;
        }
        if ((rawRange = GetMoveRange(SzDuel_GetUnit(*pTask >> 8, *pTask & 0xFF), targetX, targetY)) == 0) {
            ((Result_00170940 *)pInput)->source = *pTask;
            ((Result_00170940 *)pInput)->action = 6;
            ((Result_00170940 *)pInput)->destination = destination;
            ((Result_00170940 *)pInput)->flags = moveFlags_00170940(pTask, pInput, 1);
            ((Result_00170940 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(*pTask >> 8, *pTask & 0xFF, pTask);
            TaLogic_InitRogicControl(pTask, fFirst);
            return 0;
        }
        if (SzDuel_GetUnitStatus(*pTask >> 8, *pTask & 0xFF, 4) != 0) {
            if ((SzDuel_GetUnitKind(*pTask >> 8, *pTask & 0xFF) >> 5) == 1 ||
                (SzDuel_GetUnitKind(*pTask >> 8, *pTask & 0xFF) >> 5) == 5) {
                SzDuel_SetUnitStatus(*pTask >> 8, *pTask & 0xFF, 0, 1);
                ((Result_00170940 *)pInput)->source = *pTask;
                ((Result_00170940 *)pInput)->action = 14;
                return 0;
            }
        }
        range = rawRange & 15;
        chosen = 0xFF;
        bestScore = 0xFFFF;
        lowerX = GetCap(0, targetX - range);
        upperX = (targetX + range >= 7) ? 6 : targetX + range;
        lowerY = GetCap(0, targetY - range);
        upperY = (targetY + range >= 7) ? 6 : targetY + range;
        if ((*pTask & 0xFF) == 0) {
            ability = TaLogic_IsAttackedNow(*pTask >> 8, *pTask & 0xFF, 0);
        } else {
            ability = 0;
        }
        for (currentX = lowerX; currentX <= (s32)upperX; currentX++) {
            for (currentY = lowerY, shiftedY = currentY << 8; currentY <= (s32)upperY; shiftedY += 0x100, currentY++) {
                if ((((currentX < targetX ? targetX : currentX) -
                      (targetX < currentX ? targetX : currentX)) +
                     ((currentY < targetY ? targetY : currentY) -
                      (targetY < currentY ? targetY : currentY))) <= range) {
                    if (AI_RUN_PASS(*pTask >> 8, *pTask & 0xFF, targetX, targetY, currentX, currentY, AI_WORD(pTask), ability) == 1) {
                        if (TaLogic_IsAttackedNow2(*pTask >> 8, *pTask & 0xFF, currentX, currentY, 0) == 0 || *(u8 *)pTask == 0) {
                            score = TaLogic_GetUnitWarning(currentX, currentY, *pTask, 3, (u16)TaLogic_Default_GetWarnHideLvl(nSide), 0);
                            if (score < bestScore) {
                                bestScore = score;
                                chosen = shiftedY | currentX;
                            } else if (score == bestScore && SzDuel_GetMapUnit(currentX, currentY) == 0 &&
                                       SzDuel_GetMapUnit(chosen & 0xFF, chosen >> 8) != 0) {
                                bestScore = score;
                                chosen = shiftedY | currentX;
                            }
                        }
                    }
                }
            }
        }
        if (chosen != 0xFF) {
            ((Result_00170940 *)pInput)->source = *pTask;
            ((Result_00170940 *)pInput)->action = 6;
            ((Result_00170940 *)pInput)->destination = chosen;
            if (chosen == destination) {
                ((Result_00170940 *)pInput)->flags = moveFlags_00170940(pTask, pInput, 1);
            } else {
                ((Result_00170940 *)pInput)->flags = moveFlags_00170940(pTask, pInput, 0);
            }
            ((Result_00170940 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(*pTask >> 8, *pTask & 0xFF, pTask);
        } else {
            ((Result_00170940 *)pInput)->source = *pTask;
            ((Result_00170940 *)pInput)->action = 6;
            ((Result_00170940 *)pInput)->destination = destination;
            ((Result_00170940 *)pInput)->flags = moveFlags_00170940(pTask, pInput, 1);
            ((Result_00170940 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(*pTask >> 8, *pTask & 0xFF, pTask);
        }
        TaLogic_InitRogicControl(pTask, fFirst);
    }
    return 0;
}

typedef struct Source_00170F10 {
    u16 position;
    u8 pad2[6];
    u32 targets;
} Source_00170F10;

typedef struct Output_00170F10 {
    u16 position;
    u8 mode;
    u8 pad3;
    u16 target;
    u8 pad6[6];
    s32 flag;
    u8 value;
} Output_00170F10;

typedef struct Position_00170F10 {
    u8 x : 4;
    u8 y : 4;
} Position_00170F10;

/* The task's target square: the second half-word when the second argument is 1, else the first. */
static inline u32 target_00170F10(void *arg0, u8 which) {
    Source_00170F10 *source = arg0;
    if (which == 1) {
        return (u16)(source->targets >> 16);
    }
    return *(u16 *)&source->targets;
}

/* The task of a unit attacking (task `pTask`): its path to the goal, into `pInput`; -1 when it has none (`fFirst`
   = 1 for the unit's first-choice task). */
s32 TaLogic_Default_GetMinimumTask_AtkMission(void *pTask, s32 nSide, void *pInput, u8 fFirst) {
    AI_PS2_DECL(extern void TaLogic_GetInvadeRoot();)
    s32 sourceTarget;
    s32 count;
    s32 sourceY;
    s32 sourceX;
    s32 selectedFlag;
    Position_00170F10 positions[12];
    s32 flag;
    s32 otherTarget;
    s32 j;
    Position_00170F10 *walk;
    s32 object;
    u32 targetXWord;
    u32 targetYWord;
    Source_00170F10 *source = pTask;
    Output_00170F10 *output = pInput;

    targetXWord = target_00170F10(pTask, fFirst);
    targetYWord = target_00170F10(pTask, fFirst);
    if (SzDuel_GetUnit(targetYWord >> 8, targetXWord & 0xFF) == 0) {
        TaLogic_InitRogicControl(pTask, 1);
        return -1;
    }

    flag = TaLogicCom_Default_IsOpenUnit(source->position >> 8, source->position & 0xFF, pTask);
    sourceTarget = SzDuel_GetUnitLoc(source->position >> 8, source->position & 0xFF);
    targetXWord = target_00170F10(pTask, fFirst);
    targetYWord = target_00170F10(pTask, fFirst);
    otherTarget = SzDuel_GetUnitLoc(targetYWord >> 8, targetXWord & 0xFF);
    walk = positions;
    j = 0;
    do {
        walk->x = walk->y = 15;
        j++;
        walk++;
    } while (j < 12);

    object = SzDuel_GetUnit(source->position >> 8, source->position & 0xFF);
    sourceX = sourceTarget & 0xFF;
    sourceY = sourceTarget >> 8;
    if (GetMoveRange(object, sourceX, sourceY) == 0) {
        s32 cost;
        output->position = source->position;
        output->mode = 6;
        output->target = sourceTarget;
        cost = TaLogic_GetUnitWarning(sourceX, sourceY, nSide, 3, 1,
                            (u8)TaLogic_Default_GetWarnHideLvl(nSide));
        if (cost >= SzDuel_GetUnitAP(source->position >> 8, source->position & 0xFF, 0)) {
            output->value = TaLogic_IsDefStyleUnit(source->position >> 8, source->position & 0xFF,
                                        output->target, 1, 0);
        } else {
            output->value = TaLogic_IsDefStyleUnit(source->position >> 8, source->position & 0xFF,
                                        output->target, 0, 0);
        }
        TaLogic_InitRogicControl(pTask, fFirst);
    } else {
        s32 targetY;
        s32 targetX;
        Position_00170F10 *current;
        s32 i;
        s32 bestCost;
        s32 selected;
        u16 position = source->position;

        TaLogic_GetInvadeRoot(position >> 8, position & 0xFF, AI_WORD(positions),
                      sourceX, sourceY, targetX = otherTarget & 0xFF,
                      targetY = otherTarget >> 8,
                      target_00170F10(pTask, fFirst), 0, 30, (u16)TaLogic_Default_GetWarnHideLvl(nSide));
        count = TaLogic_GetMinGoalCount((u8 *)positions);
        selected = 0xFF;
        if (count > 0) {
            selectedFlag = 0;
            bestCost = 0xFFFF;
            for (i = 0; i < count; i++) {
                s32 state = TaLogic022_IsOpenMoveUnit(source->position >> 8, source->position & 0xFF,
                                          sourceX, sourceY, targetX, targetY);
                if (state == 1) {
                    Position_00170F10 *forcedPosition = &positions[i];
                    selected = i;
                    selectedFlag = 1;
                    i = count;
                    forcedPosition->x = targetX;
                    forcedPosition->y = targetY;
                } else {
                    s32 cost;
                    current = &positions[i];
                    cost = TaLogic_GetUnitWarning(current->x, current->y, nSide, 2, 1,
                                        (u8)TaLogic_Default_GetWarnHideLvl(nSide));
                    if (cost < bestCost) {
                        bestCost = cost;
                        selected = i;
                    } else if (cost == bestCost) {
                        if (((targetX < current->x ? current->x : targetX) -
                             (current->x < targetX ? current->x : targetX)) +
                            ((targetY < current->y ? current->y : targetY) -
                             (current->y < targetY ? current->y : targetY)) <
                            ((targetX < positions[selected].x ? positions[selected].x : targetX) -
                             (positions[selected].x < targetX ? positions[selected].x : targetX)) +
                            ((targetY < positions[selected].y ? positions[selected].y : targetY) -
                             (positions[selected].y < targetY ? positions[selected].y : targetY))) {
                            bestCost = cost;
                            selected = i;
                        }
                    }
                }
            }
        } else {
            output->position = source->position;
            output->mode = 6;
            output->target = sourceTarget;
            output->flag = flag;
            output->value = TaLogic_IsDefStyleUnit(source->position >> 8, source->position & 0xFF,
                                        output->target, 0, 0);
            TaLogic_InitRogicControl(pTask, fFirst);
            return 0;
        }
        if (selected != 0xFF) {
            output->position = source->position;
            output->mode = 6;
            output->target = (positions[selected].y << 8) | positions[selected].x;
            output->flag = selectedFlag;
            output->value = TaLogic_IsDefStyleUnit(source->position >> 8, source->position & 0xFF,
                                        output->target, 0, 0);
        } else {
            output->position = source->position;
            output->mode = 6;
            output->target = sourceTarget;
            output->flag = selectedFlag;
            output->value = TaLogic_IsDefStyleUnit(source->position >> 8, source->position & 0xFF,
                                        output->target, 0, 0);
            TaLogic_InitRogicControl(pTask, fFirst);
            return 0;
        }
    }
    return 0;
}

typedef struct Coord_001714F0 {
    u8 x : 4;
    u8 y : 4;
} Coord_001714F0;

typedef struct Output_001714F0 {
    u16 position;
    u8 kind;
    u8 pad3;
    u16 target;
    u8 pad6[6];
    s32 value;
    u8 flag;
} Output_001714F0;

/* The task's target square: the second half-word when the second argument is 1, else the first. */
static inline u32 target_001714F0(void *unit, s32 side) {
    return side == 1 ? (u32)(u16)(((UnitTask *)unit)->goal.dwGoal >> 16) : (u32)((UnitTask *)unit)->goal.wGoal[0];
}

/* The smaller of the two values. */
static inline u32 minY_001714F0(void *unit, s32 side, u8 coord) {
    return coord < (target_001714F0(unit, side) >> 8) ? coord : (target_001714F0(unit, side) >> 8);
}

/* The larger of the two values. */
static inline u32 maxY_001714F0(void *unit, s32 side, u8 coord) {
    return (target_001714F0(unit, side) >> 8) < coord ? coord : (target_001714F0(unit, side) >> 8);
}

/* The smaller of the two values. */
static inline u32 minX_001714F0(void *unit, s32 side, u8 coord) {
    return coord < (target_001714F0(unit, side) & 0xFF) ? coord : (target_001714F0(unit, side) & 0xFF);
}

/* The larger of the two values. */
static inline u32 maxX_001714F0(void *unit, s32 side, u8 coord) {
    return (target_001714F0(unit, side) & 0xFF) < coord ? coord : (target_001714F0(unit, side) & 0xFF);
}

/* The task of a unit moving to its goal (task `pTask`), into `pInput` (`fFirst` = 1 for the unit's first-choice
   task). */
s32 TaLogic_Default_GetMinimumTask_MoveMission(void *pTask, s32 nSide, void *pInput, u8 fFirst, u8 nKind) {
    extern s32 TaLogicCom_Default_IsOpenUnit();
    AI_PS2_DECL(extern s32 TaLogic_GetUnitWarning();)
    AI_PS2_DECL(extern void TaLogic_GetRoot();)
    AI_PS2_DECL(extern s32 TaLogic_IsDefStyleUnit(s32, s32, s32, u8, s32);)
    Coord_001714F0 coords[12];
    s32 initial;
    s32 cell;
    s32 count;

    initial = SzDuel_GetUnitLoc(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF);
    {
    s32 bestScore;
    s32 best;
    s32 side = fFirst;
    Coord_001714F0 *candidate;
    s32 index;
    if (target_001714F0(pTask, side) == 0xFFFF) {
        if (initial == target_001714F0(pTask, side)) {
            ((Output_001714F0 *)pInput)->position = ((UnitTask *)pTask)->ownerId;
            ((Output_001714F0 *)pInput)->kind = 6;
            ((Output_001714F0 *)pInput)->target = initial;
            ((Output_001714F0 *)pInput)->flag = AI_DEF_STYLE(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, ((Output_001714F0 *)pInput)->target, nKind, 0);
            ((Output_001714F0 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, pTask);
            TaLogic_InitRogicControl(pTask, fFirst);
            return 0;
        }
    }

    if (SzDuel_GetUnitStatus(((UnitTask *)pTask)->ownerId >> 8,
                      ((UnitTask *)pTask)->ownerId & 0xFF, 4) != 0) {
        if ((SzDuel_GetUnitKind(((UnitTask *)pTask)->ownerId >> 8,
                          ((UnitTask *)pTask)->ownerId & 0xFF) >> 5) == 1 ||
            (SzDuel_GetUnitKind(((UnitTask *)pTask)->ownerId >> 8,
                          ((UnitTask *)pTask)->ownerId & 0xFF) >> 5) == 5) {
            SzDuel_SetUnitStatus(((UnitTask *)pTask)->ownerId >> 8,
                          ((UnitTask *)pTask)->ownerId & 0xFF, 0, 1);
            ((Output_001714F0 *)pInput)->position = ((UnitTask *)pTask)->ownerId;
            ((Output_001714F0 *)pInput)->kind = 0xE;
            return 0;
        }
    }

    candidate = coords;
    {
        s32 i = 0;
        Coord_001714F0 *entry = candidate;
        do {
            entry->x = entry->y = 0xF;
            i++;
            entry++;
        } while (i < 12);
    }

    cell = SzDuel_GetMapUnitID(target_001714F0(pTask, side) & 0xFF, ((u32)target_001714F0(pTask, side)) >> 8);
    if (cell < 0) {
        cell = 0xFFFF;
    }
    TaLogic_GetRoot(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF,
                 AI_WORD(coords), initial & 0xFF, initial >> 8, target_001714F0(pTask, side) & 0xFF,
                 ((u32)target_001714F0(pTask, side)) >> 8, (u16)cell, 7);
    count = TaLogic_GetMinGoalCount((u8 *)coords);
    {
        if (count > 0) {
        best = 0xFF;
        bestScore = 0xFFFF;
        for (index = 0; index < count; index++) {
                if (SzDuel_GetMapUnit(candidate->x, candidate->y) == 0) {
                    s32 score = TaLogic_GetUnitWarning(candidate->x, candidate->y, nSide, 2, 1, (u8)TaLogic_Default_GetWarnHideLvl(nSide));
                    if (score < bestScore) {
                        bestScore = score;
                        best = index;
                    } else if (score == bestScore) {
                        u32 bestMinY;
                        u32 bestMaxY;
                        u32 bestMinX;
                        u32 bestMaxX;
                        u32 currentMinY;
                        u32 currentMaxY;
                        u32 currentMinX;
                        u32 currentMaxX;
                        u32 bestY;
                        u32 bestX;
                        u32 currentY;
                        u32 currentX;
                        bestY = (u8)(&coords[best])->y;
                        bestMinY = minY_001714F0(pTask, side, bestY);
                        bestMaxY = maxY_001714F0(pTask, side, bestY);
                        bestX = (&coords[best])->x;
                        bestMinX = minX_001714F0(pTask, side, bestX);
                        bestMaxX = maxX_001714F0(pTask, side, bestX);
                        currentY = (u8)candidate->y;
                        currentMinY = minY_001714F0(pTask, side, currentY);
                        currentMaxY = maxY_001714F0(pTask, side, currentY);
                        currentX = candidate->x;
                        currentMinX = minX_001714F0(pTask, side, currentX);
                        currentMaxX = maxX_001714F0(pTask, side, currentX);
                        if ((currentMaxX - currentMinX) + (currentMaxY - currentMinY) < (bestMaxX - bestMinX) + (bestMaxY - bestMinY)) {
                            bestScore = score;
                            best = index;
                        }
                    }
                }
            candidate++;
        }
    } else {
        ((Output_001714F0 *)pInput)->position = ((UnitTask *)pTask)->ownerId;
            ((Output_001714F0 *)pInput)->kind = 6;
            ((Output_001714F0 *)pInput)->target = initial;
            ((Output_001714F0 *)pInput)->flag = AI_DEF_STYLE(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, ((Output_001714F0 *)pInput)->target, nKind, 0);
            ((Output_001714F0 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, pTask);
        TaLogic_InitRogicControl(pTask, fFirst);
        return 0;
    }

        if (best != 0xFF) {
            ((Output_001714F0 *)pInput)->position = ((UnitTask *)pTask)->ownerId;
            ((Output_001714F0 *)pInput)->kind = 6;
            ((Output_001714F0 *)pInput)->target = (coords[best].y << 8) | coords[best].x;
            ((Output_001714F0 *)pInput)->flag = AI_DEF_STYLE(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, ((Output_001714F0 *)pInput)->target, nKind, 0);
            ((Output_001714F0 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, pTask);
        } else {
            ((Output_001714F0 *)pInput)->position = ((UnitTask *)pTask)->ownerId;
            ((Output_001714F0 *)pInput)->kind = 6;
            ((Output_001714F0 *)pInput)->target = initial;
            ((Output_001714F0 *)pInput)->flag = AI_DEF_STYLE(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, ((Output_001714F0 *)pInput)->target, nKind, 0);
            ((Output_001714F0 *)pInput)->value = TaLogicCom_Default_IsOpenUnit(((UnitTask *)pTask)->ownerId >> 8, ((UnitTask *)pTask)->ownerId & 0xFF, pTask);
        }
        TaLogic_InitRogicControl(pTask, fFirst);
    }
    }
    return 0;
}

typedef struct {
    u8 low : 4;
    u8 high : 4;
} Nibbles_00171D60;

typedef struct {
    u16 source;
    s8 command;
    u8 pad3;
    u16 target;
    u8 pad6[6];
    s32 count;
    s8 value;
} Output_00171D60;

/* The task of reviving a monster from the graveyard (task `pTask`), into `pInput` (`fFirst` = 1 for the unit's
   first-choice task). It reads its task through casts: as UnitTask fields the
   bytes differ. */
s32 TaLogic_Default_GetMinimumTask_ReviveMission(u16 *pTask, s32 nSide, void *pInput, s32 fFirst) {
    AI_PS2_DECL(extern void TaLogic_InitRogicControl();)
    AI_PS2_DECL(extern s32 TaLogic_Default_GetMinimumTask_RunMission();)
    s32 address;
    s32 result;
    s32 index;
    Nibbles_00171D60 buffer[12];
    Nibbles_00171D60 *p;
    Output_00171D60 *out = pInput;

    {
    u32 *item;
    s32 state;

    state = (SzDuel_GetUnitKind(*pTask >> 8, *pTask & 0xFF) >> 5) & 0xFF;
    if (state == 0) {
        item = SzDuel_GetUnitEffect(*pTask >> 8, *pTask & 0xFF, 3);
    } else {
        item = SzDuel_GetUnitEffect(*pTask >> 8, *pTask & 0xFF, 0);
    }
    address = SzDuel_GetUnitLoc(*pTask >> 8, *pTask & 0xFF);
    p = buffer;
    index = 0;
    do {
        p->low = p->high = 15;
        p++;
        index++;
    } while (index < 12);

    if (item != NULL) {
        result = TaLogicCom_IsUseRevive(nSide, (*item >> 6) & 3, *item & 0x3F);
        if (state != 0) {
            if (SzDuel_GetField(address & 0xFF, address >> 8) == 9) {
                result = -1;
            }
            if (TaLogic_GetActionReaction(*pTask >> 8, *pTask & 0xFF, 0, 0, 6, 0) == 5) {
                result = -1;
            }
        }
        if (result >= 0) {
            address = (result >> 16) & 0xFFFF;
            state = TaLogic_GetGraveEntryAfterScreen(address, result & 0xFF, *item & 0x3F);
            out->source = *pTask;
            out->command = 12;
            out->value = TaLogic_IsDefStyleUnit(*pTask >> 8, *pTask & 0xFF,
                out->target, 1, 0);
            out->count = 1;
            if (((*item >> 6) & 3) != 3) {
                out->target = (nSide << 8) | state;
            } else {
                out->target = (address << 8) | state;
            }
            TaLogic_InitRogicControl(pTask, fFirst);
            return 0;
        }
    }
    if (state != 0) {
        if (SzDuel_GetUnitStatus(*pTask >> 8, *pTask & 0xFF, 4) != 0) {
            SzDuel_SetUnitStatus(*pTask >> 8, *pTask & 0xFF, 0, 1);
            out->source = *pTask;
            out->command = 14;
            return 0;
        }
    }
    return TaLogic_Default_GetMinimumTask_RunMission(pTask, nSide, pInput, fFirst);
    }
}

typedef struct Nibbles_00172000 {
    u8 low : 4;
    u8 high : 4;
} Nibbles_00172000;

typedef struct Out_00172000 {
    u16 pos;
    u8 kind;
    u8 unk03;
    u16 target;
    u8 pad06[6];
    s32 flag;
    u8 result;
} Out_00172000;

/* The controlled unit this duelist wants back, unless a trap waits on the way (-1). */
static inline s32 slot_00172000(u16 *unit, s32 arg1) {
    s32 card = TaLogicCom_Default_GetRevoltObj(arg1);
    if (TaLogic_GetActionReaction(*unit >> 8, *unit & 0xFF, 0, 0, 6, 0) == 5) {
        card = -1;
    }
    return card;
}

/* The task of taking back a controlled unit (task `pTask`), into `pInput`. */
s32 TaLogic_Default_GetMinimumTask_RevoltMission(u16 *pTask, s32 nSide, void *pInput, u8 fFirst) {
    AI_PS2_DECL(extern void SzDuel_SetUnitStatus(s32, s32, s32, s32);)
    u16 *unit = pTask;
    s32 count;
    s32 card;
    s32 k;
    Out_00172000 *out = pInput;
    Nibbles_00172000 entries[12];
    s32 i;
    Nibbles_00172000 *entry;

    SzDuel_GetUnitLoc(*unit >> 8, *unit & 0xFF);
    entry = entries;
    i = 0;
    do {
        entry->low = entry->high = 15;
        entry++;
        i++;
    } while (i < 12);
    count = 0;
    card = slot_00172000(unit, nSide);
    if (card >= 0) {
        card = (card >> 16) & 0xFFFF;
        if (card != 0xFFFF) {
            k = 1;
            do {
                if (SzDuel_GetUnit(nSide == 0 ? 1 : 0, k) != 0) {
                    count++;
                }
                if (k == card) {
                    k = 11;
                }
                k++;
            } while (k < 11);
            out->pos = *unit;
            out->kind = 13;
            out->result = TaLogic_IsDefStyleUnit(*unit >> 8, *unit & 0xFF, out->target, 1, 0);
            out->flag = 1;
            out->target = count - 1;
            TaLogic_InitRogicControl(unit, fFirst);
            return 0;
        }
    }
    if (SzDuel_GetUnitStatus(*unit >> 8, *unit & 0xFF, 4) != 0) {
        SzDuel_SetUnitStatus(*unit >> 8, *unit & 0xFF, 0, 1);
        out->pos = *unit;
        out->kind = 14;
        return 0;
    }
    return TaLogic_Default_GetMinimumTask_RunMission(unit, nSide, out, fFirst);
}

/* Whether unit (nSide, nID) may open while moving from (nX, nZ) to the square next to it, (gX, gZ). */
s32 TaLogic022_IsOpenMoveUnit(s32 nSide, s32 nID, s32 nX, s32 nZ, s32 gX, s32 gZ) {
#ifdef DOTR_DREAMCAST
    return dotr_ai_open_move(nSide, nID, nX, nZ, gX, gZ);
#else
    s32 min_y;
    s32 min_x;

    min_y = nZ < gZ ? nZ : gZ;
    gZ = Max(gZ, nZ);
    min_x = nX < gX ? nX : gX;
    gX = Max(gX, nX);
    if ((gX - min_x) + (gZ - min_y) != 2) {
        return 0;
    }
    if (SzDuel_GetUnit(nSide, nID) == 0) {
        return 0;
    }
    if (SzDuel_GetUnitStatus(nSide, nID, 0) == 0) {
        if (CheckLandAgreement2(SzDuel_GetField(nX, nZ), nSide, nID) != 1) {
            return 0;
        }
        return 1;
    }
    return 0;
#endif
}

/* How careful this duelist is about hidden cards (by its life points and monster count). */
s32 TaLogic_Default_GetWarnHideLvl(s32 nSide) {
    if (SzDuel_GetLP(nSide) > 0x4B0) {
        if (SzDuel_GetUnitMonsterCount(nSide) >= 4) {
            return 0x3E8;
        } else {
            return 0x7D0;
        }
    } else {
        return 0x960;
    }
}

typedef struct Info_00172370 {
    u16 a;
    u8 b;
    u8 pad3;
    u16 c;
    u8 pad6[6];
    s32 d;
    u8 e;
} Info_00172370;

typedef struct Queue_00172370 {
    u8 pad0[0x160];
    u16 list[0x20];
    u8 cursor : 5;
    u8 flags : 3;
    u8 pad1A1;
    u16 counter;
} Queue_00172370;

/* The default computer controller (duelistControllers[0] and [22..31]; duelist 16's calls it): the buttons it
   presses this frame. With an empty input queue it plans its next task and turns it into buttons, then plays the
   queue back one button per frame; after 600 frames it gives up the turn (0x20, then 0x800). */
s32 duelistControllerDefault(s32 wCursorPos, void *pCtl) {
    Info_00172370 info;
    Queue_00172370 *q;
    u16 cur;
    s32 i;

    info.a = 0xFFFF;
    info.b = 0xFF;
    info.c = 0xFFFF;
    info.d = 0;
    info.e = 0xFF;
    q = pCtl;
    q->counter++;
    if (q->counter == 600) {
        return 0x20;
    }
    if (q->counter == 601) {
        return 0x20;
    }
    if (q->counter == 602) {
        return 0x20;
    }
    if (q->counter >= 603) {
        return 0x800;
    }
    if (q->cursor == 0) {
        TaLogic_DoAdjustLogicData(q);
        if (TaLogic_Default_GetMinimumTask(q, &info, wCursorPos) == 0) {
            return 0x800;
        }
        if (ai_queue_from_task(q, &info, wCursorPos) < 0) {
            return 0;
        }
    }
    cur = q->list[q->cursor - 1];
    if (cur == 0xFFFF) {
        return 0;
    }
    if (q->list[q->cursor] == 0xFFFF) {
        q->cursor = 0;
        for (i = 0; i < 0x20; i++) {
            q->list[i] = 0xFFFF;
        }
    } else {
        q->cursor++;
    }
    return cur & 0xFFFF;
}

/* Moves the camera to the unit of tutorial event `nEvent`. */
s32 func_00172510(s32 nEvent) {
    s32 rot[4];
    f32 pos[4];
    s32 unit;
    s32 a;
    s32 d;

    SzView_FreeRequest(0, 0);
    switch (nEvent) {
    case 0x3C:
        unit = SzDuel_GetUnit(0, 0);
        SzEffect_GetModelRot2(0, rot);
        rot[0] += 0x3F;
        a = *(s32 *)((u8 *)unit + 0x30);
        d = 0x47FF - a;
        if (d < 0) {
            d = 0x147FE - a;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, pos);
        pos[0] += SzEffect_GetRadius2(0);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(0, 0), 0);
        SzView_ReqCamera(0, 0, 4, 0, 0, pos);
        break;
    case 0:
        unit = SzDuel_GetUnit(1, 0);
        SzEffect_GetModelRot2(0x100, rot);
        rot[0] += 0x3F;
        a = *(s32 *)((u8 *)unit + 0x30);
        d = 0x47FF - a;
        if (d < 0) {
            d = 0x147FE - a;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, pos);
        pos[0] += SzEffect_GetRadius2(0x100);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(1, 0), 0);
        SzView_ReqCamera(0, 0, 4, 0, 0, pos);
        break;
    case 0x9C:
        unit = SzDuel_GetUnit(0, 1);
        SzEffect_GetModelRot2(1, rot);
        rot[0] += 0x3F;
        a = *(s32 *)((u8 *)unit + 0x30);
        d = 0xC7FF - a;
        if (d < 0) {
            d = 0x1C7FE - a;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, pos);
        pos[0] += SzEffect_GetRadius2(1);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(0, 1), 0);
        SzView_ReqCamera(0, 0, 4, 0, 0, pos);
        break;
    case 3:
        unit = SzDuel_GetUnit(1, 1);
        SzEffect_GetModelRot2(0x101, rot);
        rot[0] += 0x3F;
        a = *(s32 *)((u8 *)unit + 0x30);
        d = 0x47FF - a;
        if (d < 0) {
            d = 0x147FE - a;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, pos);
        pos[0] += SzEffect_GetRadius2(0x101);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(1, 1), 0);
        SzView_ReqCamera(0, 0, 4, 0, 0, pos);
        break;
    }
}
