/* Card effects 1 to 19 and their loading (Ta_Eff_*, TaEffect_*). */

#include "common.h"
#include "rule_calls.h"

typedef struct Result_00252440 {
    s32 kind;
    s32 value;
    s32 pos;
    s32 extra;
    u8 flag0;
    u8 flag1;
} Result_00252440;

/* Opens (turns face up) the card on square (x, y) in `phase`: its magic, trap or effect runs, into `pDat`. */
s32 Ta_Open(s32 x, s32 y, void *pDat, s32 phase) {
    extern s32 SzDuel_GetUnitOpenRate();
    RULE_PS2_DECL(extern s32 Ta_Manage_ActEfc();)
    extern s32 Ta_Do_Magic();
    RULE_PS2_DECL(extern s32 Ta_DelUnit();)
    s32 type;
    u32 *info;
    s32 pos;
    s32 card;
    s32 other;
    u8 *tail;
    Result_00252440 *res;
    s32 found;
    s32 target;

    res = pDat;
    tail = &res->flag0;
    type = SzDuel_GetUnitKind(x, y) >> 5;
    res->kind = 0;
    res->value = 0;
    res->pos = 0;
    res->extra = 0;
    res->flag0 = 0;
    res->flag1 = 0;
    info = Ta_GetUnitEffect(x, y, 0);
    switch (phase) {
    case 0:
        if (type == 0) {
            if ((card = (s32)Ta_GetUnitEffect(x, y, 3)) != 0 && SzDuel_GetUnitStatus(x, y, 4) == 0 && SzDuel_GetUnitStatus(x, y, 2) != 0) {
                pos = SzDuel_GetUnitLoc(x, y);
                TaUtil_DoOpen(x, y, 1);
                return Ta_Manage_ActEfc(RULE_STORAGE(card), x, y, -1, -1, pos & 0xFF, pos >> 8, RULE_STORAGE(res), RULE_STORAGE(tail), 0) | 0x100;
            }
            return 0x100;
        }
        if (type != 1 && type != 5) {
            return 0x100;
        }
        if ((type == 1 || type == 5) && SzDuel_GetUnitStatus(x, y, 2) == 0) {
            return 0x100;
        }
        return (phase + 1) << 16;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        found = Ta_SearchUncTypeNaturalEffectUser(0xE, 0);
        if (found >= 0) {
        switch (phase) {
        case 1:
            res->kind = 0x65;
            res->value = 0;
            res->pos = (x << 8) | y;
            res->extra = 0;
            return 0x20001;
        case 2:
            res->kind = 0x66;
            res->value = 0;
            res->pos = found;
            res->extra = 0;
            return 0x30001;
        case 3:
            Ta_DelUnit(x, y);
            return 0;
        }
        return 0;
        }
        found = Ta_SearchUncTypeNaturalEffectUser(0x4C, 0);
        if (found >= 0 && (*info >> 8) == 0x14) {
        switch (phase) {
        case 1:
            res->kind = 0x65;
            res->value = 0;
            res->pos = (x << 8) | y;
            res->extra = 0;
            return 0x20001;
        case 2:
            res->kind = 0x66;
            res->value = 0;
            res->pos = found;
            res->extra = 0;
            return 0x30001;
        case 3:
            Ta_DelUnit(x, y);
            return 0;
        }
        return 0;
        }
        found = Ta_SearchUncTypeNaturalEffectUser(0x11, 0);
        if (found >= 0 && (*info >> 8) == 0x32) {
        switch (phase) {
        case 1:
            res->kind = 0x65;
            res->value = 0;
            res->pos = (x << 8) | y;
            res->extra = 0;
            return 0x20001;
        case 2:
            res->kind = 0x66;
            res->value = 0;
            res->pos = found;
            res->extra = 0;
            return 0x30001;
        case 3:
            Ta_DelUnit(x, y);
            return 0;
        }
        return 0;
        }
        if ((target = Ta_IsActiveTrapB(Ta_GetCurrentSide(x, y), 0xE)) >= 0) {
            if ((other = Ta_IsActiveTrapB(0, 0x2E)) < 0) {
                switch (phase) {
                case 1:
                    return (phase + 1) << 16;
                case 2:
                    res->kind = 0x65;
                    res->value = 0;
                    res->pos = (x << 8) | y;
                    res->extra = 0;
                    return 0x30001;
                case 3:
                    TaUtil_DoOpen(target >> 8, target & 0xFF, 1);
                    return 0x40000;
                case 4:
                    if (SzDuel_GetUnitOpenRate(target >> 8, target & 0xFF) == 0xFF) {
                        res->kind = 0x33;
                        res->value = target;
                        res->pos = (x << 8) | y;
                        res->extra = 1;
                        return 1;
                    }
                    return 0x40000;
                }
                return 0;
            }
            switch (phase) {
            case 1:
                return (phase + 1) << 16;
            case 2:
                res->kind = 0x65;
                res->value = 0;
                res->pos = (x << 8) | y;
                res->extra = 0;
                return 0x30001;
            case 3:
                TaUtil_DoOpen(other >> 8, other & 0xFF, 1);
                return 0x40000;
            case 4:
                if (SzDuel_GetUnitOpenRate(other >> 8, other & 0xFF) == 0xFF) {
                    res->kind = 0x66;
                    res->value = 1;
                    res->pos = other;
                    res->extra = 0;
                    return 0x50001;
                }
                return 0x40000;
            case 5:
                res->kind = 0x65;
                res->value = 0;
                res->pos = (x << 8) | y;
                res->extra = 2;
                return 0x70001;
            }
            return 0;
        }
        if ((target = Ta_IsActiveTrapB(Ta_GetCurrentSide(x, y), 0x4C)) >= 0 && (*info >> 8) == 0x14) {
            if ((other = Ta_IsActiveTrapB(0, 0x2E)) < 0) {
                switch (phase) {
                case 1:
                    return (phase + 1) << 16;
                case 2:
                    res->kind = 0x65;
                    res->value = 0;
                    res->pos = (x << 8) | y;
                    res->extra = 0;
                    return 0x30001;
                case 3:
                    TaUtil_DoOpen(target >> 8, target & 0xFF, 1);
                    return 0x40000;
                default:
                    if (SzDuel_GetUnitOpenRate(target >> 8, target & 0xFF) == 0xFF) {
                        res->kind = 0x33;
                        res->value = target;
                        res->pos = (x << 8) | y;
                        res->extra = 0;
                        return 1;
                    }
                    return 0x40000;
                }
            }
            switch (phase) {
            case 1:
                return (phase + 1) << 16;
            case 2:
                res->kind = 0x65;
                res->value = 0;
                res->pos = (x << 8) | y;
                res->extra = 0;
                return 0x30001;
            case 3:
                TaUtil_DoOpen(target >> 8, target & 0xFF, 1);
                return 0x40000;
            case 4:
                if (SzDuel_GetUnitOpenRate(other >> 8, other & 0xFF) == 0xFF) {
                    res->kind = 0x66;
                    res->value = 1;
                    res->pos = other;
                    res->extra = 0;
                    return 0x50001;
                }
                return 0x40000;
            case 5:
                res->kind = 0x65;
                res->value = 0;
                res->pos = (x << 8) | y;
                res->extra = 2;
                return 0x70001;
            }
            return 0;
        }
        if ((target = Ta_IsActiveTrapB(Ta_GetCurrentSide(x, y), 0x11)) >= 0 && (*info >> 8) == 0x32) {
            if ((other = Ta_IsActiveTrapB(0, 0x2E)) < 0) {
                switch (phase) {
                case 1:
                    return (phase + 1) << 16;
                case 2:
                    res->kind = 0x65;
                    res->value = 0;
                    res->pos = (x << 8) | y;
                    res->extra = 0;
                    return 0x30001;
                case 3:
                    TaUtil_DoOpen(target >> 8, target & 0xFF, 1);
                    return 0x40000;
                default:
                    if (SzDuel_GetUnitOpenRate(target >> 8, target & 0xFF) == 0xFF) {
                        res->kind = 0x33;
                        res->value = target;
                        res->pos = (x << 8) | y;
                        res->extra = 0;
                        return 1;
                    }
                    return 0x40000;
                }
            }
            switch (phase) {
            case 1:
                return (phase + 1) << 16;
            case 2:
                res->kind = 0x65;
                res->value = 0;
                res->pos = (x << 8) | y;
                res->extra = 0;
                return 0x30001;
            case 3:
                TaUtil_DoOpen(other >> 8, other & 0xFF, 1);
                return 0x40000;
            case 4:
                if (SzDuel_GetUnitOpenRate(other >> 8, other & 0xFF) == 0xFF) {
                    res->kind = 0x66;
                    res->value = 1;
                    res->pos = other;
                    res->extra = 0;
                    return 0x50001;
                }
                return 0x40000;
            case 5:
                res->kind = 0x65;
                res->value = 0;
                res->pos = (x << 8) | y;
                res->extra = 2;
                return 0x70001;
            }
            return 0;
        }
        res->kind = 0x65;
        res->value = 0;
        res->pos = (x << 8) | y;
        res->extra = 1;
        return 0x70001;
    }
    return Ta_Do_Magic(x, y, res, tail, phase, info);
}

#define MIN_00252EC0(a, b) ((a) < (b) ? (a) : (b))
#define MAX_00252EC0(a, b) ((a) > (b) ? (a) : (b))

typedef struct Result_00252EC0 {
    s32 kind;
    s32 value;
    s32 pos;
    s32 extra;
} Result_00252EC0;

/* Runs the magic card on square (x, y) in `phase`: its targets, effect and destruction, into `info`. */
s32 Ta_Do_Magic(s32 x, s32 y, void *arg2, u8 *tail, s32 phase, u32 *info) {
    RULE_PS2_DECL(extern void Ta_DelUnit(s32, s32);)
    extern s32 SzDuel_GetUnitCardNo(s32, s32);
    RULE_PS2_DECL(extern s32 SzDuel_GetGraveCount(s32);)
    Result_00252EC0 *res = arg2;
    s32 list[49];
    s32 got[3];
    s32 owner;
    u32 code;
    s32 i;
    s32 j;
    s32 n;
    s32 pos;
    s32 total;
    s32 side;
    s32 kind;
    s32 pick;
    s32 base;
    u32 amount;
    u32 r;

    for (i = 0; i < 49; i++) {
        list[i] = -1;
    }
    owner = Ta_GetCurrentSide(x, y);
    code = *info;
    switch (code >> 8) {
    case 0x17:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0;
        res->value = 0;
        res->pos = r;
        res->extra = (u16)info[1];
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
            return 1;
        }
        return 1;
    case 0x14:
        res->kind = 1;
        res->value = Ta_GetCurrentSide(x, y) | 0x20000;
        res->pos = SzDuel_GetUnitLoc(x, y);
        res->extra = 999;
        side = 2;
        switch ((*info >> 6) & 3) {
        case 3:
            break;
        case 1:
            side = (Ta_GetCurrentSide(x, y) != 0) ? 1 : 0;
            break;
        case 2:
            side = (Ta_GetCurrentSide(x, y) == 0) ? 1 : 0;
            break;
        default:
            Ta_DelUnit(x, y);
            return 0;
        }
        total = 0;
        switch (*info & 0x3F) {
        case 0x1D:
            if (side == 2) {
                total += TaUtil_GetGraveCardNum(0, 0);
                total += TaUtil_GetGraveCardNum(1, 0);
            } else {
                total += TaUtil_GetGraveCardNum(side, 0);
            }
            if (total == 0) {
                Ta_DelUnit(x, y);
                return 0;
            } else {
                n = 1;
            }
            break;
        case 0x1E:
            if (side == 2) {
                total += TaUtil_GetGraveCardNum(0, 1);
                total += TaUtil_GetGraveCardNum(1, 1);
                total += TaUtil_GetGraveCardNum(0, 2);
                total += TaUtil_GetGraveCardNum(1, 2);
                total += TaUtil_GetGraveCardNum(0, 3);
                total += TaUtil_GetGraveCardNum(1, 3);
                total += TaUtil_GetGraveCardNum(0, 4);
                total += TaUtil_GetGraveCardNum(1, 4);
                total += TaUtil_GetGraveCardNum(0, 5);
                total += TaUtil_GetGraveCardNum(1, 5);
            } else {
                total += TaUtil_GetGraveCardNum(side, 1);
                total += TaUtil_GetGraveCardNum(side, 2);
                total += TaUtil_GetGraveCardNum(side, 3);
                total += TaUtil_GetGraveCardNum(side, 4);
                total += TaUtil_GetGraveCardNum(side, 5);
            }
            if (total == 0) {
                Ta_DelUnit(x, y);
                return 0;
            } else {
                n = 2;
            }
            break;
        case 0x1F:
            if (side == 2) {
                total += SzDuel_GetGraveCount(0);
                total += SzDuel_GetGraveCount(1);
            } else {
                total += SzDuel_GetGraveCount(side);
            }
            if (total == 0) {
                Ta_DelUnit(x, y);
                return 0;
            } else {
                n = 0;
            }
            break;
        default:
            Ta_DelUnit(x, y);
            return 0;
        }
        tail[0] = 0;
        tail[1] = (side << 4) | n;
        Ta_DelUnit(x, y);
        return 2;
    case 2:
        n = 0;
        pos = SzDuel_GetUnitLoc(x, y);
        for (i = 0; i < 7; i++) {
            for (j = 0; j < 7; j++) {
                if ((MAX_00252EC0(i, pos & 0xFF) - MIN_00252EC0(i, pos & 0xFF)) + (MAX_00252EC0(j, pos >> 8) - MIN_00252EC0(j, pos >> 8)) <= (info[1] >> 16)) {
                    list[n++] = (j << 8) | i;
                }
            }
        }
        switch ((u16)info[1]) {
        case 8:
            res->kind = 2;
            res->value = pos;
            res->pos = info[1] >> 16;
            res->extra = (u16)info[1];
            break;
        default:
            res->kind = 2;
            res->value = pos;
            res->pos = info[1] >> 16;
            res->extra = (u16)info[1];
            break;
        }
        Ta_DelUnit(x, y);
        return 1;
    case 0x48:
        n = 0;
        pos = SzDuel_GetUnitLoc(x, y);
        for (i = 0; i < 49; i++) {
            list[i] = -1;
        }
        for (i = 0; i < 7; i++) {
            for (j = 0; j < 7; j++) {
                if (SzDuel_GetField(i, j) == 8) {
                    list[n++] = (j << 8) | i;
                }
            }
        }
        if (n == 0) {
            Ta_DelUnit(x, y);
            return 0;
        }
        pick = list[func_0019A5C8() % n];
        if (pick < 0) {
            pick = 0;
        }
        res->kind = 3;
        res->value = pick;
        res->pos = pos;
        res->extra = 0;
        Ta_DelUnit(x, y);
        return 1;
    case 4:
        switch (info[1] >> 16) {
        case 0x12:
            pos = SzDuel_GetUnitLoc(x, y);
            code = *info;
            code = SearchUnitByRange(pos & 0xFF, pos >> 8, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0x12);
            code = ConvUnitIDtoFlagList_OFF(code, x, y);
            code = ConvUnitIDtoFlagList_OFF(code, x, 0);
            code = ConvUnitIDtoFlagList_OFF(code, (x == 0) ? 1 : 0, 0);
            switch (SzDuel_GetUnitCardNo(x, y)) {
            case 0x2BC:
                res->kind = 5;
                res->value = pos;
                res->pos = code;
                res->extra = owner | (Ta_GetCurrentSide(x, y) << 16);
                Ta_DelUnit(x, y);
                return 1;
            case 0x2BE:
                res->kind = 7;
                res->value = pos;
                res->pos = code;
                res->extra = owner | (Ta_GetCurrentSide(x, y) << 16);
                Ta_DelUnit(x, y);
                return (Ta_GetUnitNumFrom22bitFlagList(code) == 0) ? 0 : 1;
            default:
                Ta_DelUnit(x, y);
                return 0;
            }
        case 0x13:
            res->kind = 0x19;
            res->value = 0;
            res->pos = 0;
            res->extra = owner;
            Ta_SetEffectObjByField(res, list);
            Ta_DelUnit(x, y);
            return 1;
        case 0:
            r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
            switch (SzDuel_GetUnitCardNo(x, y)) {
            case 0x2BB:
                res->kind = 4;
                res->value = Ta_GetCurrentSide(x, y);
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2BD:
                res->kind = 6;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2D1:
                res->kind = 0x10;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2D2:
                res->kind = 0x11;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2D8:
                res->kind = 0x12;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2D9:
                res->kind = 0x13;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2DA:
                res->kind = 0x14;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            case 0x2D7:
                res->kind = 0x17;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            default:
                res->kind = 0x15;
                res->value = 0;
                res->pos = r;
                res->extra = 0;
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            }
        default:
            Ta_DelUnit(x, y);
            return 0;
        }
    case 0xD:
        amount = ((info[1] >> 16) << 16) | (info[1] & 0xFFFF);
        if ((code & 0x3F) == 0x32) {
            amount = ((info[1] >> 16) << 16) | ((info[1] & 0xFFFF) * Ta_GetUnitNum((Ta_GetCurrentSide(x, y) == 0) ? 1 : 0, 3));
        }
        if ((amount & 0xFFFF) == 0) {
            Ta_DelUnit(x, y);
            return 0;
        }
        switch ((*info >> 6) & 3) {
        case 1:
            res->kind = 8;
            res->value = 0;
            res->pos = Ta_GetEffectOwnerSide(Ta_GetCurrentSide(x, y), (*info >> 6) & 3);
            res->extra = amount;
            Ta_DelUnit(x, y);
            return 1;
        case 2:
            res->kind = 9;
            res->value = SzDuel_GetUnitLoc(x, y);
            res->pos = Ta_GetEffectOwnerSide(Ta_GetCurrentSide(x, y), (*info >> 6) & 3);
            res->extra = amount;
            Ta_DelUnit(x, y);
            return 1;
        default:
            Ta_DelUnit(x, y);
            return 0;
        }
    case 0x49:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0xC;
        res->value = 0;
        res->pos = r;
        res->extra = (u16)info[1];
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x18:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0xD;
        res->value = 4;
        res->pos = r;
        res->extra = (u16)info[1];
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x1D:
        res->kind = 0xE;
        res->value = 0;
        if (Ta_GetCurrentSide(x, y) == 0) {
            pick = 1;
        } else {
            pick = 0;
        }
        res->pos = pick;
        res->extra = 0;
        Ta_DelUnit(x, y);
        return 1;
    case 0x1E:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0xF;
        res->value = 0;
        res->pos = r;
        res->extra = 0;
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x1F:
        if (Ta_SearchUncTypeNaturalEffectUserNum(0x39) > 0) {
            Ta_DelUnit(x, y);
            return 0;
        }
        code = *info;
        switch (code & 0x3F) {
        case 0x21:
            r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
            res->kind = 0x1A;
            res->value = owner;
            res->pos = r;
            res->extra = 0xFFFE;
            Ta_DelUnit(x, y);
            if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                res->kind = 0xFE;
                res->value = 0;
                res->pos = 0xFFFF;
                res->extra = 0x10;
            }
            return 1;
        case 0x33:
            r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), 2, 0x34, 0xE), x, y), owner);
            res->kind = 0x1A;
            res->value = owner;
            res->pos = r;
            res->extra = 0;
            tail[0] = 1;
            if (Ta_GetCurrentSide(x, y) == 0) {
                pick = 1;
            } else {
                pick = 0;
            }
            tail[1] = pick << 4;
            Ta_DelUnit(x, y);
            if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                res->kind = 0xFE;
                res->value = 0;
                res->pos = 0xFFFF;
                res->extra = 0x10;
                return 1;
            }
            return 2;
        default:
            Ta_DelUnit(x, y);
            return 0;
        }
    case 0x20:
        base = ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), 3, 0x36, 0xE), x, y);
        res->kind = 0x1C;
        res->value = Ta_GetCurrentSide(x, y);
        res->pos = base;
        res->extra = 0;
        Ta_DelUnit(x, y);
        return 1;
    case 0x12:
        {
            u32 R12;
            u32 C12;
            s32 K12;

            switch (SzDuel_GetUnitCardNo(x, y)) {
            case 0x2E3:
                K12 = 0x5A;
                break;
            case 0x2E4:
                K12 = 0x5C;
                break;
            default:
                K12 = 0x1D;
                break;
            }
            C12 = *info;
            R12 = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (C12 >> 6) & 3, C12 & 0x3F, 0xE), x, y), owner);
            res->kind = K12;
            res->value = 1;
            res->pos = R12;
            res->extra = (u16)info[1];
            Ta_DelUnit(x, y);
            if (Ta_GetUnitNumFrom22bitFlagList(R12) == 0) {
                res->kind = 0xFE;
                res->value = 0;
                res->pos = 0xFFFF;
                res->extra = 0x10;
            }
            return 1;
        }
    case 0x21:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0x5B;
        res->value = 0;
        res->pos = r;
        res->extra = 0;
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x22:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0x1D;
        res->value = 0;
        res->pos = r;
        res->extra = (u16)info[1];
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x23:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0xD;
        res->value = 5;
        res->pos = r;
        res->extra = (u16)info[1];
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x36:
        r = Ta_RemoveObjFromFlagLst2(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), owner);
        res->kind = 0x42;
        res->value = 0x36;
        res->pos = r;
        res->extra = (u16)info[1];
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x24:
        r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
        res->kind = 0x1E;
        res->value = 0;
        res->pos = r;
        res->extra = Ta_GetCurrentSide(x, y);
        Ta_DelUnit(x, y);
        if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
            res->kind = 0xFE;
            res->value = 0;
            res->pos = 0xFFFF;
            res->extra = 0x10;
        }
        return 1;
    case 0x25:
        switch (info[1] >> 16) {
        case 0x21:
            r = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(ConvUnitIDtoFlagList_OFF(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), 0, 0), 1, 0), owner);
            res->kind = 0x20;
            res->value = 0;
            res->pos = r;
            res->extra = 0;
            Ta_DelUnit(x, y);
            if (Ta_GetUnitNumFrom22bitFlagList(r) == 0) {
                res->kind = 0xFE;
                res->value = 0;
                res->pos = 0xFFFF;
                res->extra = 0x10;
            }
            return 1;
        default:
            {
                u32 R25;
                s32 V25;
                s32 I25;
                s32 P25;

                if ((code & 0x3F) == 0x22) {
                    R25 = ConvUnitIDtoFlagList(0, owner, 0);
                } else {
                    R25 = Ta_RemoveObjFromFlagLst2(ConvUnitIDtoFlagList_OFF(SearchUnitByRange(0, 0, Ta_GetCurrentSide(x, y), (code >> 6) & 3, code & 0x3F, 0xE), x, y), owner);
                }
                P25 = SzDuel_GetUnitLoc(x, y);
                for (I25 = 0; I25 < Ta_GetUnitNumFrom22bitFlagList(R25); I25++) {
                    V25 = Ta_GetUnitOwnerIDFromLstCount(R25, I25);
                    res->kind = 0x1F;
                    res->value = V25;
                    res->pos = R25;
                    res->extra = P25;
                }
                Ta_DelUnit(x, y);
                if (Ta_GetUnitNumFrom22bitFlagList(R25) == 0) {
                    res->kind = 0xFE;
                    res->value = 0;
                    res->pos = 0xFFFF;
                    res->extra = 0x10;
                }
                return 1;
            }
        }
    case 0x26:
        res->kind = 0x21;
        res->value = 0;
        res->pos = Ta_GetCurrentSide(x, y);
        res->extra = 0;
        Ta_DelUnit(x, y);
        return 1;
    case 0x27:
        res->kind = 0x22;
        if (Ta_GetCurrentSide(x, y) == 0) {
            pick = 1;
        } else {
            pick = 0;
        }
        res->value = pick;
        res->pos = Ta_GetCurrentSide(x, y);
        res->extra = SzDuel_GetSummonPower((Ta_GetCurrentSide(x, y) == 0) ? 1 : 0);
        Ta_DelUnit(x, y);
        return 1;
    case 0x28:
        res->kind = 0x23;
        res->value = owner;
        res->pos = 0;
        res->extra = 0;
        Ta_DelUnit(x, y);
        return 1;
    case 0x32:
        Ta_GetCeremSacrifice(got, info[1]);
        if (got[0] < 0 || got[1] < 0 || got[2] < 0) {
            Ta_DelUnit(x, y);
            return 0;
        }
        pick = Ta_GetSacrificeUnit(got, Ta_GetCurrentSide(x, y));
        if (pick < 0) {
            Ta_DelUnit(x, y);
            return 0;
        }
        res->kind = 0x38;
        res->value = pick;
        res->pos = info[1];
        res->extra = (Ta_GetCurrentSide(x, y) << 16) | SzDuel_GetUnitLoc(x, y);
        Ta_DelUnit(x, y);
        return 1;
    default:
        Ta_DelUnit(x, y);
        return 0;
    }
}

/* The units side `nSide` gives up for a summon, into `Buf`. */
s32 Ta_GetSacrificeUnit(s32 *Buf, s32 nSide) {
    s32 ids[6];
    s32 scores[6];
    s32 key[3];
    s32 i;
    s32 j;
    s32 count;
    s32 code;
    s32 *p;
    s32 best;
    s32 value;
    s32 k;
    s32 lowest;

    key[2] = -1;
    key[1] = -1;
    key[0] = -1;
    for (i = 0; i < 6; i++) {
        scores[i] = -1;
        ids[i] = -1;
    }
    for (i = 0; i < 6; i++) {
        switch (i) {
        case 0:
            key[0] = Buf[0];
            key[1] = Buf[1];
            key[2] = Buf[2];
            break;
        case 1:
            key[0] = Buf[0];
            key[1] = Buf[2];
            key[2] = Buf[1];
            break;
        case 2:
            key[0] = Buf[1];
            key[1] = Buf[0];
            key[2] = Buf[2];
            break;
        case 3:
            key[0] = Buf[1];
            key[1] = Buf[2];
            key[2] = Buf[0];
            break;
        case 4:
            key[0] = Buf[2];
            key[1] = Buf[0];
            key[2] = Buf[1];
            break;
        case 5:
            key[0] = Buf[2];
            key[1] = Buf[1];
            key[2] = Buf[0];
            break;
        default:
            key[0] = Buf[0];
            key[1] = Buf[1];
            key[2] = Buf[2];
            break;
        }
        if ((ids[i] = Ta_GetScrificeOrder(key, nSide)) >= 0) {
            scores[i] = 0;
            count = Ta_GetUnitNumFrom22bitFlagList(ids[i]);
            if (count == 3) {
                for (j = 0; j < count; j++) {
                    code = Ta_GetUnitOwnerIDFromLstCount(ids[i], j);
                    scores[i] += Ta_GetAPPlusDP(code >> 8, code & 0xFF);
                }
            } else {
                scores[i] = -1;
            }
        }
    }
    best = 0xFF;
    lowest = 0xFFFF;
    for (k = 5, p = &scores[5]; k >= 0; k--) {
        value = *p;
        if (value >= 0 && value <= lowest) {
            lowest = value;
            best = k;
        }
        p--;
    }
    if (best == 0xFF) {
        return -1;
    }
    return ids[best];
}

/* The order in which side `nSide`'s units are given up for a summon, into `Work`. */
s32 Ta_GetScrificeOrder(void *Work, s32 nSide) {
    s32 result;
    s32 *src;
    s32 selections[3];
    s32 *selection;
    u32 selector;
    s32 i;
    s32 j;
    s32 mask;
    s32 card;
    s32 count;

    selection = selections;
    selector = nSide;
    src = Work;
    i = 0;
    result = 0;
    do {
        if ((mask = SearchUnitByRange(0, 0, selector, 1, *src, 14)) > 0) {
            for (j = 0; j < Ta_GetUnitNumFrom22bitFlagList(result); j++) {
                card = Ta_GetUnitOwnerIDFromLstCount(result, j);
                if (Ta_GetAgreeOwnerIDon22bitFlagLst(card, mask) != 0) {
                    mask = ConvUnitIDtoFlagList_OFF(mask, card >> 8, card & 0xFF);
                }
            }
            count = Ta_GetMinimumParamUnitFromFlagList(mask);
            if (count > 0) {
                if ((*selection = Ta_GetMinimumOrderUnitFromFlagList(count)) >= 0) {
                    result = ConvUnitIDtoFlagList(result, *selection >> 8, *selection & 0xFF);
                }
            }
        }
        i++;
        src++;
        selection++;
    } while (i < 3);
    if (Ta_GetUnitNumFrom22bitFlagList(result) != 3) {
        return -1;
    }
    return result;
}

/* The units a ritual (ceremony) gives up, into `Buf`. */
void Ta_GetCeremSacrifice(s32 *Buf, s32 Obj) {
    Buf[2] = -1;
    Buf[1] = -1;
    Buf[0] = -1;
    switch (Obj) {
    case 0xBD:
        Buf[0] = 0x07D00039;
        Buf[1] = 0x07D00039;
        Buf[2] = 0x07D00039;
        break;
    case 0xD:
        Buf[0] = 4;
        Buf[1] = 0;
        Buf[2] = 0x11;
        break;
    case 0x91:
        Buf[0] = 0x63001C;
        Buf[1] = 0x023D001C;
        Buf[2] = 0x0216001C;
        break;
    case 0x8F:
        Buf[0] = 0x9B001C;
        Buf[1] = 0x05DC0025;
        Buf[2] = 0x05DC0025;
        break;
    case 0x151:
        Buf[0] = 0x012C001C;
        Buf[1] = 7;
        Buf[2] = 7;
        break;
    case 0xF8:
        Buf[0] = 0xF9001C;
        Buf[1] = 5;
        Buf[2] = 5;
        break;
    case 0x152:
        Buf[0] = 0x0149001C;
        Buf[1] = 0x0121001C;
        Buf[2] = 7;
        break;
    case 0x2:
        Buf[0] = 0x1C;
        Buf[1] = 0x1C;
        Buf[2] = 0x1C;
        break;
    case 0xC3:
        Buf[0] = 0x0236001C;
        Buf[1] = 6;
        Buf[2] = 3;
        break;
    case 0x93:
        Buf[0] = 0xD2001C;
        Buf[1] = 0x0150001C;
        Buf[2] = 0x0295001C;
        break;
    case 0xDC:
        Buf[0] = 0x0279001C;
        Buf[1] = 4;
        Buf[2] = 4;
        break;
    case 0x87:
        Buf[0] = 0x23001C;
        Buf[1] = 3;
        Buf[2] = 3;
        break;
    case 0xA:
        Buf[0] = 0x5001C;
        Buf[1] = 0x0125001C;
        Buf[2] = 0x6001C;
        break;
    case 0xB:
        Buf[0] = 0x8001C;
        Buf[1] = 3;
        Buf[2] = 6;
        break;
    case 0x254:
        Buf[0] = 0x0248001C;
        Buf[1] = 0x10;
        Buf[2] = 0x10;
        break;
    case 0x4D:
        Buf[0] = 0x0131001C;
        Buf[1] = 1;
        Buf[2] = 1;
        break;
    case 0x160:
        Buf[0] = 0x014A001C;
        Buf[1] = 0x03E80025;
        Buf[2] = 0x03E80025;
        break;
    case 0x161:
        Buf[0] = 0xAD001C;
        Buf[1] = 0xE;
        Buf[2] = 0xE;
        break;
    case 0x1A6:
        Buf[0] = 0x018E001C;
        Buf[1] = 9;
        Buf[2] = 9;
        break;
    case 0x94:
        Buf[0] = 0x92001C;
        Buf[1] = 3;
        Buf[2] = 3;
        break;
    case 0x4C:
        Buf[0] = 0x029B001C;
        Buf[1] = 0xCC001C;
        Buf[2] = 0x4F001C;
        break;
    case 0x80:
        Buf[0] = 2;
        Buf[1] = 0xE;
        Buf[2] = 9;
        break;
    case 0x1D8:
        Buf[0] = 0x0214001C;
        Buf[1] = 0xC;
        Buf[2] = 0xC;
        break;
    case 0x4E:
        Buf[0] = 0x3C001C;
        Buf[1] = 0x05DC0025;
        Buf[2] = 0x05DC0025;
        break;
    default:
        Buf[0] = -1;
        Buf[1] = -1;
        Buf[2] = -1;
        break;
    }
}

/* Runs the effect script of effect `eInfo` (with work area `pTemp`) step `ID`; returns when it has finished. */
s32 Ta_Manage_Effect(u32 *eInfo, u16 *pTemp, s32 ID) {
    RULE_PS2_DECL(extern void SzDuel_SetUnitStatus(s32, s32, s32, s32);)
    extern s32 Ta_Eff_002();
    extern s32 Ta_Eff_009_DirectDamage();
    extern s32 Ta_Eff_032();
    extern s32 Ta_Eff_035();
    extern s32 Ta_Eff_017_BLESSING();
    extern s32 Ta_Eff_064();
    extern s32 Ta_Eff_044();
    extern s32 Ta_Eff_046();
    extern s32 Ta_Eff_058_Hourglass_of_Life();
    extern s32 Ta_Eff_109();
    extern s32 Ta_Eff_066();
    extern s32 Ta_Eff_BTL_000_Atk_Leader();
    extern s32 Ta_Eff_BTL_001();
    s32 temp_v0;
    s32 i;
    s32 var_s1;

    if ((eInfo == NULL) || (pTemp == NULL)) {
        return 0;
    }
    temp_v0 = *eInfo & 0x7FFF;
    var_s1 = 0;
    switch (temp_v0) {
    case 0x0:
        var_s1 = Ta_Eff_000_SetSpellbind(eInfo, pTemp, ID);
        break;
    case 0x1:
        var_s1 = Ta_Eff_001_Revive(eInfo, pTemp, ID);
        break;
    case 0x2:
        var_s1 = Ta_Eff_002(eInfo, pTemp, ID);
        break;
    case 0x3:
        var_s1 = Ta_Eff_003B(eInfo, pTemp, ID);
        break;
    case 0x4:
        var_s1 = Ta_Eff_004(eInfo, pTemp, ID);
        break;
    case 0x5:
        var_s1 = Ta_Eff_005(eInfo, pTemp, ID);
        break;
    case 0x6:
        var_s1 = Ta_Eff_006(eInfo, pTemp, ID);
        break;
    case 0x7:
        var_s1 = Ta_Eff_007(eInfo, pTemp, ID);
        break;
    case 0x8:
        var_s1 = Ta_Eff_008_Heal(eInfo, pTemp, ID);
        break;
    case 0x9:
        var_s1 = Ta_Eff_009_DirectDamage(eInfo, pTemp, ID);
        break;
    case 0xC:
        var_s1 = Ta_Eff_012(eInfo, pTemp, ID);
        break;
    case 0xD:
        var_s1 = Ta_Eff_013_FlipCards(eInfo, pTemp, ID);
        break;
    case 0xE:
        var_s1 = Ta_Eff_014(eInfo, pTemp, ID);
        break;
    case 0xF:
        var_s1 = Ta_Eff_015(eInfo, pTemp, ID);
        break;
    case 0x10:
        var_s1 = Ta_Eff_016(eInfo, pTemp, ID);
        break;
    case 0x11:
        var_s1 = Ta_Eff_017_A(eInfo, pTemp, ID);
        break;
    case 0x12:
        var_s1 = Ta_Eff_018(eInfo, pTemp, ID);
        break;
    case 0x13:
        var_s1 = Ta_Eff_019(eInfo, pTemp, ID);
        break;
    case 0x14:
        var_s1 = Ta_Eff_020((s32) eInfo, pTemp, ID);
        break;
    case 0x15:
        var_s1 = Ta_Eff_021_Destroy(eInfo, pTemp, ID);
        break;
    case 0x17:
        var_s1 = Ta_Eff_023(eInfo, pTemp, ID);
        break;
    case 0x19:
        var_s1 = Ta_Eff_025(eInfo, pTemp, ID);
        break;
    case 0x1A:
        var_s1 = Ta_Eff_026(eInfo, pTemp, ID);
        break;
    case 0x1C:
        var_s1 = Ta_Eff_028(eInfo, pTemp, ID);
        break;
    case 0x1D:
        var_s1 = Ta_Eff_029_BuffStats(eInfo, pTemp, ID);
        break;
    case 0x5B:
        var_s1 = Ta_Eff_029_CNG_BuffStats(eInfo, pTemp, ID);
        break;
    case 0x1E:
        var_s1 = Ta_Eff_030(eInfo, pTemp, ID);
        break;
    case 0x1F:
        var_s1 = Ta_Eff_031(eInfo, pTemp, ID);
        break;
    case 0x20:
        var_s1 = Ta_Eff_032(eInfo, pTemp, ID);
        break;
    case 0x21:
        var_s1 = Ta_Eff_033(eInfo, pTemp, ID);
        break;
    case 0x22:
        var_s1 = Ta_Eff_034(eInfo, pTemp, ID);
        break;
    case 0x23:
        var_s1 = Ta_Eff_035(RULE_ADDRESS(eInfo), pTemp, ID);
        break;
    case 0x5A:
        var_s1 = Ta_Eff_017_BLESSING(eInfo, pTemp, ID);
        break;
    case 0x5C:
        var_s1 = Ta_Eff_006_WIND(eInfo, pTemp, ID);
        break;
    case 0x5D:
        var_s1 = Ta_Eff_BTL_000_Atk_Leader(eInfo, pTemp, ID);
        break;
    case 0x24:
        var_s1 = Ta_Eff_036(eInfo, pTemp, ID);
        break;
    case 0x25:
        var_s1 = Ta_Eff_037(eInfo, pTemp, ID);
        break;
    case 0x5E:
        var_s1 = Ta_Eff_BTL_001(eInfo, pTemp, ID);
        break;
    case 0x5F:
        var_s1 = Ta_Eff_BTL_002(eInfo, pTemp, ID);
        break;
    case 0x2B:
        var_s1 = Ta_Eff_100(eInfo, pTemp, ID);
        break;
    case 0x2C:
        var_s1 = Ta_Eff_044(eInfo, pTemp, ID);
        break;
    case 0x2D:
        var_s1 = Ta_Eff_045(eInfo, pTemp, ID);
        break;
    case 0x2E:
        var_s1 = Ta_Eff_046(eInfo, pTemp, ID);
        break;
    case 0x33:
        var_s1 = Ta_Eff_051(eInfo, pTemp, ID);
        break;
    case 0x36:
        var_s1 = Ta_Eff_054_MirrorWall(eInfo, pTemp, ID);
        break;
    case 0x38:
        var_s1 = Ta_Eff_056(eInfo, pTemp, ID);
        break;
    case 0x39:
        var_s1 = Ta_Eff_057_ReduceAPDP(eInfo, pTemp, ID);
        break;
    case 0x3A:
        var_s1 = Ta_Eff_058_Hourglass_of_Life(eInfo, pTemp, ID);
        break;
    case 0x3B:
        var_s1 = Ta_Eff_059_Lose_own_Lp(eInfo, pTemp, ID);
        break;
    case 0x3C:
        var_s1 = Ta_Eff_060(eInfo, pTemp, ID);
        break;
    case 0x3F:
        var_s1 = Ta_Eff_063(eInfo, pTemp, ID);
        break;
    case 0x40:
        var_s1 = Ta_Eff_064(eInfo, pTemp, ID);
        break;
    case 0x41:
        var_s1 = Ta_Eff_065_Gain_Summon_power(eInfo, pTemp, ID);
        break;
    case 0x42:
        var_s1 = Ta_Eff_066(eInfo, pTemp, ID);
        break;
    case 0x43:
        var_s1 = Ta_Eff_067(eInfo, pTemp, ID);
        break;
    case 0x46:
        var_s1 = Ta_Eff_070(eInfo, pTemp, ID);
        break;
    case 0x47:
        var_s1 = Ta_Eff_071(eInfo, pTemp, ID);
        break;
    case 0x48:
        var_s1 = Ta_Eff_072(eInfo, pTemp, ID);
        break;
    case 0x64:
        var_s1 = Ta_Eff_100(eInfo, pTemp, ID);
        break;
    case 0x65:
        var_s1 = Ta_Eff_101_ActivateSpell(eInfo, pTemp, ID);
        break;
    case 0x66:
        var_s1 = Ta_Eff_102(eInfo, pTemp, ID);
        break;
    case 0x6D:
        var_s1 = Ta_Eff_109(eInfo, pTemp, ID);
        break;
    case 0x70:
        var_s1 = Ta_Eff_112(eInfo, pTemp, ID);
        break;
    case 0x71:
        var_s1 = Ta_Eff_113(eInfo, pTemp, ID);
        break;
    case 0x72:
        var_s1 = Ta_Eff_114(eInfo, pTemp, ID);
        break;
    case 0x96:
        var_s1 = Ta_Eff_Hand_Dest(eInfo, pTemp, ID);
        break;
    case 0xFF:
        var_s1 = Ta_Eff_ETC(eInfo, pTemp, ID);
        break;
    case 0xFE:
        var_s1 = Ta_Eff_WAIT(eInfo, pTemp, ID);
        break;
    case 0x3E7:
        var_s1 = 0;
        break;
    default:
        var_s1 = 0;
        break;
    }
    if (var_s1 == 0) {
        i = 1;
        do {
            if (SzDuel_Kind2Type(SzDuel_GetUnitKind(0, i) >> 5) == 2) {
                if (SzDuel_GetUnitStatus(0, i, 4) != 0) {
                    SzEffect_SetBusyFlag2(i, 0);
                    SzDuel_SetUnitStatus(0, i, 0, 1);
                }
            }
            if ((SzDuel_Kind2Type(SzDuel_GetUnitKind(1, i) >> 5) == 2) && (SzDuel_GetUnitStatus(1, i, 4) != 0)) {
                SzDuel_SetUnitStatus(1, i, 0, 1);
                SzEffect_SetBusyFlag2(i | 0x100, 0);
            }
            i += 1;
        } while (i < 0xB);
    }
    return var_s1;
}

/* Clears an effect script's work area and saves the camera to restore. */
void InitEffectTemp(void *pTemp) {
    f32 *look;
    f32 *cp;
    s32 i;
    u8 *var_a1;

    *(s16 *)((u8 *)pTemp + 0) = 0;
    *(s16 *)((u8 *)pTemp + 2) = 0;
    *(s16 *)((u8 *)pTemp + 4) = 0;
    *(s8 *)((u8 *)pTemp + 0xD4) = 0;
    TaEffect_ClearEffectTemp(pTemp);
    i = 0;
    var_a1 = pTemp;
    do {
        *(u8 *)((u32)pTemp + i + 6) = 0xFF;
        *(s32 *)(var_a1 + 0x20) = 0;
        i += 1;
        var_a1 += 4;
    } while (i < 0x18);
    cp = (f32 *)SzView_GetCP(0);
    look = SzView_GetLook(0);
    *(s32 *)((u8 *)pTemp + 0xD0) = 0;
    *(s32 *)((u8 *)pTemp + 0xCC) = 0;
    *(s8 *)((u8 *)pTemp + 0x100) = 0;
    *(s16 *)((u8 *)pTemp + 0x102) = 0;
    *(f32 *)((u8 *)pTemp + 0xE0) = cp[0];
    *(f32 *)((u8 *)pTemp + 0xE4) = cp[1];
    *(f32 *)((u8 *)pTemp + 0xE8) = cp[2];
    *(f32 *)((u8 *)pTemp + 0xEC) = cp[3];
    *(f32 *)((u8 *)pTemp + 0xF0) = look[0];
    *(f32 *)((u8 *)pTemp + 0xF4) = look[1];
    *(f32 *)((u8 *)pTemp + 0xF8) = look[2];
    *(f32 *)((u8 *)pTemp + 0xFC) = look[3];
}

typedef struct Request_00255A30 {
    s32 id;
    u32 flags;
    u32 value;
    u32 kind;
} Request_00255A30;

/* Starts an effect's animation (its module must be loaded). */
s32 Ta_Do_Effect(void *eInfo, void *Temp) {
    extern s32 SzEffect_Entry(s32, s32, s32, s32, s32);
    Request_00255A30 *req = eInfo;
    s32 ret;

    switch (TaEffect_IsLoadModule2(Temp, req->id)) {
    case 0:
        return -2;
    case -1:
        return -3;
    default:
        ret = SzEffect_Entry(0, req->id, req->kind, req->value, req->flags);
        if (ret < 0) {
            return -1;
        }
        return ret;
    }
}

typedef struct State_00255AC0 {
    u8 padding[0x80];
    u8 flag : 1;
    u8 count : 5;
    u8 flags : 2;
    s16 entries[32];
} State_00255AC0;

/* Loads the effect module of function `nFunc` for an effect script. */
s32 TaEffect_LoadModule(void *Temp, s16 nFunc) {
    RULE_PS2_DECL(extern s32 SzEffect_LoadModule(s32, s16, s32);)
    State_00255AC0 *state = Temp;

#ifdef DOTR_DREAMCAST
    if (SzEffect_LoadModule(0, nFunc, 0, NULL) != 0) {
#else
    if (SzEffect_LoadModule(0, nFunc, 0) != 0) {
#endif
        state->entries[state->count] = nFunc;
        state->count++;
        return 1;
    }
    return -1;
}

typedef struct {
    s8 ready : 1;
    u8 count : 5;
    u8 reserved : 2;
} Flags_00255B50;

typedef struct {
    u8 pad[0x80];
    Flags_00255B50 flags;
    u8 pad81;
    u16 ids[24];
    s8 types[24];
} Data_00255B50;

/* Whether an effect script's module has loaded. */
s32 TaEffect_IsLoadModule(void *Temp) {
    s32 i;
    Data_00255B50 *cursor;
    Data_00255B50 *data;
    u16 id;
    u8 *entry;
    s32 type;

    data = Temp;
    i = 0;
    cursor = data;
    for (; i < data->flags.count; i++) {
        id = cursor->ids[0];
        if (id != 0xFFFF) {
            entry = SzEffect_GetModuleInfo(0, id);
            if (entry != NULL) {
                type = *entry & 7;
                if (type < 2) {
                    if (type == 0) {
                        data->types[i] = 0;
                    } else {
                        return -1;
                    }
                } else {
                    data->types[i] = type;
                }
            }
        }
        cursor = (Data_00255B50 *)((u8 *)cursor + 2);
    }
    data->flags.ready = 1;
    return 1;
}

typedef struct Slots_00255C30 {
    u8 pad[0x82];
    u16 ids[24];
} Slots_00255C30;

/* Whether the effect module of function `nFunc` has loaded. */
s32 TaEffect_IsLoadModule2(void *Temp, s32 nFunc) {
    s32 state;
    s32 i;
    u8 *entry;
    Slots_00255C30 *slots = Temp;

    if (Temp == NULL) {
        return 0;
    }

    for (i = 0; i < 24; i++) {
        if (nFunc == slots->ids[i]) {
            entry = SzEffect_GetModuleInfo(0, slots->ids[i]);
            if (entry != NULL) {
                state = *entry & 7;
                if (state < 2) {
                    return state == 0 ? 0 : -1;
                }
            }
            return 1;
        }
    }
    return 0;
}

typedef struct {
    u8 padding[0x80];
    s8 active : 1;
    u8 count : 5;
    u8 reserved : 2;
    u8 padding81;
    u16 entries[0x18];
    u8 states[0x18];
} State_00255CD0;

/* Clears an effect script's work area. */
void TaEffect_ClearEffectTemp(void *Temp) {
    State_00255CD0 *state = Temp;
    s32 i;

    state->active = 0;
    state->count = 0;
    for (i = 0; i < 0x18; i++) {
        state->entries[i] = 0xFFFF;
        state->states[i] = 0;
    }
}

/* The standard full-board camera for the turn owner into `pVec`. */
void Ta_GetStdCompleteView(s32 *pVec) {
    if (SzDuel_GetTurnOwner() == 0) {
        pVec[0] = 0x1F4;
        pVec[1] = 0x3FFF;
        pVec[2] = 0x17FF;
        pVec[3] = 0;
    } else {
        pVec[0] = 0x1F4;
        pVec[1] = 0xBFFF;
        pVec[2] = 0x17FF;
        pVec[3] = 0;
    }
}

typedef struct Config_00255DB0 {
    s32 value;
    s32 flags;
    s32 limit;
    s32 reserved;
} Config_00255DB0;

/* The standard top-down camera into `pVec`. */
void Ta_GetStdTopDownView(void *pVec) {
    Config_00255DB0 *config = pVec;

    if (SzDuel_GetTurnOwner() == 0) {
        config->value = 0x1F4;
        config->flags = 0x3FFF;
        config->limit = 0x4000;
        config->reserved = 0;
    } else {
        config->value = 0x2BC;
        config->flags = 0xBFFF;
        config->limit = 0x4000;
        config->reserved = 0;
    }
}

/* The flat full-board camera into `pVec`. */
void Ta_GetFlatCompleteView(void *pVec) {
    s32 *values = pVec;

    if (SzDuel_GetTurnOwner() == 0) {
        values[0] = 0x1F4;
        values[1] = 0x2000;
        values[2] = 0x400;
        values[3] = 0;
    } else {
        values[0] = 0x1F4;
        values[1] = 0xA000;
        values[2] = 0x400;
        values[3] = 0;
    }
}

/* The destiny-draw camera into `pVec`. */
void Ta_GetDestinyView(void *pVec) {
    s32 *values = (s32 *)pVec;

    if (SzDuel_GetTurnOwner() == 0) {
        values[0] = 0x7A;
        values[1] = 0x5000;
        values[2] = -0x1000;
        values[3] = 0;
    } else {
        values[0] = 0x7A;
        values[1] = 0xD000;
        values[2] = -0x1000;
        values[3] = 0;
    }
}

/* The standard camera focused on square `nForcus` into `pVec`. */
void Ta_GetStdFocusView(void *pVec, s32 nForcus) {
    s32 *data = pVec;

    if (SzDuel_GetTurnOwner() == 0) {
        data[0] = nForcus;
        data[1] = 0x3FFF;
        data[2] = 0x1000;
        data[3] = 0;
    } else {
        data[0] = nForcus;
        data[1] = 0xBFFF;
        data[2] = 0x1000;
        data[3] = 0;
    }
}

typedef struct {
    s32 f0;
    s32 f4;
    s32 f8;
    s32 fC;
} Block_00255F70;

/* The second focused camera on square `nForcus` into `pVec`. */
void Ta_GetStdFocusView2(void *pVec, s32 nForcus) {
    if (SzDuel_GetTurnOwner() == 0) {
        ((Block_00255F70 *)pVec)->f0 = nForcus;
        ((Block_00255F70 *)pVec)->f4 = 0x4FFF;
        ((Block_00255F70 *)pVec)->f8 = 0x1800;
        ((Block_00255F70 *)pVec)->fC = 0;
    } else {
        ((Block_00255F70 *)pVec)->f0 = nForcus;
        ((Block_00255F70 *)pVec)->f4 = 0xCFFF;
        ((Block_00255F70 *)pVec)->f8 = 0x1800;
        ((Block_00255F70 *)pVec)->fC = 0;
    }
}

/* The top camera into `pVec`. */
void Ta_GetTopView(void *pVec) {
    s32 *values = pVec;

    if (SzDuel_GetTurnOwner() == 0) {
        values[0] = 0xFA;
        values[1] = 0x2000;
        values[2] = -0x1800;
        values[3] = 0;
    } else {
        values[0] = 0xFA;
        values[1] = 0xA000;
        values[2] = -0x1800;
        values[3] = 0;
    }
}

/* The sky camera into `pVec`. */
void Ta_GetSkyView(void *pVec) {
    s32 *values = pVec;

    if (SzDuel_GetTurnOwner() == 0) {
        values[0] = 0x1F4;
        values[1] = 0x6000;
        values[2] = -0x800;
        values[3] = 0;
    } else {
        values[0] = 0x1F4;
        values[1] = 0xE000;
        values[2] = -0x800;
        values[3] = 0;
    }
}

typedef struct Flags_002560C0 {
    s8 ready : 1;
    s8 unused : 7;
} Flags_002560C0;

typedef struct Context_002560C0 {
    s32 unused;
    s32 mode;
    s32 handle;
    s32 option;
} Context_002560C0;

typedef struct State_002560C0 {
    u16 alpha;
    u16 unused2;
    u16 phase;
    u8 handles[0x1A];
    s32 positions[24];
    Flags_002560C0 flags;
    u8 unused81[0x53];
    u8 count;
    u8 unusedD5[0x2B];
    u8 active;
    u8 unused101;
    u16 timer;
} State_002560C0;

/* Effect script 000, step `ID`: its camera, fades and effect module; it curses units, binds units with a spell,
   turns cards face up. (original: Ta_Eff_000) */
s32 Ta_Eff_000_SetSpellbind(void *eInfo, void *Temp, s32 ID) {
    extern s32 TaUtil_GetObjSideNum();
    RULE_PS2_DECL(extern s32 SzDuel_SetUnitSpellRest();)
    s32 effect[4];
    Context_002560C0 *context = eInfo;
    State_002560C0 *state = Temp;
    s32 *effectData = effect;
    s32 i;
    s32 count;
    u8 flags;
    u8 *cursor;
    s32 position;

    effect[0] = 999;
    effect[1] = 0;
    effect[2] = 0;
    effect[3] = 0;
    count = 0;
    flags = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(state);
        Ta_GetUnitNumFrom22bitFlagList(context->handle);
        state->alpha = 0x80;
        Ta_AllUnitFade(context, state, ID, -1, 1, 1);
        TaEffect_LoadModule(state, 500);
        if (Ta_GetUnitNumFrom22bitFlagList(context->handle) == 1) {
            TaView_ReqFocusCamera(0x20, Ta_GetUnitOwnerIDFromLstCount(context->handle, 0), 100, 180);
        } else {
            TaView_ReqStdCompleteView(0x20);
        }
        return 1;
    }

    switch (state->phase) {
    case 0:
        if (state->alpha > 0x30) {
            state->alpha -= 15;
        } else {
            state->alpha = 0x30;
            if (state->timer++ >= 0x30) {
                if (state->flags.ready == 0) {
                    if (TaEffect_IsLoadModule(state) == 1) {
                        state->flags.ready = 1;
                    }
                } else {
                    if (context->option != 0) {
                        SzDuel_OpenMsgPopup(rule_object_side(context->handle), -120, 80, 0x108);
                    } else {
                        SzDuel_OpenMsgPopup(rule_object_side(context->handle), -120, 80, 0x118);
                    }
                    Ta_SetEffectDependOnFlagLst(context, state, effectData, 500);
                    state->phase++;
                }
            }
        }
        if (state->alpha < 0x30) {
            state->alpha = 0x30;
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
        break;
    case 1:
        for (i = 0; i < state->count; i++) {
            if (SzEffect_IsUse(state->handles[i]) == 0) {
                count++;
            }
        }
        if (count >= state->count) {
            SzDuel_CloseMsgPopup();
            for (count = 0, cursor = (u8 *)state; count < state->count; cursor += 4, count++) {
                if (context->mode == 1) {
                    position = *(s32 *)(cursor + 0x20);
                    SzDuel_SetUnitSpellRest(position >> 8, position & 0xFF, 0xFF);
                } else {
                    position = *(s32 *)(cursor + 0x20);
                    Ta_SetUnitCurseRest(position >> 8, position & 0xFF, (u8)context->option);
                    if (context->option != 0) {
                        position = *(s32 *)(cursor + 0x20);
                        SzDuel_SetUnitStatus(position >> 8, position & 0xFF, 0, 1);
                    }
                }
            }
            state->phase++;
            Ta_AllUnitFade(context, state, ID, 1, 0, 1);
        }
        break;
    default:
        state->alpha += 15;
        if (state->alpha > 0x80) {
            state->alpha = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
        if (state->alpha == 0x80) {
            flags = 1;
        }
        break;
    }

    switch (state->active) {
    case 0:
        if (flags & 1) {
            if (state->timer++ > 0x10) {
                state->active++;
                state->timer = 0;
                TaView_RestoreOriginalView(state, 0x20);
            }
        }
        break;
    default:
        if (state->timer++ > 0x20) {
            flags |= 2;
        }
        break;
    }
    if (flags == 3) {
        if (Ta_IsFinishFade() == 1) {
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        }
    }
    return 1;
}

struct jp_6989c {
    int eNO;
    unsigned int dwFrom;
    unsigned int dwTo;
    unsigned int dwPar;
};
struct jp_68cb4 {
    int fLoad : 1;
    unsigned char bModNum : 5;
    unsigned short wModule[24];
    unsigned char bModCond[24];
};
struct jp_69942 {
    unsigned short wCount_1;
    unsigned short wCount_2;
    unsigned short wLvl;
    unsigned char eID[24];
    int ePos[24];
    struct jp_68cb4 eMod;
    unsigned int fObj;
    unsigned int fObj2;
    unsigned char oNum;
    unsigned char unknown_d5[0xb];
    int camDat[8];
    unsigned char bCamLvl;
    unsigned short wCamTime;
    unsigned char unknown_104[0xc];
    int nTasakiEfc[0x10c];
};
#ifdef DOTR_DREAMCAST
#define func_00255AC0_b TaEffect_LoadModule
#define func_00260740_b(a) TaView_ReqStdCompleteView(((u8)(a)))
#define func_00260A70_b(a,b) TaView_RestoreOriginalView((a), ((u8)(b)))
#define func_002614C0_b(a,b,c) TaView_ReqFocusCamera2(((u8)(a)), (b), (c))
#else
extern int func_00255AC0_b(struct jp_69942 *q, int id);
extern void func_00260740_b(unsigned char who);
extern void func_00260A70_b(struct jp_69942 *Temp, unsigned char b);
extern void func_002614C0_b(unsigned char b, int cell, int value);
#endif
#define E002_MIN(a, b) ((a) < (b) ? (a) : (b))
#define E002_MAX(a, b) ((b) < (a) ? (a) : (b))
#define E002_NEAR(x, y) \
    ((E002_MAX(y, (eInfo->dwFrom & 0xFF)) - E002_MIN(y, (eInfo->dwFrom & 0xFF))) \
     + (E002_MAX(x, (eInfo->dwFrom >> 8)) - E002_MIN(x, (eInfo->dwFrom >> 8))) <= eInfo->dwTo)

/* Effect script 002, step `ID`: its camera, fades and effect module. */
int Ta_Eff_002(void *eInfo_v, void *Temp_v, int ID)
{
    struct jp_6989c * eInfo = eInfo_v;
    struct jp_69942 * Temp = Temp_v;
    int stored;
    int Buf[49];
    int tCount;
    struct jp_6989c eCall;
    struct jp_6989c *pCall = &eCall;
    int j;
    int i;
    eCall.eNO = 999;
    eCall.dwFrom = 0;
    eCall.dwTo = 0;
    eCall.dwPar = 0;
    tCount = 0;
    for (j = 0; j < 49; j++) {
        Buf[j] = -1;
    }
    if (ID >= 0) {
        InitEffectTemp(Temp);
        Ta_AllUnitFade2(eInfo, Temp, ID, -1, 1, 3);
        for (j = 0; j < 7; j++) {
            for (i = 0; i < 7; i++) {
                if (E002_NEAR((unsigned)i, (unsigned)j)) {
                    Buf[tCount] = (i << 8) | j;
                    tCount++;
                }
            }
        }
        if (tCount != 1) {
            func_00260740_b(30);
        } else {
            func_002614C0_b(0, Buf[0], 180);
        }
        if (eInfo->dwPar == 8) {
            func_00255AC0_b(Temp, 503);
        } else {
            func_00255AC0_b(Temp, 502);
        }
        return 1;
    }
    switch (Temp->wLvl) {
    case 0:
        if (Ta_IsFinishFade() == 0 || TaEffect_IsLoadModule(Temp) != 1) {
            return 1;
        }
        for (i = 0; i < 49; i++) {
            Buf[i] = -1;
        }
        switch (eInfo->dwTo) {
        case 16:
            for (i = 0; i < 7; i++) {
                Buf[i] = ((eInfo->dwFrom >> 8) << 8) | i;
                tCount++;
            }
            break;
        default:
            for (j = 0; j < 7; j++) {
                for (i = 0; i < 7; i++) {
                    if (E002_NEAR((unsigned)i, (unsigned)j)) {
                        Buf[tCount] = (i << 8) | j;
                        tCount++;
                    }
                }
            }
            break;
        }
        for (i = 0; i < tCount; i++) {
            switch (eInfo->dwPar) {
            case 8:
                if (i == 0) {
                    pCall->eNO = 503;
                    pCall->dwFrom = 1;
                    pCall->dwTo = Buf[i];
                    pCall->dwPar = eInfo->dwPar;
                } else {
                    pCall->eNO = 503;
                    pCall->dwFrom = 0;
                    pCall->dwTo = Buf[i];
                    pCall->dwPar = eInfo->dwPar;
                }
                break;
            default:
                if (i == 0) {
                    if (SzDuel_GetField(Buf[i] & 0xFF, Buf[i] >> 8) != 8) {
                        pCall->eNO = 502;
                        pCall->dwFrom = 1;
                        pCall->dwTo = Buf[i];
                        pCall->dwPar = eInfo->dwPar;
                    }
                } else {
                    if (SzDuel_GetField(Buf[i] & 0xFF, Buf[i] >> 8) != 8) {
                        pCall->eNO = 502;
                        pCall->dwFrom = 0;
                        pCall->dwTo = Buf[i];
                        pCall->dwPar = eInfo->dwPar;
                    }
                }
                break;
            }
            

            stored = Ta_Do_Effect(pCall, Temp);
            if (stored >= 0) {
                Temp->eID[Temp->oNum] = stored;
                Temp->ePos[Temp->oNum] = ((Buf[i] >> 8) << 8) | (Buf[i] & 0xFF);
                Temp->oNum++;
            }
        }
        Temp->wLvl++;
        return 1;
    case 1:
        for (i = 0; i < Temp->oNum; i++) {
            if (SzEffect_IsUse(Temp->eID[i]) != 0) {
                if (SzEffect_GetStatus(Temp->eID[i]) == 2) {
                    if ((Temp->ePos[i] & 0xFFFF) != 0xFFFF) {
                        Temp->ePos[i] = 0xFFFF;
                    }
                }
            } else {
                tCount++;
            }
        }
        if (tCount >= Temp->oNum) {
            Temp->wLvl++;
            func_00260A70_b(Temp, 30);
            Ta_AllUnitFade2(eInfo, Temp, ID, 1, 1, 3);
        }
        return 1;
    default:
        if (Temp->wCamTime++ > 30) {
            if (Ta_IsFinishFade() == 1) {
                SzDuel_CloseMsgPopup();
                return 0;
            }
        }
        break;
    }
    return 1;
}
#undef E002_MIN
#undef E002_MAX
#undef E002_NEAR

typedef struct State_00256AB0 {
    u8 pad0[4];
    u16 state;
    u8 ids[0x1A];
    s32 values[0x2D];
    u8 count;
    u8 padD5[0x2D];
    u16 timer;
} State_00256AB0;

typedef struct Input_00256AB0 {
    s32 unused;
    s32 first;
    s32 second;
} Input_00256AB0;

typedef struct Request_00256AB0 {
    s32 id;
    s32 flags;
    s32 value;
    s32 kind;
} Request_00256AB0;

/* Effect script 003B, step `ID`: its camera, fades and effect module. */
s32 Ta_Eff_003B(void *eInfo, void *Temp, s32 ID) {
    Request_00256AB0 request;
    State_00256AB0 *state = Temp;
    Input_00256AB0 *input = eInfo;
    {
    Request_00256AB0 *p = &request;
    s32 complete;
    s32 i;
    u8 *walk;

    request.id = 999;
    request.flags = 0;
    request.value = 0;
    request.kind = 0;
    complete = 0;

    if (ID >= 0) {
        InitEffectTemp(Temp);
        Ta_AllUnitFade2(eInfo, Temp, ID, -1, 1, 3);
        TaView_ReqStdCompleteView(30);
        TaEffect_LoadModule(Temp, 503);
        TaEffect_LoadModule(Temp, 502);
        return 1;
    } else {
        switch (state->state) {
        case 0: {
            if (state->timer++ > 30) {
              if (TaEffect_IsLoadModule(Temp) == 1) {
                s32 id;
                p->id = 503;
                p->flags = 1;
                p->value = input->second;
                p->kind = 8;
                id = Ta_Do_Effect((s32 *)p, Temp);
                state->ids[state->count] = id;
                if ((s32)id >= 0) {
                    state->values[state->count] = input->second;
                    state->count++;
                }
                p->id = 502;
                p->flags = 0;
                p->value = input->first;
                p->kind = 7;
                id = Ta_Do_Effect((s32 *)p, Temp);
                state->ids[state->count] = id;
                if ((s32)id >= 0) {
                    state->values[state->count] = input->first;
                    state->count++;
                }
                state->state++;
              }
            }
            return 1;
        }
        case 1: {
            i = 0;
            walk = Temp;
            for (; i < state->count; walk += 4, i++) {
                if (SzEffect_IsUse(state->ids[i]) != 0) {
                    if (SzEffect_GetStatus(state->ids[i]) == 2 && *(u16 *)(walk + 0x20) != 0xFFFF) {
                        *(s32 *)(walk + 0x20) = 0xFFFF;
                    }
                } else {
                    complete++;
                }
            }
            if (complete >= state->count) {
                state->state++;
                TaView_RestoreOriginalView(Temp, 30);
                state->timer = 0;
                Ta_AllUnitFade2(eInfo, Temp, ID, 1, 1, 3);
            }
            return 1;
        }
        default: {
            if (state->timer++ > 30 && Ta_IsFinishFade() == 1) {
                return 0;
            }
            break;
        }
        }
    }
    return 1;
    }
}

typedef struct Command_00256D80 {
    s32 type;
    union {
        u32 word;
        struct {
            u16 id;
            u16 options;
        } parts;
        struct {
            u32 id : 16;
            u32 copy : 1;
            u32 remove : 1;
            u32 unused : 14;
        } bits;
    } flags;
    u32 position;
    u32 card;
} Command_00256D80;

typedef struct State_00256D80 {
    s32 unused0;
    u16 step;
    u8 slot;
    u8 unused7[0x19];
    u32 pending;
    u8 unused24[0xA8];
    u32 position;
    u8 unusedD0[4];
    u8 count;
    u8 unusedD5[0x2B];
    u8 phase;
    u8 unused101;
    u16 timer;
} State_00256D80;

typedef struct Card_00256D80 {
    u8 unused0[0x3E];
    u8 kind;
    u8 unused3F[5];
    u8 x;
    u8 y;
    u8 unused46[0x11];
    struct {
        s8 marked : 1;
        s8 unused : 7;
    } flags;
} Card_00256D80;

/* Effect script 001, step `ID`: its camera, fades and effect module; it puts a card on the board, uses the
   graveyard, turns cards face up. (original: Ta_Eff_001) */
s32 Ta_Eff_001_Revive(void *eInfo, void *Temp, s32 ID) {
    RULE_PS2_DECL(extern s32 SzDuel_GetGraveCount();)
    RULE_PS2_DECL(extern void *SzDuel_AddUnit();)
    s32 packet[4];
    s32 *p;
    Command_00256D80 *command = eInfo;
    State_00256D80 *state = Temp;
    s32 i;
    s32 count;
    u32 card;

    packet[0] = 999;
    packet[1] = 0;
    packet[2] = 0;
    packet[3] = 0;
    p = packet;

    if (ID >= 0) {
        InitEffectTemp(state);
        if (command->card == 999) {
            SzDuel_CloseMsgPopup();
            return 0;
        }
        switch (TaHand_GetCardKind(command->card & 0xFFFF) >> 5) {
        case 0:
            if (SzDuel_GetUnitMonsterCount(command->flags.parts.id) >= 5) {
                command->card = 999;
                SzDuel_CloseMsgPopup();
                return 0;
            }
            break;
        default:
            if (SzDuel_GetUnitSpellCount(command->flags.parts.id) >= 5) {
                command->card = 999;
                SzDuel_CloseMsgPopup();
                return 0;
            }
            break;
        }
        SzDuel_SetWindowDraw(0);
        TaEffect_LoadModule(state, 501);
        TaView_ReqFocusCamera2(16, command->position, 180);
        return 1;
    }

    switch (state->step) {
    case 0:
        if (command->card == 999) {
            SzDuel_CloseMsgPopup();
            return 0;
        }
        switch (TaHand_GetCardKind(command->card & 0xFFFF) >> 5) {
        case 0:
            if (SzDuel_GetUnitMonsterCount(command->flags.parts.id) >= 5) {
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                SzDuel_CloseMsgPopup();
                return 0;
            }
            break;
        default:
            if (SzDuel_GetUnitSpellCount(command->flags.parts.id) >= 5) {
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                SzDuel_CloseMsgPopup();
                return 0;
            }
            break;
        }
        SzDuel_SetWindowDraw(0);
        if (TaEffect_IsLoadModule(state) != 1) {
            return 1;
        }
        state->step++;
        break;
    case 1:
        SzDuel_SetWindowDraw(0);
        p[0] = 501;
        p[1] = 0;
        p[2] = command->position;
        p[3] = 0;
        const s32 slot = Ta_Do_Effect(p, state);
        state->slot = slot;
        if (slot >= 0) {
            state->count++;
        }
        state->step++;
        break;
    case 2:
        SzDuel_SetWindowDraw(0);
        if (SzEffect_IsUse(state->slot) != 0) {
            if (SzEffect_GetStatus(state->slot) == 2) {
                if (state->pending != 0xFFFF) {
                    if (command->card == 999) {
                        u32 position = command->position;
                        Card_00256D80 *result;
                        result = SzDuel_AddUnit(command->flags.parts.id,
                            position & 0xFF, position >> 8,
                            SzDuel_InqGrave(command->flags.parts.id,
                                SzDuel_GetGraveCount(command->flags.parts.id) - 1), 0);
                        if (result != 0) {
                            if (((s32)result->kind >> 5) != 0) {
                                result->flags.marked = 1;
                            }
                            if (((command->flags.word >> 16) & 1) == 1) {
                                state->position = (result->x << 8) | result->y;
                            }
                        }
                        if ((command->flags.word >> 17) & 1) {
                            SzDuel_DelGrave(command->card >> 16,
                                SzDuel_GetGraveCount(command->flags.word & 0xFFFF) - 1);
                            SzDuel_PackGrave(command->card >> 16);
                        }
                    } else {
                        Card_00256D80 *result;
                        result = SzDuel_AddUnit(command->flags.parts.id,
                            command->position & 0xFF, command->position >> 8,
                            command->card & 0xFFFF, 0);
                        if (result != 0) {
                            if (((s32)result->kind >> 5) != 0) {
                                result->flags.marked = 1;
                            }
                            if (((command->flags.word >> 16) & 1) == 1) {
                                state->position = (result->x << 8) | result->y;
                            }
                        }
                        if ((command->flags.word >> 17) & 1) {
                            count = SzDuel_GetGraveCount(command->card >> 16);
                            for (i = 0; i < count; i++) {
                                card = command->card;
                                if ((card & 0xFFFF) == SzDuel_InqGrave(card >> 16, i)) {
                                    SzDuel_DelGrave(card / 0x10000, i);
                                    i = count;
                                }
                            }
                            SzDuel_PackGrave(command->card >> 16);
                        }
                    }
                    state->pending = 0xFFFF;
                }
            }
            return 1;
        }
        state->step++;
        break;
    case 3:
        SzDuel_SetWindowDraw(0);
        if (state->position != 0) {
            TaUtil_DoOpen(state->position >> 8, state->position & 0xFF, 1);
            state->step++;
        } else {
            state->step++;
        }
        break;
    default:
        SzDuel_SetWindowDraw(0);
        switch (state->phase) {
        case 0:
            TaView_RestoreOriginalView(state, 16);
            state->timer = 0;
            state->phase++;
            break;
        default: {
            u16 timer = state->timer++;
            if (timer > 16) {
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                SzDuel_CloseMsgPopup();
                return 0;
            }
            break;
        }
        }
        break;
    }
    return 1;
}

typedef struct Context_00257340 {
    s32 unk0;
    s32 side;
    u32 mask;
} Context_00257340;

typedef struct State_00257340 {
    u16 first;
    u16 second;
    u16 phase;
    u8 ids[0xC6];
    u32 timer;
    u8 padD0[4];
    u8 count;
    u8 padD5[0x2B];
    u8 stage;
    u8 pad101;
    u16 frames;
} State_00257340;

/* Whether a card id is valid. */
static inline u8 valid_00257340(u16 value) {
    return value != 0xFF;
}

/* Effect script 004, step `ID`: its camera, fades and effect module; it destroys units, turns cards face up. */
s32 Ta_Eff_004(void *eInfo, void *Temp, s32 ID) {
    s32 data[4];
    s32 index;
    u8 flags;
    s32 *command;
    Context_00257340 *context = eInfo;
    State_00257340 *state = Temp;
    s32 specialFirst;
    s32 foundFirst;

    extern s32 SzDuel_GetUnitOpenRate();
    extern s32 Ta_Do_Effect();

    data[0] = 999;
    data[1] = 0;
    data[2] = 0;
    data[3] = 0;
    command = data;
    index = 0;
    flags = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(state);
        state->first = 0xFF;
        state->second = 0xFF;
        state->phase = 2;
        if ((foundFirst = Ta_IsActiveTrapB(context->side, 0x2D)) >= 0) {
            if ((specialFirst = Ta_IsActiveTrapB(context->side, 0x2E)) >= 0) {
                SzDuel_OpenMsgPopup(0, -120, 80, SzDuel_GetMsgName(0x339));
                TaUtil_DoOpen(specialFirst >> 8, specialFirst & 0xFF, 1);
                state->second = specialFirst;
                state->phase = 0;
                TaEffect_LoadModule(state, 0x25A);
            } else {
                s32 i;
                s32 low;
                s32 high;
                SzDuel_OpenMsgPopup(0, -120, 80, SzDuel_GetMsgName(0x338));
                i = 0;
                low = foundFirst & 0xFF;
                high = foundFirst >> 8;
                do {
                    context->mask = ConvUnitIDtoFlagList_OFF(context->mask, Ta_GetCurrentSide(high, low), i);
                    i++;
                } while (i < 11);
                TaUtil_DoOpen(high, low, 1);
                state->second = foundFirst | 0x10000;
                state->phase = 0;
                TaEffect_LoadModule(state, 0x25A);
            }
        }
        {
            s32 low;
            s32 high;
            s32 foundSecond;
            s32 specialSecond;
            s32 i;
            if ((foundSecond = Ta_IsActiveTrapB(context->side == 0 ? 1 : 0, 0x2D)) >= 0) {
                if ((specialSecond = Ta_IsActiveTrapB(context->side, 0x2E)) >= 0) {
                    SzDuel_OpenMsgPopup(0, -120, 80, SzDuel_GetMsgName(0x339));
                    TaUtil_DoOpen(specialSecond >> 8, specialSecond & 0xFF, 1);
                    state->first = specialSecond;
                    state->phase = 0;
                    TaEffect_LoadModule(state, 0x25A);
                } else {
                    SzDuel_OpenMsgPopup(0, -120, 80, SzDuel_GetMsgName(0x338));
                    i = 0;
                    low = foundSecond & 0xFF;
                    high = foundSecond >> 8;
                    do {
                        context->mask = ConvUnitIDtoFlagList_OFF(context->mask, Ta_GetCurrentSide(high, low), i);
                        i++;
                    } while (i < 11);
                    TaUtil_DoOpen(high, low, 1);
                    state->first = foundSecond | 0x10000;
                    state->phase = 0;
                    TaEffect_LoadModule(state, 0x25A);
                }
            } else {
                state->phase = 2;
            }
        }
        TaEffect_LoadModule(state, 0x15);
        return 1;
    }

    switch (state->phase) {
    case 0:
        if (state->second != 0xFF && SzDuel_GetUnitOpenRate(state->second >> 8, state->second & 0xFF) == 0xFF && TaEffect_IsLoadModule(state) == 1) {
            s32 id;
            command[0] = 0x25A;
            command[1] = 0;
            command[2] = state->second;
            command[3] = 0;
            id = Ta_Do_Effect(command, state);
            if (id >= 0) {
                state->ids[state->count] = id;
                state->count++;
            }
            state->phase = 1;
        }
        if (state->first != 0xFF && SzDuel_GetUnitOpenRate(state->first >> 8, state->first & 0xFF) == 0xFF && TaEffect_IsLoadModule(state) == 1) {
            command[0] = 0x25A;
            command[1] = 0;
            command[2] = state->first;
            command[3] = 0;
            state->ids[state->count] = Ta_Do_Effect(command, state);
            state->count++;
            state->phase = 1;
        }
        break;
    case 1: {
        s32 i;
        for (i = 0; i < state->count; i++) {
            if (SzEffect_IsUse(state->ids[i]) == 0) {
                index++;
            }
        }
        SzDuel_SetUnitStatus(state->first >> 8, state->first & 0xFF, 0, 1);
        if (index == state->count) {
            SzDuel_CloseMsgPopup();
            state->phase = 2;
        }
        break;
    }
    case 2:
        state->stage = 2;
        if (TaEffect_IsLoadModule(state) == 1) {
            s32 id;
            command[0] = 0x15;
            command[1] = 0;
            command[2] = context->mask;
            command[3] = 0;
            id = Ta_Do_Effect(command, state);
            if (id >= 0) {
                state->ids[0] = id;
            }
            state->phase++;
        }
        break;
    case 3:
        if (SzEffect_IsUse(state->ids[0]) != 0) {
            if ((state->timer++ % 28U) == 0) {
                SzSound_PlaySE(1, 0x49);
            }
            if (state->timer >= 28U) {
                state->timer = 0;
            }
        } else {
            do {
                if (((context->mask >> (21 - index)) & 1) == 1) {
                    if (index < 11) {
                        Ta_DelUnit(0, index);
                    } else {
                        Ta_DelUnit(1, index - 11);
                    }
                }
                index++;
            } while (index < 22);
            index = 0;
            do {
                SzEffect_SetBusyFlag2(index, 0);
                SzEffect_SetBusyFlag2(index | 0x100, 0);
                index++;
            } while (index < 11);
            flags = 1;
        }
        break;
    default:
        flags = 1;
        break;
    }

    switch (state->stage) {
    case 0: {
        u16 value;
        if (valid_00257340(state->first)) {
            value = state->first;
        } else {
            value = state->second;
        }
        TaView_ReqFocusCamera(0, value & 0xFFFF, 180, 180);
        state->stage++;
        break;
    }
    case 1:
        break;
    case 2:
        TaView_ReqStdCompleteView(20);
        state->stage++;
        break;
    case 3:
        if (state->frames++ >= 20) {
            state->stage++;
            state->frames = 0;
        }
        break;
    case 4:
        if (!(flags & 0xFF & 1) && context->mask != 0) {
            if (state->frames++ == 0) {
                TaView_ReqRotCamera(60, 0x3FFF);
            } else if (state->frames >= 60) {
                state->frames = 0;
            }
        } else {
            TaView_RestoreOriginalView(state, 16);
            state->frames = 0;
            state->stage++;
        }
        break;
    default:
        if (state->frames++ >= 16) {
            flags = (flags | 2) & 0xFF;
        }
        break;
    }
    if ((flags & 0xFF) == 3) {
        if (SzDuel_GetWindowDisp() != 0) {
            SzDuel_SetWindowDraw(1);
        }
        SzDuel_CloseMsgPopup();
        return 0;
    }
    return 1;
}

typedef struct Request_00257AA0 {
    s32 code;
    s32 position;
    u32 mask;
    u32 flags;
} Request_00257AA0;

typedef struct State_00257AA0 {
    u16 timer;
    u16 targetCount;
    u16 state;
    u8 slots[0x1A];
    s32 positions[13];
    s32 targets[30];
    s32 nextState;
    u32 mask;
    u8 slotCount;
    u8 padding[0x2B];
    u8 phase;
    u8 padding101;
    u16 phaseTimer;
} State_00257AA0;

/* Effect script 005, step `ID`: its camera, fades and effect module; it destroys units, turns cards face up. */
s32 Ta_Eff_005(void *eInfo, void *Temp, s32 ID) {
    extern s32 SzDuel_GetUnitCtlRateC();
    extern s32 SzDuel_GetUnitCtlRateM();
    extern s32 SzDuel_GetUnitOpenRate();
    State_00257AA0 *state = Temp;
    Request_00257AA0 *request = eInfo;
    s32 i;
    s32 k;
    s32 failed;
    Request_00257AA0 eventData;
    Request_00257AA0 *event = &eventData;
    s32 second;
    s32 *positionp;
    s32 *targetp;
    s32 position;
    s32 card;
    s32 index;
    s32 side;
    s32 j;
    s32 location;
    s32 slot;
    s32 inactive;
    s32 complete;
    u8 flags;

    event->code = 999;
    event->position = 0;
    event->mask = 0;
    event->flags = 0;
    inactive = 0;
    complete = 0;
    flags = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        state->mask = Ta_RemoveObjFromFlagLst(request->mask, *(u16 *)&request->flags);
        if ((ID = Ta_IsActiveTrapB((request->flags >> 16) == 0 ? 1 : 0, 0x50)) < 0) {
            TaView_ReqFocusCamera2(0, request->position, 200);
        } else {
            if ((second = Ta_IsActiveTrapB(request->flags >> 16, 0x2E)) < 0) {
                TaView_ReqFocusCamera(0, ID, 180, 180);
                TaUtil_DoOpen(ID >> 8, ID & 0xFF, 1);
                state->positions[0] = ID;
                state->nextState = 0x82;
                state->state = 0x80;
                state->phase = 0x20;
            } else {
                TaView_ReqFocusCamera(0, second, 180, 180);
                TaUtil_DoOpen(second >> 8, second & 0xFF, 1);
                state->positions[0] = second;
                state->nextState = 0xA0;
                state->state = 0x80;
                state->phase = 0x20;
            }
        }
        TaEffect_LoadModule(Temp, 0x1F9);
        TaEffect_LoadModule(Temp, 0x25A);
        return 1;
    }
    if (TaEffect_IsLoadModule(Temp) == 1) {
        if (state->state < 0x80 || state->state == 0xFF) {
            i = 0;
            positionp = (s32 *)state;
            for (; i < state->slotCount; positionp++, i++) {
                if (SzEffect_IsUse(state->slots[i]) != 0 &&
                    SzEffect_GetStatus(state->slots[i]) == 2 &&
                    positionp[8] >= 0 &&
                    SzDuel_GetMapUnit(positionp[8] & 0xFF, positionp[8] >> 8) != 0) {
                    position = SzDuel_GetMapUnitID(positionp[8] & 0xFF, positionp[8] >> 8);
                    if (Ta_GetAgreeOwnerIDon22bitFlagLst(position, request->mask) != 0) {
                        positionp[8] = -1;
                        if (Ta_GetAgreeOwnerIDon22bitFlagLst(position, state->mask) != 0) {
                            index = position & 0xFF;
                            if (index > 0 && index < 6) {
                                Ta_UnitFade(position >> 8, index, -1, 1, 3);
                                state->targets[state->targetCount] = position;
                                state->targetCount++;
                            }
                        } else {
                            side = position >> 8;
                            index = position & 0xFF;
                            card = Ta_GetCurrentSide(side, index);
                            location = SzDuel_GetUnitLoc(card, 0);
                            if (Ta_IsLDRangeAvility(side, index, 11) == 1) {
                                Ta_SetRangeVisual(location & 0xFF, location >> 8, 0,
                                    Ta_IsLDAbl(9, card), 1, 1, 11);
                                SzDuel_OpenMsgPopup(0, -120, 80, 270);
                            }
                        }
                    }
                }
            }
            j = 0;
            targetp = (s32 *)state;
            for (; j < state->targetCount; targetp++, j++) {
                if (SzDuel_GetUnitCtlRateC(targetp[21] >> 8, targetp[21] & 0xFF) <= 0 &&
                    SzDuel_GetUnitCtlRateM(targetp[21] >> 8, targetp[21] & 0xFF) <= 0) {
                    inactive++;
                }
            }
            if (inactive >= state->targetCount) {
                complete++;
            }
            if (state->timer % 12 == 0) {
                if (state->state != 0xFF) {
                    i = 0;
                    if (state->state == 0) {
                        position = request->position;
                        event->code = 0x1F9;
                        event->position = 0;
                        event->mask = position;
                        event->flags = 0;
                        slot = Ta_Do_Effect(event, Temp);
                        *(u8 *)(state->slotCount + (s32)state + 6) = slot;
                        if (slot >= 0) {
                            *(s32 *)(((s32)state->slotCount << 2) + (s32)state + 0x20) = position;
                            state->slotCount++;
                        }
                        failed = 0;
                    } else {
                        i = 0;
                        failed = 0;
                        do {
                            position = request->position;
                            position = Ta_GetLocDistanceFromCenterOnRangeXY(position, state->state, i);
                            if (position >= 0) {
                                event->code = 0x1F9;
                                event->position = 0;
                                event->mask = position;
                                event->flags = 0;
                                slot = Ta_Do_Effect(event, Temp);
                                *((u8 *)state + state->slotCount + 6) = slot;
                                if (slot >= 0) {
                                    state->positions[state->slotCount] = position;
                                    state->slotCount++;
                                }
                            } else {
                                failed++;
                            }
                            i++;
                        } while (i < 4);
                    }
                }
                if (failed >= 4) {
                    state->state = 0xFF;
                    k = 0;
                    failed = 0;
                    while (k < state->slotCount) {
                        if (SzEffect_IsUse(state->slots[k]) == 0) {
                            failed++;
                        }
                        k++;
                    }
                    if (failed >= state->slotCount) {
                        complete++;
                    }
                } else {
                    state->state++;
                }
            }
            state->timer++;
            if (complete == 2) {
                for (i = 0; i < Ta_GetUnitNumFrom22bitFlagList(state->mask); i++) {
                    position = Ta_GetUnitOwnerIDFromLstCount(state->mask, i);
                    Ta_DelUnit(position >> 8, position & 0xFF);
                }
                flags = 1;
            }
        } else {
            switch (state->state - 0x80) {
                case 0:
                    if (SzDuel_GetUnitOpenRate(state->positions[0] >> 8, state->positions[0] & 0xFF) == 0xFF) {
                        if (state->nextState == 0x82) {
                            SzDuel_OpenMsgPopup(0, -120, 80, 0x103);
                        } else {
                            SzDuel_OpenMsgPopup(0, -120, 80, SzDuel_GetMsgName(0x339));
                        }
                        event->code = 0x25A;
                        event->position = 0;
                        event->mask = state->positions[0];
                        event->flags = 0;
                        state->slots[0] = Ta_Do_Effect(event, Temp);
                        state->state++;
                    }
                    break;
                case 1:
                    if (SzEffect_IsUse(*(u8 *)(state->slotCount + (s32)state + 5)) == 0) {
                        SzDuel_SetUnitStatus(state->positions[0] >> 8, state->positions[0] & 0xFF, 0, 1);
                        SzDuel_CloseMsgPopup();
                        state->state = state->nextState;
                        if (state->nextState - 0x80 == 2) {
                            state->phase++;
                        } else {
                            state->phase = 0;
                            TaView_ReqFocusCamera2(0, request->position, 200);
                        }
                    }
                    break;
                case 2:
                    SzDuel_OpenMsgPopup(0, -120, 80, SzDuel_GetMsgName(0x335));
                    if (state->targetCount < 10) {
                        if (state->timer % 6 == 0) {
                            event->code = 0x1F9;
                            event->position = 0;
                            event->mask = SzDuel_GetUnitLoc(state->positions[0] >> 8, state->positions[0] & 0xFF);
                            event->flags = 0;
                            *(u8 *)(state->slotCount + (s32)state + 6) = Ta_Do_Effect(event, Temp);
                            *(s32 *)(((s32)state->slotCount << 2) + (s32)state + 0x20) = state->positions[0];
                            state->targetCount++;
                        }
                        state->timer++;
                    } else {
                        SzDuel_CloseMsgPopup();
                        if (SzEffect_IsUse(*(u8 *)(state->slotCount + (s32)state + 5)) == 0) {
                            flags = 1;
                        }
                    }
                    break;
                case 32:
                    event->code = 0x1F9;
                    event->position = 0;
                    event->mask = request->position;
                    event->flags = 0;
                    state->slots[0] = Ta_Do_Effect(event, Temp);
                    state->positions[0] = (((u32)request->position >> 8) << 8) | (request->position & 0xFF);
                    state->slotCount++;
                    state->timer++;
                    state->state = 0;
                    TaView_ReqFocusCamera2(0, request->position, 200);
                    break;
            }
        }
        switch (state->phase) {
            case 0:
                if (state->phaseTimer++ > 16) {
                    state->phaseTimer = 0;
                    state->phase++;
                    TaView_ReqStdCompleteView(30);
                }
                break;
            case 1:
                if (state->phaseTimer++ > 30) {
                    state->phase++;
                }
                break;
            case 2:
                if (flags & 1) {
                    SzDuel_CloseMsgPopup();
                    TaView_RestoreOriginalView(Temp, 16);
                    state->phase = 0xFF;
                    state->phaseTimer = 0;
                }
                break;
            case 32:
                break;
            case 33:
                TaView_ReqFocusCamera(30, state->positions[0], 500, 500);
                state->phase = 1;
                state->phaseTimer = 0;
                break;
            default:
                if (state->phaseTimer++ > 16) {
                    flags |= 2;
                }
                break;
        }
    }
    if (flags == 3) {
        if (Ta_IsFinishFade() == 1) {
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        }
    }
    return 1;
}

typedef struct Command_00258490 {
    s32 kind;
    s32 arg;
    u32 mask;
    s32 extra;
} Command_00258490;

typedef struct State_00258490 {
    u8 pad0[4];
    u16 state;
    u8 handle;
    u8 pad7[0xF9];
    u8 phase;
    u8 pad101;
    u16 timer;
} State_00258490;

/* Effect script 006, step `ID`: its camera, fades and effect module; it destroys units. */
s32 Ta_Eff_006(void *eInfo, void *Temp, s32 ID) {
    Command_00258490 request;
    {
    Command_00258490 *command = &request;
    u8 flags = 0;
    State_00258490 *state = Temp;
    Command_00258490 *src = eInfo;
    s32 i;

    request.kind = 999;
    request.arg = 0;
    request.mask = 0;
    request.extra = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(state);
        TaEffect_LoadModule(state, 6);
        return 1;
    }
    switch (state->state) {
    case 0:
        if (TaEffect_IsLoadModule(state) == 1) {
            command->kind = 6;
            command->arg = 0;
            command->mask = src->mask;
            command->extra = 0;
            state->handle = Ta_Do_Effect((s32 *)command, state);
            state->state++;
        }
        break;
    case 1:
        if (SzEffect_IsUse(state->handle) != 1) {
            i = 0;
            do {
                if ((src->mask >> (21 - i) & 1) == 1) {
                    if (i < 11) {
                        Ta_DelUnit(0, i);
                    } else {
                        Ta_DelUnit(1, i - 11);
                    }
                }
                i++;
            } while (i < 22);
            state->state++;
        }
        break;
    default:
        flags = 1;
        break;
    }
    switch (state->phase) {
    case 0:
        TaView_ReqStdCompleteView(30);
        state->phase++;
        break;
    case 1:
        if (state->timer++ >= 30) {
            state->phase++;
            state->timer = 0;
        }
        break;
    case 2:
        if (!(flags & 1)) {
            if (state->timer++ == 0) {
                TaView_ReqRotCamera(60, 0x3FFF);
            } else if (state->timer >= 60) {
                state->timer = 0;
            }
        } else {
            TaView_RestoreOriginalView(state, 16);
            state->timer = 0;
            state->phase++;
        }
        break;
    default:
        if (state->timer++ >= 16) {
            flags |= 2;
        }
        break;
    }
    if (flags == 3) {
        if (SzDuel_GetWindowDisp() != 0) {
            SzDuel_SetWindowDraw(1);
        }
        SzDuel_CloseMsgPopup();
        return 0;
    }
    return 1;
    }
}

typedef struct Request_00258760 {
    s32 command;
    s32 field4;
    s32 coord;
    s32 fieldC;
} Request_00258760;

typedef struct Input_00258760 {
    s32 command;
    u32 value;
    u32 field8;
    s32 fieldC;
} Input_00258760;

typedef struct State_00258760 {
    u16 coord;
    u16 next;
    u16 step;
    u8 handles[0x1A];
    s32 coords[0x2C];
    u32 flags;
    u8 count;
    u8 padding[0x2D];
    u16 timer;
} State_00258760;

/* Effect script 007, step `ID`: its camera, fades and effect module; it destroys units, turns cards face up. */
s32 Ta_Eff_007(void *eInfo, void *Temp, s32 ID) {
    extern s32 SzDuel_GetUnitOpenRate();
    Request_00258760 requestData;
    s32 i;
    Request_00258760 *request = &requestData;
    s32 second;
    s32 first;
    s32 j;
    s32 k;
    State_00258760 *walk;
    s32 object;
    s32 coord;
    s32 handle;
    Input_00258760 *input = eInfo;
    State_00258760 *state = Temp;

    request->command = 999;
    request->field4 = 0;
    request->coord = 0;
    request->fieldC = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(state);
        state->flags = Ta_RemoveObjFromFlagLst(input->field8, (u16)input->fieldC);
        if ((first = Ta_IsActiveTrapB(input->fieldC, 0x4B)) >= 0) {
            if ((second = Ta_IsActiveTrapB(input->fieldC == 0 ? 1 : 0, 0x2E)) >= 0) {
                TaView_ReqFocusCamera(0, first, 0xB4, 0xB4);
                TaUtil_DoOpen(second >> 8, second & 0xFF, 1);
                state->step = 0x20;
                state->coord = second;
                state->next = 0x24;
                TaEffect_LoadModule(state, 0x25A);
                TaEffect_LoadModule(state, 0x1FB);
            } else {
                TaView_ReqFocusCamera(0, second, 0xB4, 0xB4);
                TaUtil_DoOpen(first >> 8, first & 0xFF, 1);
                state->step = 0x20;
                state->coord = first;
                state->next = 0x22;
                TaEffect_LoadModule(state, 0x25A);
                TaEffect_LoadModule(state, 0x25B);
            }
        } else {
            Ta_SetRangeVisual(input->value & 0xFF, input->value >> 8, 0, 0, 1, 0x12, 0xFF);
            TaView_ReqStdCompleteView(0x1E);
            TaEffect_LoadModule(state, 0x1FB);
            TaEffect_LoadModule(state, 0x25B);
        }
        return 1;
    }
    if (TaEffect_IsLoadModule(state) != 1) {
        return 1;
    }
    switch (state->step) {
    case 0:
        Ta_SetEffectDependOnFlagLst(input, state, request, 0x1FB);
        state->step++;
        break;
    case 1:
        for (i = 0, walk = state; i < state->count; walk = (State_00258760 *)((u8 *)walk + 4), i++) {
            if (SzEffect_IsUse(state->handles[i]) == 1 && SzEffect_GetStatus(state->handles[i]) == 2 && walk->coords[0] >= 0) {
                if (Ta_GetAgreeOwnerIDon22bitFlagLst(walk->coords[0], state->flags) != 0) {
                    request->command = 0x25B;
                    request->field4 = 0;
                    request->coord = walk->coords[0];
                    request->fieldC = 1;
                    handle = Ta_Do_Effect((s32 *)request, state);
                    if (handle >= 0) {
                        state->handles[state->count + state->next] = handle;
                        state->coords[state->count + state->next] = walk->coords[0];
                        state->next++;
                        walk->coords[0] = -1;
                    }
                } else {
                    object = Ta_GetCurrentSide(walk->coords[0] >> 8, walk->coords[0] & 0xFF);
                    coord = SzDuel_GetUnitLoc(object, 0);
                    if (Ta_IsLDRangeAvility(walk->coords[0] >> 8, walk->coords[0] & 0xFF, 0xB) == 1) {
                        Ta_SetRangeVisual(coord & 0xFF, coord >> 8, 0, Ta_IsLDAbl(9, object), 1, 1, 0xB);
                        SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10E);
                    }
                    walk->coords[0] = -1;
                }
            }
        }
        for (j = 0; j < state->count + state->next; j++) {
            if (SzEffect_IsUse(state->handles[j]) == 1) {
                return 1;
            }
        }
        k = 0;
        do {
            if (((state->flags >> (0x15 - k)) & 1) == 1) {
                if (k < 0xB) {
                    Ta_DelUnit(0, k);
                } else {
                    Ta_DelUnit(1, k - 0xB);
                }
            }
            k++;
        } while (k < 0x16);
        SzDuel_CloseMsgPopup();
        TaView_RestoreOriginalView(state, 0x10);
        state->timer = 0;
        if (SzDuel_GetWindowDisp() != 0) {
            SzDuel_SetWindowDraw(1);
        }
        state->step++;
        break;
    case 2:
        if (state->timer++ > 0x10) {
            SzDuel_CloseMsgPopup();
            return 0;
        }
        break;
    case 0x20:
        if (SzDuel_GetUnitOpenRate(state->coord >> 8, state->coord & 0xFF) != 0xFF) {
            return 1;
        }
        if (state->next == 0x24) {
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x339));
        } else {
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x334));
        }
        request->command = 0x25A;
        request->field4 = 0;
        request->coord = state->coord;
        request->fieldC = 0;
        state->handles[state->count] = Ta_Do_Effect((s32 *)request, state);
        state->count++;
        state->step++;
        break;
    case 0x21:
        if (SzEffect_IsUse(state->handles[state->count - 1]) == 1) {
            return 1;
        }
        SzDuel_SetUnitStatus(state->coord >> 8, state->coord & 0xFF, 0, 1);
        SzDuel_CloseMsgPopup();
        state->step = state->next;
        break;
    case 0x22:
        request->command = 0x25B;
        request->field4 = 0;
        request->coord = state->coord;
        request->fieldC = 0;
        state->handles[state->count] = Ta_Do_Effect((s32 *)request, state);
        state->count++;
        state->next = 0x23;
        state->step = 0x21;
        break;
    case 0x23:
        Ta_DelUnit(state->coord >> 8, state->coord & 0xFF);
        TaView_RestoreOriginalView(state, 0x10);
        state->timer = 0;
        if (SzDuel_GetWindowDisp() != 0) {
            SzDuel_SetWindowDraw(1);
        }
        state->step = 2;
        break;
    case 0x24:
        state->count = 0;
        state->next = 0;
        TaView_ReqStdCompleteView(0x1E);
        Ta_SetEffectDependOnFlagLst(input, state, request, 0x1FB);
        state->step = 1;
        return 1;
    default:
        return 1;
    }
    return 1;
}

typedef struct Input_00258E20 {
    s32 unused[2];
    s32 index;
    u32 value;
} Input_00258E20;

typedef struct State_00258E20 {
    s16 active;
    u16 position;
    u16 phase;
    u8 entries[0xCE];
    u8 count;
    u8 padding[0x2D];
    u16 timer;
} State_00258E20;

typedef struct Command_00258E20 {
    s32 type;
    s32 flags;
    s32 position;
    s32 amount;
} Command_00258E20;

/* Effect script 008, step `ID`: its camera, fades and effect module; it changes life points, turns cards face up. (original: Ta_Eff_008) */
s32 Ta_Eff_008_Heal(void *eInfo, void *Temp, s32 ID) {
    extern s32 SzDuel_GetUnitOpenRate();
    Input_00258E20 *input = eInfo;
    State_00258E20 *state = Temp;
    s32 var_s0;
    Command_00258E20 command;
    Command_00258E20 *action = &command;
    s32 temp_v0;
    s32 temp_v0_2;
    u16 position;
    u16 position2;
    u16 position3;
    u16 position3In;
    u16 temp_v0_7;
    u16 temp_v0_8;
    u16 phase;
    u32 value;

    action->type = 0x3E7;
    action->flags = 0;
    action->position = 0;
    action->amount = 0;
    value = input->value;
    if ((value >> 0x10) == 4) {
        s32 currentValue = SzDuel_GetLP(input->index);
        var_s0 = (u16) input->value - currentValue;
    } else {
        var_s0 = Ta_GetLPRevByNaturalEffect(0x2B, value & 0xFFFF);
    }
    if (var_s0 < 0) {
        var_s0 = 0;
    }
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        TaEffect_LoadModule(Temp, 0x1FC);
        if ((temp_v0 = Ta_IsActiveTrapB(input->index, 0x2A)) < 0) {
            state->phase = 0x20U;
        } else {
            if ((temp_v0_2 = Ta_IsActiveTrapB(input->index, 0x2E)) < 0) {
                state->position = (u16) temp_v0;
                TaEffect_LoadModule(Temp, 0x25A);
                TaEffect_LoadModule(Temp, 0x224);
                state->phase = 0x40U;
            } else {
                TaEffect_LoadModule(Temp, 0x25A);
                TaView_ReqFocusCamera(0, temp_v0_2, 0xB4, 0xB4);
                state->position = (u16) temp_v0_2;
                TaUtil_DoOpen(temp_v0_2 >> 8, temp_v0_2 & 0xFF, 1);
                state->phase = 0x10U;
                state->active = 1;
            }
        }
        return 1;
    }
    if (TaEffect_IsLoadModule(Temp) == 1) {
        phase = state->phase;
        switch (phase) {                          
        case 0x0:
            if (SzEffect_IsUse((s32) *(u8 *)(state->count + (u32)state + 5)) == 1) {
                return 1;
            }
            SzDuel_CalcLP(input->index, 0, var_s0);
            SzDuel_CloseMsgPopup();
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        case 0x1:
            if (SzDuel_GetUnitOpenRate((s32) state->position >> 8, state->position & 0xFF) != 0xFF) {
                position = state->position;
                if (SzDuel_GetUnitStatus((s32) position >> 8, position & 0xFF, 4) == 0) {
                    position2 = state->position;
                    TaUtil_DoOpen((s32) position2 >> 8, position2 & 0xFF, 1);
                }
                return 1;
            }
            TaView_ReqFocusCamera(0, (s32) state->position, 0xB4, 0xB4);
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x32F));
            action->type = 0x25A;
            action->flags = 0;
            action->position = (s32) state->position;
            action->amount = 0;
            state->entries[state->count] = Ta_Do_Effect((s32 *)action, Temp);
            state->count = (u8) (state->count + 1);
            state->phase = (u16) (state->phase + 1);
            return 1;
        case 0x2:
        case 0x4:
        case 0x11:
            if (SzEffect_IsUse((s32) *(u8 *)(state->count + (u32)state + 5)) == 0) {
                if (state->phase != 4) {
                    position3 = state->position;
                    SzDuel_SetUnitStatus((s32) position3 >> 8, position3 & 0xFF, 0, 1);
                }
                state->phase = (u16) (state->phase + 1);
            }
            break;
        case 0x3:
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10B);
            action->type = 0x224;
            action->flags = 0;
            action->position = 0;
            action->amount = var_s0;
            state->entries[state->count] = Ta_Do_Effect((s32 *)action, Temp);
            state->count = (u8) (state->count + 1);
            state->phase = (u16) (state->phase + 1);
            return 1;
        case 0x5:
            SzDuel_CloseMsgPopup();
            position3In = state->position;
            SzDuel_SetUnitStatus((s32) position3In >> 8, position3In & 0xFF, 0, 1);
            SzDuel_CalcLP(input->index, 1, var_s0);
            state->phase = (u16) (state->phase + 1);
            TaView_RestoreOriginalView(Temp, 0x10);
            state->timer = 0U;
            break;
        case 0x6:
            if (state->timer++ > 0x10) {
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                SzDuel_CloseMsgPopup();
                return 0;
            }
            break;
        case 0x10:
            if (SzDuel_GetUnitOpenRate((s32) state->position >> 8, state->position & 0xFF) != 0xFF) {
                temp_v0_7 = state->position;
                if (SzDuel_GetUnitStatus((s32) temp_v0_7 >> 8, temp_v0_7 & 0xFF, 4) == 0) {
                    temp_v0_8 = state->position;
                    TaUtil_DoOpen((s32) temp_v0_8 >> 8, temp_v0_8 & 0xFF, 1);
                }
                return 1;
            }
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x339));
            action->type = 0x25A;
            action->flags = 0;
            action->position = (s32) state->position;
            action->amount = 0;
            state->entries[state->count] = Ta_Do_Effect((s32 *)action, Temp);
            state->count = (u8) (state->count + 1);
            state->phase = (u16) (state->phase + 1);
            break;
        case 0x12:
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10A);
            action->type = 0x1FC;
            action->flags = 0;
            action->position = 0;
            action->amount = var_s0;
            state->entries[state->count] = Ta_Do_Effect((s32 *)action, Temp);
            state->count = (u8) (state->count + 1);
            state->phase = 0U;
            return 1;
        case 0x20:
            action->type = 0x1FC;
            action->flags = 0;
            action->position = 0;
            action->amount = var_s0;
            state->entries[state->count] = Ta_Do_Effect((s32 *)action, Temp);
            state->count = (u8) (state->count + 1);
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10A);
            state->phase = 0U;
            break;
        case 0x40:
            action->type = 0x1FC;
            action->flags = 0;
            action->position = 0;
            action->amount = (s32) (var_s0 | 0x10000);
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10A);
            state->phase = (u16) (state->phase + 1);
            state->entries[state->count] = Ta_Do_Effect((s32 *)action, Temp);
            state->count = (u8) (state->count + 1);
            break;
        case 0x41:
            if (SzEffect_IsUse((s32) *(u8 *)(state->count + (u32)state + 5)) == 1) {
                return 1;
            }
            state->phase = 1U;
            break;
        default:
            return 1;
        }
    }
    return 1;
}

typedef struct EffInfo_002594D0 {
    s32 eNO;
    u32 dwFrom;
    u32 dwTo;
    u32 dwPar;
} EffInfo_002594D0;

typedef struct EffTemp_002594D0 {
    u16 wCount_1;
    u16 wCount_2;
    u16 wLvl;
    u8 eID[24];
    u8 pad1E[2];
    s32 ePos[24];
    u8 eMod[76];
    u32 fObj;
    u32 fObj2;
    u8 oNum;
    u8 padD5[11];
    u8 camDat[32];
    u8 bCamLvl;
    u8 pad101;
    u16 wCamTime;
} EffTemp_002594D0;

/* Effect script 009, step `ID`: its camera, fades and effect module; it changes life points, turns cards face up. (original: Ta_Eff_009) */
s32 Ta_Eff_009_DirectDamage(void *eInfoIn, void *arg1, s32 ID) {
    extern s32 SzDuel_GetUnitOpenRate();
    EffInfo_002594D0 *eInfo = eInfoIn;
    EffTemp_002594D0 *Temp = arg1;
    s32 Unit;
    s32 Unit2;
    s32 Par;
    EffInfo_002594D0 eCall;
    EffInfo_002594D0 *pCall;

    pCall = &eCall;
    eCall.eNO = 999;
    eCall.dwFrom = 0;
    eCall.dwTo = 0;
    eCall.dwPar = 0;
    Par = Ta_GetLPRevByNaturalEffect(0x2C, (u16)eInfo->dwPar);
    if (Par == 0) {
        return 1;
    }
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        Temp->wCount_1 = 0x80;
        SzEffect_SetCardColBusyFlag2(0, 1);
        SzEffect_SetModelBusyFlag2(0, 1);
        SzEffect_SetCardColBusyFlag2(0x100, 1);
        SzEffect_SetModelBusyFlag2(0x100, 1);
        TaEffect_LoadModule(Temp, 0x1FD);
        if ((Unit = Ta_IsActiveTrapB(eInfo->dwTo == 0 ? 1 : 0, 0x29)) >= 0) {
            TaEffect_LoadModule(Temp, 0x25A);
            if ((Unit2 = Ta_IsActiveTrapB(eInfo->dwTo, 0x2E)) >= 0) {
                TaView_ReqFocusCamera(0, Unit2, 0xB4, 0xB4);
                SzEffect_SetCardColBusyFlag2(Unit2, 1);
                SzEffect_SetModelBusyFlag2(Unit2, 1);
            } else {
                TaView_ReqFocusCamera2(0, eInfo->dwFrom, 0xFA);
                SzEffect_SetCardColBusyFlag2(Unit, 1);
                SzEffect_SetModelBusyFlag2(Unit, 1);
                TaEffect_LoadModule(Temp, 0x223);
            }
        } else {
            TaView_ReqFocusCamera2(0, eInfo->dwFrom, 0xFA);
        }
        return 1;
    }
    switch (Temp->wLvl) {
    case 0:
        if (Temp->wCount_1 > 0x30) {
            Temp->wCount_1 -= 0xF;
        } else {
            Temp->wCount_1 = 0x30;
            if (TaEffect_IsLoadModule(Temp) == 1) {
                if ((Unit = Ta_IsActiveTrapB(eInfo->dwTo == 0 ? 1 : 0, 0x29)) < 0) {
                    SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10B);
                    TaView_ReqFireView(0x16, eInfo->dwTo << 8, 0x64, 0xB4);
                    pCall->eNO = 0x1FD;
                    pCall->dwFrom = eInfo->dwFrom;
                    pCall->dwTo = eInfo->dwTo << 8;
                    pCall->dwPar = Par;
                    Temp->wLvl = 1;
                } else {
                    if ((Unit2 = Ta_IsActiveTrapB(eInfo->dwTo, 0x2E)) >= 0) {
                        TaUtil_DoOpen(Unit2 >> 8, Unit2 & 0xFF, 1);
                        Temp->wLvl = 0x10;
                        Temp->wCount_2 = Unit2;
                        return 1;
                    }
                    TaView_ReqFireView(0x16, eInfo->dwTo << 8, 0x64, 0xB4);
                    pCall->eNO = 0x1FD;
                    pCall->dwFrom = eInfo->dwFrom;
                    pCall->dwTo = eInfo->dwTo << 8;
                    pCall->dwPar = Par | 0x10000;
                    Temp->wLvl = 2;
                    Temp->wCount_2 = Unit;
                    Temp->bCamLvl = 1;
                }
                Temp->eID[0] = Ta_Do_Effect(pCall, Temp);
                Temp->oNum++;
            }
        }
        if (Temp->wCount_1 < 0x30) {
            Temp->wCount_1 = 0x30;
        }
        SzEffect_SetBlackOutForDuel((u8)Temp->wCount_1);
        break;
    case 1:
        if (SzEffect_IsUse(Temp->eID[Temp->oNum - 1]) != 0) {
            return 1;
        }
        SzDuel_CloseMsgPopup();
        Ta_CalcLPinEffectSeq(eInfo->dwTo, eInfo->dwPar >> 16, eInfo->dwPar & 0xFFFF);
        TaView_RestoreOriginalView(Temp, 0x10);
        Temp->wCamTime = 0;
        Temp->wLvl = 7;
        break;
    case 2:
        if (SzEffect_IsUse(Temp->eID[Temp->oNum - 1]) == 0) {
            Temp->wLvl++;
            TaView_ReqFocusCamera(0, Temp->wCount_2, 0xB4, 0xB4);
        }
        return 1;
    case 3:
        if (SzDuel_GetUnitOpenRate(Temp->wCount_2 >> 8, Temp->wCount_2 & 0xFF) != 0xFF) {
            if (SzDuel_GetUnitStatus(Temp->wCount_2 >> 8, Temp->wCount_2 & 0xFF, 4) == 0) {
                TaUtil_DoOpen(Temp->wCount_2 >> 8, Temp->wCount_2 & 0xFF, 1);
            }
        } else {
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x32E));
            pCall->eNO = 0x25A;
            pCall->dwFrom = 0;
            pCall->dwTo = Temp->wCount_2;
            pCall->dwPar = 0;
            Temp->eID[Temp->oNum] = Ta_Do_Effect(pCall, Temp);
            Temp->oNum++;
            Temp->wLvl++;
        }
        break;
    case 4:
        if (SzEffect_IsUse(Temp->eID[Temp->oNum - 1]) == 0) {
            SzDuel_SetUnitStatus(Temp->wCount_2 >> 8, Temp->wCount_2 & 0xFF, 0, 1);
            Temp->wLvl++;
            TaView_ReqBackFocusCamera(0, eInfo->dwTo << 8, 0xB4, 0xB4);
        }
        break;
    case 5:
        SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10B);
        pCall->eNO = 0x223;
        pCall->dwFrom = eInfo->dwTo << 8;
        pCall->dwTo = (eInfo->dwTo == 0 ? 1 : 0) << 8;
        pCall->dwPar = (u16)eInfo->dwPar;
        Temp->eID[Temp->oNum] = Ta_Do_Effect(pCall, Temp);
        Temp->oNum++;
        Temp->wLvl++;
        Temp->wCamTime = 0;
        return 1;
    case 6:
        if (SzEffect_IsUse(Temp->eID[Temp->oNum - 1]) != 0) {
            if (Temp->wCamTime++ == 6) {
                TaView_ReqFireView(0x16, (eInfo->dwTo == 0 ? 1 : 0) << 8, 0x64, 0xB4);
            }
        } else {
            SzDuel_CloseMsgPopup();
            Ta_CalcLPinEffectSeq(eInfo->dwTo == 0 ? 1 : 0, eInfo->dwPar >> 16, eInfo->dwPar & 0xFFFF);
            TaView_RestoreOriginalView(Temp, 0x10);
            Temp->wCamTime = 0;
            Temp->wLvl++;
        }
        break;
    case 7:
        Temp->wCount_1 += 0xF;
        if (Temp->wCount_1 > 0x80) {
            Temp->wCount_1 = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)Temp->wCount_1);
        if (Temp->wCount_1 == 0x80 && Temp->wCamTime++ > 0x10) {
            SzEffect_SetCardColBusyFlag2(0, 0);
            SzEffect_SetModelBusyFlag2(0, 0);
            SzEffect_SetCardColBusyFlag2(0x100, 0);
            SzEffect_SetModelBusyFlag2(0x100, 0);
            SzEffect_SetCardColBusyFlag2(Temp->wCount_2, 0);
            SzEffect_SetModelBusyFlag2(Temp->wCount_2, 0);
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        }
        break;
    case 16:
        if (SzDuel_GetUnitOpenRate(Temp->wCount_2 >> 8, Temp->wCount_2 & 0xFF) >= 0xFF) {
            SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x339));
            pCall->eNO = 0x25A;
            pCall->dwFrom = 0;
            pCall->dwTo = Temp->wCount_2;
            pCall->dwPar = 0;
            Temp->eID[Temp->oNum] = Ta_Do_Effect(pCall, Temp);
            Temp->oNum++;
            TaView_ReqFocusCamera2(0, eInfo->dwFrom, 0xFA);
            Temp->wLvl++;
        }
        break;
    case 17:
        if (SzEffect_IsUse(Temp->eID[Temp->oNum - 1]) == 0) {
            SzDuel_SetUnitStatus(Temp->wCount_2 >> 8, Temp->wCount_2 & 0xFF, 0, 1);
            Temp->wLvl++;
        }
        return 1;
    case 18:
        TaView_ReqFireView(0x16, eInfo->dwTo << 8, 0x64, 0xB4);
        pCall->eNO = 0x1FD;
        pCall->dwFrom = eInfo->dwFrom;
        pCall->dwTo = eInfo->dwTo << 8;
        pCall->dwPar = Par;
        Temp->eID[Temp->oNum] = Ta_Do_Effect(pCall, Temp);
        Temp->oNum++;
        Temp->wLvl = 1;
        SzDuel_OpenMsgPopup(0, -0x78, 0x50, 0x10B);
        return 1;
    default:
        return 1;
    }
    return 1;
}

typedef struct Task_00259D90 {
    u8 pad0[4];
    u16 active;
    u8 ids[0x1A];
    s32 positions[0x2D];
    u8 count;
    u8 padD5[0x2B];
    u8 state;
    u8 pad101;
    u16 timer;
} Task_00259D90;

/* Effect script 012, step `ID`: its camera, fades and effect module; it curses units, turns cards face up. */
s32 Ta_Eff_012(void *eInfo, void *Temp, s32 ID) {
    s32 setupData[4];
    s32 *setup = setupData;
    Task_00259D90 *task = Temp;
    s32 i;
    s32 complete;
    u8 flags;
    u8 *position;
    u8 *id;

    setup[0] = 999;
    setup[1] = 0;
    setup[2] = 0;
    setup[3] = 0;
    complete = 0;
    flags = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        TaView_ReqTopView();
        TaEffect_LoadModule(Temp, 0x200);
        return 1;
    }

    switch (task->active) {
    case 0:
        if (TaEffect_IsLoadModule(Temp) == 1) {
            SzDuel_OpenMsgPopup(0, -120, 80, 0x108);
            Ta_SetEffectDependOnFlagLst(eInfo, Temp, setup, 0x200);
            task->active++;
        }
        break;
    default:
        for (i = 0, position = Temp; i < task->count; position += 4, i++) {
            id = &task->ids[i];
            if (SzEffect_IsUse(*id) == 1) {
                if (SzEffect_GetStatus(*id) == 2 && *(s32 *)(position + 0x20) >= 0) {
                    TaUtil_DoOpen(*(s32 *)(position + 0x20) >> 8, *(s32 *)(position + 0x20) & 0xFF, 1);
                    SzDuel_SetUnitStatus(*(s32 *)(position + 0x20) >> 8, *(s32 *)(position + 0x20) & 0xFF, 0, 1);
                    Ta_SetUnitCurseRest(*(s32 *)(position + 0x20) >> 8, *(s32 *)(position + 0x20) & 0xFF, *((u8 *)eInfo + 0xC));
                    *(s32 *)(position + 0x20) = -1;
                }
            } else {
                complete++;
            }
        }
        SzDuel_CloseMsgPopup();
        if (complete >= task->count) {
            flags = 1;
        }
        break;
    }

    switch (task->state) {
    case 0:
        if (task->timer++ > 10) {
            TaView_ReqStdCompleteView(16);
            task->state++;
            task->timer = 0;
        }
        break;
    case 1:
        if (flags & 1) {
            if (task->timer++ > 16) {
                task->state++;
                task->timer = 0;
                TaView_RestoreOriginalView(Temp, 16);
            }
        }
        break;
    default:
        if (task->timer++ > 16) {
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            flags |= 2;
        }
        break;
    }
    if (flags == 3) {
        SzDuel_CloseMsgPopup();
        return 0;
    }
    return 1;
}

typedef struct Request_0025A060 {
    s32 command;
    s32 kind;
    s32 mask;
    s32 value;
} Request_0025A060;

typedef struct State_0025A060 {
    u16 alpha;
    u16 unused;
    u16 phase;
    u8 handles[0x1A];
    s32 cards[0x2D];
    u8 count;
    u8 padding[0x2D];
    u16 timer;
} State_0025A060;

/* Effect script 013, step `ID`: its camera, fades and effect module; it turns cards face up. (original: Ta_Eff_013) */
s32 Ta_Eff_013_FlipCards(void *eInfo, void *Temp, s32 ID) {
    State_0025A060 *state = Temp;
    Request_0025A060 *request = eInfo;
    Request_0025A060 task;
    s32 i;
    s32 finished;
    s32 total;
    s32 card;
    s32 handle;
    u8 *cursor;
    Request_0025A060 *next = &task;

    next->command = 999;
    next->kind = 0;
    next->mask = 0;
    next->value = 0;
    i = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(state);
        state->alpha = 0x80;
        Ta_AllUnitFade(request, state, ID, -1, 1, 1);
        if (Ta_GetUnitNumFrom22bitFlagList(request->mask) == 1) {
            TaView_ReqFocusCamera(0, Ta_GetUnitOwnerIDFromLstCount(request->mask, 0), 100, 180);
        } else {
            TaView_ReqStdCompleteView(0x10);
        }
        TaEffect_LoadModule(state, 0x201);
        return 1;
    }

    switch (state->phase) {
    case 0:
        if ((s32)state->alpha > 0x3F) {
            state->alpha -= 0xF;
        } else {
            state->alpha = 0x30;
            if (TaEffect_IsLoadModule(state) == 1) {
                if ((s32)state->timer++ > 0x10) {
                    if ((request->kind == 2 || request->kind == 4) && request->value == 0) {
                        total = Ta_GetUnitNumFrom22bitFlagList(request->mask);
                        for (finished = 0; finished < total; finished++) {
                            card = Ta_GetUnitOwnerIDFromLstCount(request->mask, finished);
                            next->command = 0x201;
                            next->kind = 0;
                            next->mask = card;
                            next->value = 1;
                            handle = Ta_Do_Effect((s32 *)next, state);
                            state->handles[state->count] = handle;
                            if ((s32)handle >= 0) {
                                state->cards[state->count] = card;
                                state->count++;
                            }
                        }
                    } else {
                        Ta_SetEffectDependOnFlagLst(request, state, next, 0x201);
                    }
                    state->phase++;
                    state->timer = 0;
                }
            }
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
        break;
    case 1:
        finished = 0;
        cursor = (u8 *)state;
        while (finished < state->count) {
            if (SzEffect_IsUse(state->handles[finished]) != 0) {
                if (SzEffect_GetStatus(state->handles[finished]) == 2) {
                    if (*(s32 *)(cursor + 0x20) >= 0) {
                        SzEffect_SetBusyFlag2(*(s32 *)(cursor + 0x20), 0);
                        if (request->kind == 3 || request->kind == 5) {
                            SzDuel_SetUnitStatus(*(s32 *)(cursor + 0x20) >> 8, *(s32 *)(cursor + 0x20) & 0xFF, 5, request->value);
                            SzDuel_SetUnitStatus(*(s32 *)(cursor + 0x20) >> 8, *(s32 *)(cursor + 0x20) & 0xFF, 3, request->value);
                        }
                        if (request->kind == 2 || request->kind == 4) {
                            TaUtil_DoOpen(*(s32 *)(cursor + 0x20) >> 8, *(s32 *)(cursor + 0x20) & 0xFF, request->value);
                        }
                        *(s32 *)(cursor + 0x20) = -1;
                    }
                }
            } else {
                i++;
            }
            cursor += 4;
            finished++;
        }
        if (i < state->count) {
            break;
        }
        if ((s32)state->timer++ > 0x10) {
            TaView_RestoreOriginalView(state, 0x10);
            state->timer = 0;
            Ta_AllUnitFade(request, state, ID, 1, 0, 1);
            state->phase++;
        }
        break;
    default:
        state->alpha += 0xF;
        if ((s32)state->alpha > 0x80) {
            state->alpha = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
        if (state->alpha == 0x80 && (s32)state->timer++ > 0x10 && Ta_IsFinishFade() == 1) {
            SzDuel_CloseMsgPopup();
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            return 0;
        }
        break;
    }
    return 1;
}

typedef struct Context_0025A4C0 {
    u8 pad0[8];
    s32 side;
    s32 mode;
} Context_0025A4C0;

typedef struct State_0025A4C0 {
    u16 counter;
    u16 field2;
    u16 step;
    u8 handle;
    u8 pad7[0x19];
    s32 side;
    u8 pad24[0xA8];
    s32 fieldCC;
} State_0025A4C0;

typedef struct Command_0025A4C0 {
    s32 id;
    s32 field4;
    s32 field8;
    s32 fieldC;
} Command_0025A4C0;

/* Effect script 014, step `ID`: its camera, fades and effect module; it works on the hand, uses the graveyard. */
s32 Ta_Eff_014(void *eInfo, u16 *Temp, s32 ID) {
    Command_0025A4C0 command;
    Command_0025A4C0 *packet = &command;
    Context_0025A4C0 *context = eInfo;
    State_0025A4C0 *state = (State_0025A4C0 *)Temp;

    command.id = 999;
    command.field4 = 0;
    command.field8 = 0;
    command.fieldC = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        TaEffect_LoadModule(Temp, 0x202);
        if (context->mode != 0) {
            TaEffect_LoadModule(Temp, 0x263);
        }
        return 1;
    }
    switch (state->step) {
    case 0:
        if (TaEffect_IsLoadModule(Temp) == 1) {
            packet->id = 0x202;
            packet->field4 = 0;
            packet->field8 = 0;
            packet->fieldC = 0;
            state->handle = Ta_Do_Effect((s32 *)packet, Temp);
            state->step++;
        }
        break;
    case 1:
        if (SzEffect_IsUse(state->handle) == 1) {
            return 1;
        }
        if (context->mode == 0) {
            if (SzDuel_GetHandCount(context->side) == 0) {
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                SzDuel_CloseMsgPopup();
                return 0;
            }
            if (state->counter < 150) {
                TaEff_PopHand((s32)eInfo, Temp, 1, context->side, 1);
                state->counter++;
                return 1;
            }
            if (TaEff_PopHand((s32)eInfo, Temp, 1, context->side, 0) == 0) {
                SzDuel_CloseHandPopup();
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                return 0;
            }
        } else {
            if (SzDuel_GetHandCount(context->side == 0 ? 1 : 0) == 0) {
                state->step++;
                return 1;
            }
            if (TaEff_PopHand((s32)eInfo, Temp, 0, context->side == 0 ? 1 : 0, 1) == 0) {
                return 1;
            }
            packet->id = 0x263;
            packet->field4 = 0;
            packet->field8 = 0;
            packet->fieldC = 0;
            state->handle = Ta_Do_Effect((s32 *)packet, Temp);
            state->step++;
            state->side = context->side;
        }
        break;
    case 2:
        if (SzEffect_IsUse(state->handle) != 0) {
            if (state->counter++ == 6) {
                SzDuel_CloseHandPopup();
                state->fieldCC = 0;
                state->field2 = 0;
            }
            return 1;
        }
        state->counter = 0;
        if (SzDuel_GetHandCount(context->side) == 0) {
            state->step = 16;
            return 1;
        }
        if (TaEff_PopHand((s32)eInfo, Temp, 1, context->side, 1) == 0) {
            return 1;
        }
        packet->id = 0x263;
        packet->field4 = 0;
        packet->field8 = 0;
        packet->fieldC = 0;
        state->handle = Ta_Do_Effect((s32 *)packet, Temp);
        state->side = context->side;
        state->step++;
        break;
    case 3:
        if (SzEffect_IsUse(state->handle) != 0) {
            if (state->counter++ == 6) {
                SzDuel_CloseHandPopup();
            }
            return 1;
        }
        state->step++;
        break;
    default:
        {
            s32 i = 0;
            s32 card;
            do {
                card = SzDuel_InqHand(0, i) & 0xFFF;
                if (card >= 0 && card != 999) {
                    SzDuel_DelHand(0, i);
                    SzDuel_AddGrave(0, card);
                }
                i++;
            } while (i < 5);
            i = 0;
            do {
                card = SzDuel_InqHand(1, i) & 0xFFF;
                if (card >= 0 && card != 999) {
                    SzDuel_DelHand(1, i);
                    SzDuel_AddGrave(1, card);
                }
                i++;
            } while (i < 5);
        }
        if (SzDuel_GetWindowDisp() != 0) {
            SzDuel_SetWindowDraw(1);
        }
        SzDuel_CloseMsgPopup();
        return 0;
    }
    return 1;
}

/* Pops a hand card up for an effect. */
s32 TaEff_PopHand(s32 eInfo, u16 *Temp, s32 bEnemy, s32 nSide, s32 PopUp) {
    s32 bEnemyLo;
    s32 temp_v1;
    s32 var_s0;
    s32 var_v0_2;
    s32 var_v1;
    s32 var_v1_2;
    s32 var_v0;

    var_s0 = 0;
    if (Temp[1] == 0) {
        temp_v1 = *(s32 *)((u8 *)Temp + 0xCC);
        *(s32 *)((u8 *)Temp + 0xCC) = temp_v1 + 1;
        if (temp_v1 == 0) {
            var_v0 = (bEnemy & 0xFF) == 1 ? 0 : 0x3C0;
            Temp[1] = var_v0;
        }
    }
    SzDuel_OpenHandPopup(nSide, 0, Temp[1] - 0x1E0);
    if ((PopUp & 0xFF) == 1) {
        if (Temp[1] != 0x1E0) {
            var_v1 = (bEnemy & 0xFF) == 1 ? 0x1E : -0x1E;
            Temp[1] += var_v1;
        } else {
            var_s0 = 1;
        }
    } else {
        bEnemyLo = bEnemy & 0xFF;
        var_v0_2 = bEnemyLo == 1 ? 0 : 0x3C0;
        if (Temp[1] != var_v0_2) {
            var_v1_2 = bEnemyLo == 1 ? 0x1E : -0x1E;
            Temp[1] -= var_v1_2;
        } else {
            var_s0 = 1;
        }
    }
    return var_s0;
}

typedef struct State_0025AA80 {
    u8 pad0[4];
    u16 step;
    u8 handles[26];
    s32 entries[45];
    u8 count;
    u8 padD5[0x2B];
    u8 phase;
    u8 pad101;
    u16 timer;
} State_0025AA80;

typedef struct Mask_0025AA80 {
    u8 pad0[8];
    u32 mask;
} Mask_0025AA80;

/* Effect script 015, step `ID`: its camera, fades and effect module. */
s32 Ta_Eff_015(void *eInfo, void *Temp, s32 ID) {
    s32 descriptor[4];
    s32 i;
    u8 flags;
    s32 *request = descriptor;
    State_0025AA80 *state = Temp;
    Mask_0025AA80 *source = eInfo;
    s32 mode = ID;
    s32 handle;
    u8 phase;

    descriptor[0] = 999;
    descriptor[1] = 0;
    descriptor[2] = 0;
    descriptor[3] = 0;
    i = 0;
    flags = 0;
    SzDuel_SetWindowDraw(0);
    if (mode >= 0) {
        InitEffectTemp(Temp);
        TaView_ReqStdTopDownView(0);
        TaEffect_LoadModule(Temp, 15);
        return 1;
    }
    switch (state->step) {
    case 0:
        if (TaEffect_IsLoadModule(Temp) == 1) {
            do {
                if ((source->mask >> (21 - i) & 1) == 1) {
                    if (i < 11) {
                        request[0] = 15;
                        request[1] = 0;
                        request[2] = i;
                        request[3] = SzDuel_GetUnitKind(0, i) >> 5;
                        handle = Ta_Do_Effect(request, Temp);
                        state->handles[state->count] = handle;
                        if (handle >= 0) {
                            state->entries[state->count] = i;
                            state->count++;
                        }
                    } else {
                        s32 entry;
                        request[0] = 15;
                        entry = i - 11;
                        request[1] = 0;
                        request[2] = entry | 0x100;
                        request[3] = SzDuel_GetUnitKind(1, entry) >> 5;
                        handle = Ta_Do_Effect(request, Temp);
                        state->handles[state->count] = handle;
                        if (handle >= 0) {
                            state->entries[state->count] = (i - 11) | 0x100;
                            state->count++;
                        }
                    }
                }
                i++;
            } while (i < 22);
            state->step++;
        }
        break;
    default: {
        s32 j;
        for (j = 0; j < state->count; j++) {
            if (SzEffect_IsUse(state->handles[j]) == 0) {
                i++;
            }
        }
        if (i >= state->count) {
            flags = 1;
        }
        break;
    }
    }
    phase = state->phase;
    switch (phase) {
    case 0:
        if (flags & 1) {
            state->phase = phase + 1;
            state->timer = 0;
            TaView_RestoreOriginalView(Temp, 30);
        }
        break;
    default:
        if (state->timer++ > 30) {
            flags |= 2;
        }
        break;
    }
    if (flags == 3) {
        if (SzDuel_GetWindowDisp() != 0) {
            SzDuel_SetWindowDraw(1);
        }
        SzDuel_CloseMsgPopup();
        return 0;
    }
    return 1;
}

typedef struct State_0025AD60 {
    u16 alpha;
    u16 unk2;
    u16 phase;
    u8 slots[0xCE];
    u8 count;
    u8 padding[0x2D];
    u16 timer;
} State_0025AD60;

/* Effect script 016, step `ID`: its camera, fades and effect module. */
s32 Ta_Eff_016(void *eInfo, void *Temp, s32 ID) {
    s32 packetData[4];
    s32 *packet = packetData;
    State_0025AD60 *state = Temp;
    s32 slot;
    extern s32 Ta_IsFinishDestEfc();

    packetData[0] = 999;
    packetData[1] = 0;
    packetData[2] = 0;
    packetData[3] = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        TaView_ReqStdCompleteView(0x10);
        TaEffect_LoadModule(Temp, 0x204);
        TaEffect_LoadModule(Temp, 0x1F);
        TaEffect_LoadModule(Temp, 0x25B);
        Ta_AllUnitFade(eInfo, Temp, ID, -1, 1, 1);
        state->alpha = 0x80;
        return 1;
    }

    if (state->phase == 0) {
        if (state->alpha > 0x3F) {
            state->alpha -= 0xF;
        } else {
            state->alpha = 0x30;
            if (TaEffect_IsLoadModule(Temp) == 1 && state->timer++ > 0x10) {
                packet[0] = 0x204;
                packet[1] = 0;
                packet[2] = 0;
                packet[3] = 0;
                slot = Ta_Do_Effect(packet, Temp);
                state->slots[state->count] = slot;
                if (slot >= 0) {
                    state->count++;
                }
                state->phase++;
                state->timer = 0;
            }
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
    } else if (state->phase == 1) {
        if (SzEffect_IsUse(state->slots[0]) == 1) {
            return 1;
        }
        Ta_SetEffectDependOnFlagLst(eInfo, Temp, packet, 0x1F);
        state->phase++;
    } else if (state->phase == 2) {
        if (Ta_ManageDestroyEffect(eInfo, Temp, packet) != 0) {
            state->phase++;
        }
    } else if (state->phase == 3) {
        if (rule_destroy_done(eInfo, Temp, packet) != 0) {
            Ta_AllUnitFade(eInfo, Temp, ID, 1, 0, 1);
            TaView_RestoreOriginalView(Temp, 0x10);
            state->timer = 0;
            state->phase++;
        }
    } else {
        state->alpha += 0xF;
        if (state->alpha > 0x80) {
            state->alpha = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
        if (state->alpha == 0x80 && state->timer++ > 0x10 && Ta_IsFinishFade() == 1) {
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        }
    }
    return 1;
}

typedef struct State_0025B050 {
    u16 alpha;
    u16 unk2;
    u16 phase;
    u8 slots[0xCE];
    u8 count;
    u8 padD5[0x2D];
    u16 timer;
} State_0025B050;

typedef struct Params_0025B050 {
    s32 id;
    s32 value1;
    s32 value2;
    s32 value3;
} Params_0025B050;

/* Effect script 017_A, step `ID`: its camera, fades and effect module. */
s32 Ta_Eff_017_A(void *eInfo, void *Temp, s32 ID) {
    extern s32 Ta_IsFinishDestEfc();
    Params_0025B050 params;
    Params_0025B050 *p = &params;
    State_0025B050 *state = Temp;
    s32 slot;

    p->id = 999;
    p->value1 = 0;
    p->value2 = 0;
    p->value3 = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        TaView_ReqStdCompleteView(0x10);
        TaEffect_LoadModule(Temp, 0x14);
        TaEffect_LoadModule(Temp, 0x1F);
        TaEffect_LoadModule(Temp, 0x25B);
        Ta_AllUnitFade(eInfo, Temp, ID, -1, 1, 1);
        state->alpha = 0x80;
        return 1;
    }
    if (state->phase == 0) {
        if (state->alpha > 0x3F) {
            state->alpha -= 0xF;
        } else {
            state->alpha = 0x30;
            if (TaEffect_IsLoadModule(Temp) == 1) {
                p->id = 0x14;
                p->value1 = 0;
                p->value2 = 0;
                p->value3 = 0;
                slot = Ta_Do_Effect((s32 *)p, Temp);
                state->slots[state->count] = slot;
                if (slot >= 0) {
                    state->count++;
                }
                state->phase++;
            }
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
    } else if (state->phase == 1) {
        if (SzEffect_IsUse(state->slots[0]) == 1) {
            return 1;
        }
        Ta_SetEffectDependOnFlagLst(eInfo, Temp, p, 0x1F);
        state->phase++;
    } else if (state->phase == 2) {
        if (Ta_ManageDestroyEffect(eInfo, Temp, p) != 0) {
            state->phase++;
        }
    } else if (state->phase == 3) {
        if (rule_destroy_done(eInfo, Temp, p) != 0) {
            Ta_AllUnitFade(eInfo, Temp, ID, 1, 0, 1);
            TaView_RestoreOriginalView(Temp, 0x10);
            state->timer = 0;
            state->phase++;
        }
    } else {
        state->alpha += 0xF;
        if (state->alpha > 0x80) {
            state->alpha = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)state->alpha);
        if (state->alpha == 0x80) {
            if (state->timer++ > 0x10 && Ta_IsFinishFade() == 1) {
                if (SzDuel_GetWindowDisp() != 0) {
                    SzDuel_SetWindowDraw(1);
                }
                SzDuel_CloseMsgPopup();
                return 0;
            }
        }
    }
    return 1;
}

typedef struct {
    u16 fade;
    u16 pad2;
    u16 state;
    u8 entries[0xCE];
    u8 count;
    u8 padD5[0x2D];
    u16 timer;
} State_0025B330;

/* Effect script 018, step `ID`: its camera, fades and effect module. */
s32 Ta_Eff_018(void *eInfo, void *Temp, s32 ID) {
    extern s32 Ta_IsFinishDestEfc();
    s32 data[4];
    s32 *params = data;
    State_0025B330 *state = Temp;
    s32 result;
    u16 stage;

    data[0] = 999;
    data[1] = 0;
    data[2] = 0;
    data[3] = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        TaEffect_LoadModule(Temp, 0x206);
        TaEffect_LoadModule(Temp, 0x1F);
        TaEffect_LoadModule(Temp, 0x25B);
        Ta_AllUnitFade(eInfo, Temp, ID, -1, 1, 1);
        state->fade = 0x80;
        return 1;
    }

    stage = state->state;
    if (stage == 0) {
        if (state->fade > 0x3F) {
            state->fade -= 0xF;
        } else {
            state->fade = 0x30;
            if (TaEffect_IsLoadModule(Temp) == 1) {
                params[0] = 0x206;
                params[1] = 0;
                params[2] = 0;
                params[3] = 0;
                TaView_ReqStdCompleteView(0x10);
                result = Ta_Do_Effect(params, Temp);
                state->entries[state->count] = result;
                if (result >= 0) {
                    state->count++;
                }
                state->state++;
            }
        }
        SzEffect_SetBlackOutForDuel((u8)state->fade);
    } else if (stage == 1) {
        if (SzEffect_IsUse(state->entries[0]) == 1) {
            return 1;
        }
        Ta_SetEffectDependOnFlagLst(eInfo, Temp, params, 0x1F);
        state->state++;
    } else if (stage == 2) {
        if (Ta_ManageDestroyEffect(eInfo, Temp, params) != 0) {
            state->state++;
        }
    } else if (stage == 3) {
        if (rule_destroy_done(eInfo, Temp, params) != 0) {
            Ta_AllUnitFade(eInfo, Temp, ID, 1, 0, 1);
            TaView_RestoreOriginalView(Temp, 0x10);
            state->timer = 0;
            state->state++;
        }
    } else {
        state->fade += 0xF;
        if (state->fade > 0x80) {
            state->fade = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)state->fade);
        if (state->fade == 0x80 && state->timer++ > 0x10 && Ta_IsFinishFade() == 1) {
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        }
    }
    return 1;
}

typedef struct State_0025B610 {
    u16 fade;
    u16 unk2;
    u16 phase;
    u8 ids[0x1A];
    s32 flags[0x2D];
    u8 count;
    u8 padding[0x2D];
    u16 timer;
} State_0025B610;

typedef struct Source_0025B610 {
    u8 padding[8];
    u32 mask;
} Source_0025B610;

/* Effect script 019, step `ID`: its camera, fades and effect module; it destroys units. */
s32 Ta_Eff_019(void *eInfo, void *Temp, s32 ID) {
    s32 event[4];
    s32 *command = event;
    State_0025B610 *state = Temp;
    s32 i;
    s32 id;

    event[0] = 0x3E7;
    event[1] = 0;
    event[2] = 0;
    event[3] = 0;
    SzDuel_SetWindowDraw(0);
    if (ID >= 0) {
        InitEffectTemp(Temp);
        Ta_AllUnitFade(eInfo, Temp, ID, -1, 1, 1);
        TaView_ReqStdCompleteView(0x10);
        state->fade = 0x80;
        TaEffect_LoadModule(Temp, 0x38);
    } else if (state->phase == 0) {
        if (state->fade > 0x3F) {
            state->fade -= 0xF;
        } else {
            state->fade = 0x30;
            if (TaEffect_IsLoadModule(Temp) == 1) {
                command[0] = 0x38;
                command[1] = 0;
                command[2] = ((Source_0025B610 *)eInfo)->mask;
                command[3] = 0;
                state->flags[state->count] = 1;
                id = Ta_Do_Effect(command, Temp);
                state->ids[state->count] = id;
                if (id >= 0) {
                    state->count++;
                }
                state->phase++;
            }
        }
        SzEffect_SetBlackOutForDuel((u8)state->fade);
        return 1;
    } else if (state->phase == 1) {
        if (SzEffect_IsUse(state->ids[0]) == 1) {
            if (SzEffect_GetStatus(state->ids[0]) == 2) {
                if (state->flags[0] == 1) {
                    i = 0;
                    do {
                        if ((((Source_0025B610 *)eInfo)->mask >> (0x15 - i) & 1) == 1) {
                            if (i < 0xB) {
                                Ta_DelUnit(0, i);
                            } else {
                                Ta_DelUnit(1, i - 0xB);
                            }
                        }
                        i++;
                    } while (i < 0x16);
                    state->flags[0] = 0;
                }
            }
            return 1;
        }
        Ta_AllUnitFade(eInfo, Temp, ID, 1, 0, 1);
        TaView_RestoreOriginalView(Temp, 0x10);
        state->timer = 0;
        state->phase++;
    } else {
        state->fade += 0xF;
        if (state->fade > 0x80) {
            state->fade = 0x80;
        }
        SzEffect_SetBlackOutForDuel((u8)state->fade);
        if (state->fade == 0x80 && state->timer++ > 0x10 && Ta_IsFinishFade() == 1) {
            if (SzDuel_GetWindowDisp() != 0) {
                SzDuel_SetWindowDraw(1);
            }
            SzDuel_CloseMsgPopup();
            return 0;
        }
    }
    return 1;
}
