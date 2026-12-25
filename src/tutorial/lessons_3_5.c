/* The tutorial's scripted opponent: lessons 3 to 5. */

#include "common.h"
#include "model_wait.h"

/* Moves the camera to a tutorial unit's model (second lesson). */
void TaTuto_FocusUnit_00175BA0(s32 arg0) {
    s32 rot[4];
    f32 vec[4];
    s32 unit;
    s32 x;
    s32 d;

    SzView_FreeRequest(0, 0);
    switch (arg0) {
    case 0x170:
        unit = SzDuel_GetUnit(0, 1);
        SzEffect_GetModelRot2(1, rot);
        rot[0] += 63;
        x = *(s32 *)(unit + 0x30);
        d = 0x47FF - x;
        if (d < 0) {
            d = 0x147FE - x;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, vec);
        vec[0] += SzEffect_GetRadius2(1);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(0, 1), NULL);
        SzView_ReqCamera(0, 0, 4, 0, 0, vec);
        break;
    case 0x1D:
        unit = SzDuel_GetUnit(1, 1);
        SzEffect_GetModelRot2(0x101, rot);
        rot[0] += 63;
        x = *(s32 *)(unit + 0x30);
        d = 0x47FF - x;
        if (d < 0) {
            d = 0x147FE - x;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, vec);
        vec[0] += SzEffect_GetRadius2(0x101);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(1, 1), NULL);
        SzView_ReqCamera(0, 0, 4, 0, 0, vec);
        break;
    case 0x9C:
        unit = SzDuel_GetUnit(0, 1);
        SzEffect_GetModelRot2(1, rot);
        rot[0] += 63;
        x = *(s32 *)(unit + 0x30);
        d = 0xC7FF - x;
        if (d < 0) {
            d = 0x1C7FE - x;
        }
        rot[1] += d;
        rot[2] += 0x1000;
        SzView_IV2V(rot, vec);
        vec[0] += SzEffect_GetRadius2(1);
        SzView_ReqCamera(0, 0, 7, 0, SzDuel_GetUnitModelID(0, 1), NULL);
        SzView_ReqCamera(0, 0, 4, 0, 0, vec);
        break;
    }
}

/* Resets the tutorial's deck and hand. */
void func_00175E60(void) {
    s32 i;
    s32 n;

    n = SzDuel_GetDeckCount(0);
    for (i = 0; i < n; i++) {
        SzDuel_DelDeck(0, i);
    }
    n = SzDuel_GetDeckCount(1);
    for (i = 0; i < n; i++) {
        SzDuel_DelDeck(1, i);
    }
    SzDuel_SetDeck(0, 0, 0x141);
    SzDuel_SetDeck(0, 1, 0x11D);
    SzDuel_SetDeck(0, 2, 0x9C);
    SzDuel_SetDeck(0, 3, 0xF9);
    SzDuel_SetDeck(0, 4, 0x1F9);
    SzDuel_SetDeck(1, 0, 0x15);
    SzDuel_SetDeck(1, 1, 0x1A7);
    SzDuel_SetDeck(1, 2, 0x20A);
    SzDuel_SetDeck(1, 3, 0xC);
    SzDuel_SetDeck(1, 4, 0x1B1);
    for (i = 0; i < 5; i++) {
        SzDuel_DelHand(0, i);
    }
    for (i = 0; i < 5; i++) {
        SzDuel_DelHand(1, i);
    }
}

typedef struct Tutorial_00175FE0 {
    u8 pad0[0x162];
    u16 timer;
    u8 pad164[0x3E];
    u16 step;
    u16 wait;
    u8 pad1A6[0xA];
    u8 text[1];
} Tutorial_00175FE0;

/* Runs one frame of tutorial lesson 3 (sets up its own board, hands and life points). `event` is the duel event
   (kind in bits 8-15). */
s32 TaTuto_Lesson3(s32 event, void *tutorial) {
#ifndef DOTR_DREAMCAST
    extern void SzPad_SetAnalogInfo();
#endif
    extern void TaTuto_FocusUnit_00175BA0();
    extern void func_00175E60();
#ifndef DOTR_DREAMCAST
    extern void func_0027F630();
#endif
    extern s32 func_0027F890();
#ifndef DOTR_DREAMCAST
    extern void func_0027FA30();
    extern void func_0027FAB0();
#endif
    extern s32 func_0027FC20();
    Tutorial_00175FE0 *arg1 = tutorial;
    u16 flag = 0;
    u16 kind;
    u16 first;
    u16 last;
    s32 i;
    s32 j;
    s32 x;
    s32 y;

    if (SzDuel_GetWindowDisp() != 0) {
        SzDuel_SetWindowDraw(1);
    } else {
        SzDuel_SetWindowDraw(0);
    }
    SzPad_SetAnalogInfo(0, 0, 0x80);
    SzPad_SetAnalogInfo(0, 1, 0x80);
    SzPad_SetAnalogInfo(0, 2, 0x80);
    SzPad_SetAnalogInfo(0, 3, 0x80);
    if (SzPad_Check(0, 0, 0x800) != 0) {
        return -2;
    }
    switch (arg1->step) {
    case 0x0:
        SzDuel_SetIgnoreJudge(1);
        SzDuel_SetWindowDisp(1);
        arg1->step = 2;
        break;
    case 0x1:
        if (SzEffect_IsModelStandby2(0) != 0) {
            if (SzEffect_IsModelStandby2(0x100) != 0) {
                arg1->step++;
            }
        }
        break;
    case 0x2:
    case 0x6:
    case 0x8:
    case 0x10:
    case 0x14:
    case 0x16:
    case 0x1F:
    case 0x23:
    case 0x28:
    case 0x2C:
    case 0x30:
    case 0x34:
    case 0x3A:
    case 0x3E:
    case 0x42:
    case 0x46:
    case 0x4B:
    case 0x51:
    case 0x57:
    case 0x5B:
    case 0x60:
    case 0x67:
    case 0x6B:
    case 0x6F:
    case 0x71:
    case 0x75:
    case 0x79:
    case 0x7B:
    case 0x7D:
    case 0x81:
    case 0x85:
    case 0x87:
    case 0x8E:
    case 0x9C:
    case 0xA1:
    case 0xA8:
    case 0xAC:
    case 0xB0:
    case 0xB1:
    case 0xB5:
    case 0xB9:
    case 0xBD:
    case 0xC2:
    case 0xC9:
    case 0xCD:
    case 0xD1:
    case 0xD6:
    case 0xDA:
    case 0xDC:
    case 0xE1:
    case 0xE5:
    case 0xE9:
    case 0xEB:
    case 0xEF:
    case 0xF3:
    case 0xF5:
    case 0xF9:
    case 0xFE:
    case 0x102:
    case 0x106:
    case 0x108:
    case 0x10D:
    case 0x114:
    case 0x119:
    case 0x11D:
    case 0x11F:
        kind = 0;
        switch (arg1->step) {
        case 0x2:
            first = 0x94;
            last = 0x95;
            kind = 1;
            break;
        case 0x6:
            first = 0x96;
            last = 0x96;
            kind = 2;
            break;
        case 0x8:
            first = 0x97;
            last = 0x99;
            kind = 2;
            break;
        case 0x10:
            first = 0x9A;
            last = 0x9C;
            kind = 1;
            break;
        case 0x14:
            first = 0x9D;
            last = 0x9F;
            kind = 2;
            break;
        case 0x16:
            first = 0xA0;
            last = 0xA0;
            break;
        case 0x1F:
            first = 0xA1;
            last = 0xA3;
            break;
        case 0x23:
            first = 0xA4;
            last = 0xA4;
            kind = 1;
            break;
        case 0x28:
            first = 0xA5;
            last = 0xA6;
            break;
        case 0x2C:
            first = 0xA7;
            last = 0xA7;
            kind = 1;
            break;
        case 0x30:
            first = 0xA8;
            last = 0xAA;
            kind = 1;
            break;
        case 0x34:
            first = 0xAB;
            last = 0xAC;
            break;
        case 0x3A:
            first = 0xAD;
            last = 0xAD;
            kind = 1;
            break;
        case 0x3E:
            first = 0xAE;
            last = 0xAF;
            break;
        case 0x42:
            first = 0xB0;
            last = 0xB1;
            kind = 1;
            break;
        case 0x46:
            first = 0xB2;
            last = 0xB2;
            break;
        case 0x4B:
            first = 0xB3;
            last = 0xB4;
            break;
        case 0x51:
            first = 0xB5;
            last = 0xB6;
            break;
        case 0x57:
            first = 0xB7;
            last = 0xB9;
            kind = 1;
            break;
        case 0x5B:
            first = 0xBA;
            last = 0xBC;
            break;
        case 0x60:
            first = 0xBD;
            last = 0xC0;
            break;
        case 0x67:
            first = 0xC1;
            last = 0xC5;
            kind = 1;
            break;
        case 0x6B:
            first = 0xC6;
            last = 0xC9;
            kind = 1;
            break;
        case 0x6F:
            first = 0xCA;
            last = 0xCA;
            break;
        case 0x71:
            first = 0xCB;
            last = 0xCC;
            break;
        case 0x75:
            first = 0xCD;
            last = 0xCF;
            kind = 1;
            break;
        case 0x79:
            first = 0xD0;
            last = 0xD2;
            break;
        case 0x7B:
            first = 0xD3;
            last = 0xD3;
            break;
        case 0x7D:
            first = 0xD4;
            last = 0xD4;
            break;
        case 0x81:
            first = 0xD5;
            last = 0xD5;
            kind = 1;
            break;
        case 0x85:
            first = 0xD6;
            last = 0xD6;
            break;
        case 0x87:
            first = 0xD7;
            last = 0xD8;
            break;
        case 0x8E:
            first = 0xD9;
            last = 0xDA;
            kind = 1;
            break;
        case 0x9C:
            first = 0xDB;
            last = 0xDB;
            kind = 1;
            break;
        case 0xA1:
            first = 0xDC;
            last = 0xDE;
            kind = 1;
            break;
        case 0xA8:
            first = 0xDF;
            last = 0xE1;
            kind = 1;
            break;
        case 0xAC:
            first = 0xE2;
            last = 0xE7;
            kind = 1;
            break;
        case 0xB0:
            first = 0xE8;
            last = 0xE8;
            kind = 3;
            break;
        case 0xB1:
            first = 0xE9;
            last = 0xE9;
            break;
        case 0xB5:
            first = 0xEA;
            last = 0xEB;
            kind = 1;
            break;
        case 0xB9:
            first = 0xEC;
            last = 0xEF;
            kind = 1;
            break;
        case 0xBD:
            first = 0xF0;
            last = 0xF0;
            break;
        case 0xC2:
            first = 0xF1;
            last = 0xF1;
            break;
        case 0xC9:
            first = 0xF2;
            last = 0xF6;
            kind = 1;
            break;
        case 0xCD:
            first = 0xF7;
            last = 0xFA;
            kind = 1;
            break;
        case 0xD1:
            first = 0xFB;
            last = 0xFD;
            break;
        case 0xD6:
            first = 0xFE;
            last = 0xFF;
            kind = 1;
            break;
        case 0xDA:
            first = 0x100;
            last = 0x102;
            break;
        case 0xDC:
            first = 0x103;
            last = 0x105;
            kind = 1;
            break;
        case 0xE1:
            first = 0x106;
            last = 0x106;
            kind = 1;
            break;
        case 0xE5:
            first = 0x107;
            last = 0x107;
            break;
        case 0xE9:
            first = 0x108;
            last = 0x109;
            break;
        case 0xEB:
            first = 0x10A;
            last = 0x10D;
            kind = 1;
            break;
        case 0xEF:
            first = 0x10E;
            last = 0x111;
            kind = 1;
            break;
        case 0xF3:
            first = 0x112;
            last = 0x114;
            break;
        case 0xF5:
            first = 0x115;
            last = 0x116;
            break;
        case 0xF9:
            first = 0x117;
            last = 0x117;
            break;
        case 0xFE:
            first = 0x118;
            last = 0x118;
            kind = 4;
            break;
        case 0x102:
            first = 0x119;
            last = 0x11E;
            kind = 1;
            break;
        case 0x106:
            first = 0x11F;
            last = 0x120;
            break;
        case 0x108:
            first = 0x121;
            last = 0x122;
            break;
        case 0x10D:
            first = 0x123;
            last = 0x124;
            break;
        case 0x114:
            first = 0x125;
            last = 0x128;
            kind = 5;
            break;
        case 0x119:
            first = 0x129;
            last = 0x12A;
            break;
        case 0x11D:
            first = 0x12B;
            last = 0x12E;
            kind = 1;
            break;
        case 0x11F:
            first = 0x12F;
            last = 0x12F;
            break;
        default:
            first = 0x94;
            last = 0x94;
            break;
        }
        if (func_0027FC20(first + 0x9DC, last + 0x9DC, arg1) == 1) {
            switch (kind) {
            case 1:
                SzDuel_SetWindowDisp(0);
                break;
            case 2:
                arg1->wait = 0;
                arg1->timer = 0;
                break;
            case 3:
                return 0x4000;
            case 4:
                arg1->step = 0x94;
                break;
            case 5:
                SzDuel_SetWindowDisp(0);
                return 0x20;
            }
        }
        break;
    case 0x3:
    case 0x11:
    case 0x2D:
    case 0x31:
    case 0x68:
    case 0x8F:
    case 0xA9:
    case 0xB6:
    case 0xBA:
    case 0xCA:
    case 0xDD:
    case 0xEC:
    case 0xFF:
    case 0x103:
    case 0x11E:
        if (func_0027F890(8, -1, 0) == 1) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x3:
                SzDuel_AddUnit(0, 3, 4, 0x9C, 0);
                SzDuel_AddUnit(0, 2, 4, 5, 0);
                SzDuel_AddUnit(0, 4, 4, 0xA0, 0);
                SzDuel_AddUnit(0, 2, 5, 0x141, 0);
                SzDuel_AddUnit(0, 4, 5, 0x20A, 0);
                SzDuel_AddUnit(0, 2, 6, 0x2AB, 0);
                SzDuel_AddUnit(0, 4, 6, 0x2AB, 0);
                SzDuel_AddUnit(0, 1, 6, 0x2AB, 0);
                SzDuel_AddUnit(0, 5, 6, 0x2AB, 0);
                SzDuel_AddUnit(0, 1, 5, 0x2AB, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(0, 2, 4, 1);
                SzDuel_SetUnitStatus(0, 3, 4, 1);
                SzDuel_SetUnitStatus(0, 4, 4, 1);
                SzDuel_SetUnitStatus(0, 5, 4, 1);
                break;
            case 0x11:
                for (i = 1; i < 0xB; i++) {
                    SzDuel_DelUnit(0, i);
                    SzDuel_DelUnit(1, i);
                }
#ifdef DOTR_DREAMCAST
                func_00175E60();
#else
                func_00175E60(1);
#endif
                SzDuel_CalcSummonPower(0, 4, 4);
                SzDuel_CalcSummonPower(1, 4, 4);
                SzDuel_SetHandPhase(0, 1);
                break;
            case 0x2D:
                for (i = 1; i < 0xB; i++) {
                    SzDuel_DelUnit(0, i);
                    SzDuel_DelUnit(1, i);
                }
#ifdef DOTR_DREAMCAST
                func_00175E60();
#else
                func_00175E60(1);
#endif
                SzDuel_CalcSummonPower(0, 4, 4);
                SzDuel_CalcSummonPower(1, 4, 4);
                SzDuel_SetTurnCount(0);
                break;
            case 0x31:
                SzDuel_AddUnit(0, 3, 4, 0x9C, 0);
                SzDuel_AddUnit(1, 3, 3, 0x2AB, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(1, 6, 4, 1);
                break;
            case 0x68:
                SzDuel_DelUnit(1, 1);
                SzDuel_DelUnit(0, 6);
                SzDuel_DelUnit(0, 7);
                for (i = 2; i <= 4; i++) {
                    for (j = 2; j <= 4; j++) {
                        SzDuel_SetField(i, j, 3);
                    }
                }
                break;
            case 0x8F:
                SzDuel_DelUnit(0, 1);
                SzDuel_AddUnit(0, 3, 5, 0x170, 0);
                for (i = 2; i <= 4; i++) {
                    for (j = 2; j <= 4; j++) {
                        SzDuel_SetField(i, j, 5);
                    }
                }
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                return 0x20;
            case 0xA9:
                SzDuel_DelUnit(0, 1);
                for (i = 2; i <= 4; i++) {
                    for (j = 2; j <= 4; j++) {
                        SzDuel_SetField(i, j, 8);
                    }
                }
                break;
            case 0xB6:
                SzDuel_DelUnit(0, 1);
                for (i = 2; i <= 4; i++) {
                    for (j = 2; j <= 4; j++) {
                        SzDuel_SetField(i, j, 9);
                    }
                }
                break;
            case 0xBA:
                SzDuel_AddUnit(0, 2, 5, 0x9C, 0);
                SzDuel_AddUnit(0, 4, 5, 0x97, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(0, 2, 4, 1);
                break;
            case 0xCA:
                SzDuel_MoveUnit(0, 1, 3, 3);
                SzDuel_SetUnitStatus(0, 1, 0, 0);
                for (i = 2; i <= 4; i++) {
                    for (j = 2; j <= 4; j++) {
                        SzDuel_SetField(i, j, 7);
                    }
                }
                break;
            case 0xDD:
                SzDuel_MoveUnit(0, 1, 3, 4);
                SzDuel_SetUnitCurseRest(0, 1, 0);
                SzDuel_AddUnit(1, 3, 3, 0x1D, 0);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                SzDuel_SetPlayerCur(0, 3, 4);
                break;
            case 0xEC:
                SzDuel_DelUnit(1, 1);
                SzDuel_AddUnit(1, 2, 5, 3, 0);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                SzDuel_CalcLP(0, 4, 0x190);
                break;
            case 0xFF:
                SzDuel_DelUnit(1, 1);
                return 0x20;
            case 0x103:
                SzData_SetRankDirect(0, 0x3C, 0xC);
                SzData_SetRankDirect(1, 0x15, 0xC);
                break;
            case 0x11E:
                break;
            }
        }
        break;
    case 0x24:
    case 0x3B:
    case 0x43:
    case 0x58:
    case 0x6C:
    case 0x76:
    case 0x82:
    case 0x9D:
    case 0xA2:
    case 0xAD:
    case 0xCE:
    case 0xD7:
    case 0xE2:
    case 0xF0:
    case 0x116:
        if (arg1->step == 0x116) {
            SzDuel_SetWindowDisp(0);
        }
        if (func_0027F890(0x10, -1, 0) == 1) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x24:
                break;
            case 0x3B:
                SzDuel_DelUnit(0, 1);
                SzDuel_AddUnit(0, 3, 4, 0x9C, 0);
                SzDuel_AddUnit(1, 3, 3, 0x2AB, 0);
                SzDuel_SetUnitStatus(1, 6, 4, 1);
                break;
            case 0x43:
                SzDuel_DelUnit(0, 1);
                SzDuel_AddUnit(0, 2, 4, 0x2AB, 0);
                SzDuel_AddUnit(1, 2, 3, 3, 0);
                SzDuel_AddUnit(0, 3, 4, 0x2AB, 0);
                SzDuel_AddUnit(1, 3, 3, 3, 0);
                SzDuel_AddUnit(0, 4, 4, 0x2AB, 0);
                SzDuel_AddUnit(1, 4, 3, 3, 0);
                SzDuel_SetUnitStatus(0, 6, 4, 1);
                SzDuel_SetUnitStatus(0, 7, 4, 1);
                SzDuel_SetUnitStatus(0, 8, 4, 1);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                SzDuel_SetUnitStatus(1, 2, 4, 1);
                SzDuel_SetUnitStatus(1, 2, 3, 1);
                SzDuel_SetUnitStatus(1, 2, 5, 1);
                break;
            case 0x58:
                SzDuel_DelUnit(1, 2);
                SzDuel_DelUnit(1, 3);
                SzDuel_MoveUnit(1, 1, 3, 3);
                SzDuel_AddUnit(0, 2, 4, 0x2AB, 0);
                SzDuel_AddUnit(0, 4, 4, 0x2AB, 0);
                SzDuel_AddUnit(1, 2, 3, 0x2AB, 0);
                SzDuel_AddUnit(1, 4, 3, 0x2AB, 0);
                SzDuel_SetUnitStatus(0, 6, 4, 0);
                SzDuel_SetUnitStatus(0, 7, 4, 1);
                SzDuel_SetUnitStatus(1, 1, 0, 0);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                SzDuel_SetUnitStatus(1, 6, 4, 1);
                SzDuel_SetUnitStatus(1, 7, 3, 1);
                SzDuel_SetUnitStatus(1, 7, 5, 1);
                return 0x8000;
            case 0x6C:
                SzDuel_AddUnit(0, 3, 5, 0x9C, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetPlayerCur(0, 3, 5);
                break;
            case 0x76:
                SzDuel_SetUnitStatus(0, 1, 0, 0);
                break;
            case 0x82:
                SzDuel_DelUnit(0, 1);
                SzDuel_AddUnit(0, 3, 3, 0x9C, 0);
                break;
            case 0x9D:
                func_0027FAB0(arg1->text);
                break;
            case 0xA2:
                func_0027FA30(arg1->text, 0);
                break;
            case 0xAD:
                SzDuel_AddUnit(0, 3, 5, 0x97, 0);
                SzDuel_AddUnit(1, 3, 4, 0x90, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                SzDuel_SetPlayerCur(0, 3, 4);
                break;
            case 0xCE:
                Ta_SetUnitCurseRest(0, 1, 1);
                break;
            case 0xD7:
                Ta_SetUnitCurseRest(0, 1, 0xFF);
                break;
            case 0xE2:
                func_0027FA30(arg1->text, 0);
                break;
            case 0xF0:
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetDestinyFlag(0, 2);
                break;
            case 0x116:
                SzDuel_AddUnit(0, 3, 2, 0x9C, 0);
                break;
            }
        }
        break;
    case 0x117:
        SzDuel_SetPlayerCur(0, 3, 2);
        if (tutorial_model_ready(1) != 0) {
            if (arg1->wait++ > 0x1E) {
                func_0027FAB0(arg1->text);
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x100:
        if (arg1->wait++ > 0x1E) {
            func_0027FAB0(arg1->text);
            arg1->wait = 0;
            arg1->step++;
            return 0x20;
        }
        break;
    case 0xED:
        SzDuel_SetPlayerCur(0, 3, 6);
        if (tutorial_model_ready(0x101) != 0) {
            if (arg1->wait++ > 0x1E) {
                func_0027FAB0(arg1->text);
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x104:
        SzDuel_SetPlayerCur(0, 3, 6);
        if (arg1->wait++ > 0x1E) {
            func_0027FAB0(arg1->text);
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0xAE:
    case 0xDE:
    case 0xE3:
        if (tutorial_model_ready(1) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(0x101) != 0) {
            if (arg1->wait++ > 0x1E) {
                func_0027FAB0(arg1->text);
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x4:
        if (tutorial_model_ready(1) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(2) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(3) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(4) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(5) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x12:
    case 0x2E:
    case 0x3C:
    case 0x59:
    case 0x83:
    case 0xF1:
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            if (arg1->step == 0x83) {
                SzDuel_SetPlayerCur(0, 3, 3);
            } else if (arg1->step == 0x3C || arg1->step == 0x59) {
                SzDuel_SetPlayerCur(0, 3, 4);
            } else {
                SzDuel_SetPlayerCur(0, 3, 6);
            }
            arg1->step++;
        }
        break;
    case 0x44:
        if (tutorial_model_ready(0x101) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(0x102) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(0x103) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
                SzDuel_SetPlayerCur(0, 3, 4);
            }
        }
        break;
    case 0x25:
        if (arg1->wait++ > 0x1E) {
            SzDuel_CalcSummonPower(0, 4, 0xC);
            SzDuel_CalcSummonPower(1, 4, 0xC);
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x32:
    case 0x77:
    case 0x90:
    case 0xA3:
        if (tutorial_model_ready(1) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x6D:
        if (tutorial_model_ready(1) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0xBB:
        SzDuel_SetPlayerCur(0, 3, 5);
        if (tutorial_model_ready(1) != 0 TUTORIAL_WAIT_AND tutorial_model_ready(2) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x9E:
        SzDuel_SetPlayerCur(0, 3, 5);
        if (arg1->wait++ > 0x1E) {
            func_0027FAB0(arg1->text);
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x69:
    case 0xAA:
    case 0xB7:
    case 0xCB:
    case 0xCF:
    case 0xD8:
        SzDuel_SetPlayerCur(0, 3, 3);
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x5:
    case 0x13:
    case 0x2F:
    case 0x33:
    case 0x3D:
    case 0x45:
    case 0x5A:
    case 0x6A:
    case 0x91:
    case 0x9B:
    case 0xAB:
    case 0xAF:
    case 0xB8:
    case 0xBC:
    case 0xCC:
    case 0xEE:
    case 0x101:
    case 0x105:
        switch (arg1->step) {
        case 0x5:
        case 0x13:
        case 0x2F:
        case 0x45:
        case 0x5A:
        case 0x6A:
        case 0x9B:
        case 0xAB:
        case 0xAF:
        case 0xB8:
        case 0xBC:
        case 0xCC:
        case 0xEE:
        case 0x101:
        case 0x105:
            break;
        case 0x33:
        case 0x3D:
            TaTuto_FocusUnit_00175BA0(0x9C);
            break;
        case 0x91:
            arg1->step = 0x9B;
            break;
        }
        if (func_0027F890(8, 1, 1) == 1) {
            SzDuel_SetWindowDisp(1);
            arg1->step++;
            arg1->wait = 0;
        }
        break;
    case 0x26:
    case 0x6E:
    case 0x78:
    case 0x84:
    case 0x9F:
    case 0xA4:
    case 0xD0:
    case 0xD9:
    case 0xDF:
    case 0xE4:
    case 0xF2:
    case 0x118:
        switch (arg1->step) {
        case 0x26:
        case 0x6E:
        case 0x78:
        case 0x84:
        case 0xA4:
        case 0xD0:
        case 0xD9:
        case 0xE4:
        case 0xF2:
        case 0x118:
            flag = 1;
            break;
        case 0x9F:
            flag = 0;
            TaTuto_FocusUnit_00175BA0(0x170);
            break;
        case 0xDF:
            flag = 0;
            TaTuto_FocusUnit_00175BA0(0x1D);
            break;
        }
        if (func_0027F890(0x10, 1, 1) == 1) {
            if (flag) {
                SzDuel_SetWindowDisp(1);
            }
            arg1->step++;
            arg1->wait = 0;
            if (arg1->step == 0xD1) {
                arg1->step = 0x92;
            }
        }
        break;
    case 0x7:
    case 0x15:
    case 0x1E:
    case 0x22:
    case 0x27:
    case 0x2B:
    case 0x70:
    case 0x7A:
    case 0x92:
    case 0xDB:
    case 0xE8:
    case 0xF4:
    case 0x107:
        switch (arg1->step) {
        case 0x7:
            x = -0xE8;
            y = -0x78;
            break;
        case 0x15:
        case 0x1E:
        case 0x22:
        case 0x27:
        case 0x2B:
            x = -0xE8;
            y = -0x88;
            break;
        case 0x70:
            x = 0xA0;
            y = 0xC8;
            break;
        case 0x7A:
            x = 0xD2;
            y = 0xB4;
            break;
        case 0x92:
        case 0xDB:
            x = 0xD8;
            y = 0xD2;
            break;
        case 0xE8:
            x = -0x28;
            y = 0xD2;
            break;
        case 0xF4:
            x = 0xB4;
            y = 0xB4;
            break;
        case 0x107:
            x = 0x78;
            y = 0xB4;
            break;
        default:
            y = 0;
            x = 0;
            break;
        }
        func_0027F630(arg1, 0xA, 0x800, x, y);
        if (arg1->timer++ > 0x3C) {
            SzDuel_CloseHandCursor();
            arg1->wait = 0;
            arg1->timer = 0;
            arg1->step++;
        }
        break;
    case 0x9:
    case 0xA:
    case 0xB:
    case 0xC:
    case 0xD:
    case 0xE:
    case 0xF:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x20:
    case 0x21:
    case 0x29:
    case 0x2A:
    case 0x35:
    case 0x36:
    case 0x37:
    case 0x38:
    case 0x39:
    case 0x3F:
    case 0x40:
    case 0x41:
    case 0x47:
    case 0x48:
    case 0x49:
    case 0x4A:
    case 0x4C:
    case 0x4D:
    case 0x4E:
    case 0x4F:
    case 0x50:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x55:
    case 0x56:
    case 0x5C:
    case 0x5D:
    case 0x5E:
    case 0x5F:
    case 0x61:
    case 0x62:
    case 0x63:
    case 0x64:
    case 0x65:
    case 0x66:
    case 0x72:
    case 0x73:
    case 0x74:
    case 0x7C:
    case 0x7E:
    case 0x7F:
    case 0x80:
    case 0x86:
    case 0xA5:
    case 0xA6:
    case 0xA7:
    case 0xB2:
    case 0xB3:
    case 0xB4:
    case 0xBE:
    case 0xBF:
    case 0xC0:
    case 0xC1:
    case 0xC3:
    case 0xC4:
    case 0xC5:
    case 0xC6:
    case 0xC7:
    case 0xC8:
    case 0xD2:
    case 0xD3:
    case 0xD4:
    case 0xD5:
    case 0xE6:
    case 0xE7:
    case 0xEA:
    case 0xF6:
    case 0xF7:
    case 0xF8:
    case 0xFA:
    case 0xFB:
    case 0xFC:
    case 0xFD:
    case 0x10F:
    case 0x11A:
    case 0x11B:
    case 0x11C:
        if (arg1->wait++ > 0xC) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x9:
            case 0x17:
            case 0xF6:
                return 0x80;
            case 0xA:
            case 0x18:
            case 0x35:
            case 0x36:
            case 0x38:
            case 0x40:
            case 0x49:
            case 0x4F:
            case 0x55:
            case 0x5E:
            case 0x65:
            case 0x73:
            case 0x7E:
            case 0x7F:
            case 0xA6:
            case 0xB3:
            case 0xC0:
            case 0xC7:
            case 0xE7:
            case 0xF7:
            case 0x11B:
                return 0x1000;
            case 0xB:
            case 0xE:
            case 0xF:
            case 0x19:
            case 0x1C:
            case 0x1D:
            case 0x37:
            case 0x39:
            case 0x3F:
            case 0x41:
            case 0x48:
            case 0x4A:
            case 0x4E:
            case 0x50:
            case 0x54:
            case 0x56:
            case 0x5D:
            case 0x5F:
            case 0x64:
            case 0x66:
            case 0x72:
            case 0x74:
            case 0x7C:
            case 0x80:
            case 0x86:
            case 0xA5:
            case 0xA7:
            case 0xB2:
            case 0xB4:
            case 0xBF:
            case 0xC1:
            case 0xC6:
            case 0xC8:
            case 0xE6:
            case 0xEA:
            case 0xF8:
            case 0x11A:
            case 0x11C:
                return 0x40;
            case 0xC:
            case 0xD:
            case 0x1A:
            case 0x1B:
            case 0x4C:
            case 0x52:
            case 0x62:
            case 0x63:
            case 0xC4:
            case 0xC5:
            case 0xFA:
            case 0xFB:
            case 0xFC:
            case 0xFD:
                return 0x2000;
            case 0x47:
            case 0x5C:
            case 0xBE:
                return 0x8000;
            case 0x4D:
            case 0x53:
            case 0x61:
            case 0xC3:
                return 0x4000;
            case 0x20:
            case 0x21:
            case 0x29:
            case 0x2A:
            case 0xD2:
            case 0xD3:
            case 0xD4:
            case 0xD5:
            case 0x10F:
                return 0x800;
            }
        }
        break;
    case 0x88:
    case 0x89:
    case 0x8A:
    case 0x8B:
    case 0x8C:
    case 0x109:
    case 0x10A:
    case 0x10B:
    case 0x10C:
    case 0x10E:
    case 0x110:
    case 0x111:
    case 0x112:
    case 0x113:
    case 0x115:
        if (arg1->wait++ > 0x3C) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x88:
            case 0x8A:
            case 0x8C:
                return 2;
            case 0x89:
            case 0x8B:
                return 1;
            case 0x109:
            case 0x110:
                return 0x10;
            case 0x10A:
            case 0x10B:
            case 0x10C:
            case 0x111:
            case 0x112:
            case 0x113:
                return 0x4000;
            case 0x10E:
                return 0x20;
            case 0x115:
                return 0x800;
            }
        }
        break;
    case 0xA0:
        SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x170));
        if (arg1->wait++ > 0x3C) {
            SzDuel_SetWindowDisp(1);
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0xE0:
        SzDuel_OpenMsgPopup(0, -0x78, 0x50, SzDuel_GetMsgName(0x1D));
        if (arg1->wait++ > 0x3C) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x8D:
        arg1->step++;
        break;
    case 0x93:
        arg1->step = 0xD1;
        break;
    case 0x94:
        arg1->step++;
        return 0x20;
    case 0x95:
        arg1->step = 0xFF;
        return 0x20;
    default:
        return -1;
    }
    return 0;
}

/* Gives side 0 a fixed starting hand for event duel `arg0`. */
void func_00178320(s32 arg0) {
    switch ((u16)arg0) {
    case 0x25:
    case 0x3B:
    case 0xD0:
        SzDuel_InitHand(0);
        SzDuel_AddHand(0, 0x141);
        SzDuel_AddHand(0, 0x7);
        SzDuel_AddHand(0, 0x9C);
        SzDuel_AddHand(0, 0xF9);
        SzDuel_AddHand(0, 0x126);
        break;
    case 0x48:
        SzDuel_InitHand(0);
        SzDuel_AddHand(0, 0xF);
        SzDuel_AddHand(0, 0x5);
        SzDuel_AddHand(0, 0x9C);
        SzDuel_AddHand(0, 0xF9);
        SzDuel_AddHand(0, 0x126);
        break;
    case 0x5D:
    case 0xAC:
        SzDuel_InitHand(0);
        SzDuel_AddHand(0, 0x141);
        SzDuel_AddHand(0, 0x7);
        SzDuel_AddHand(0, 0x9C);
        SzDuel_AddHand(0, 0xF9);
        SzDuel_AddHand(0, 0x2FE);
        break;
    case 0x71:
        SzDuel_InitHand(0);
        SzDuel_AddHand(0, 0x141);
        SzDuel_AddHand(0, 0x7);
        SzDuel_AddHand(0, 0x9C);
        SzDuel_AddHand(0, 0xF9);
        SzDuel_AddHand(0, 0x2F0);
        break;
    case 0x87:
        SzDuel_InitHand(0);
        SzDuel_AddHand(0, 0x141);
        SzDuel_AddHand(0, 0x7);
        SzDuel_AddHand(0, 0x9C);
        SzDuel_AddHand(0, 0x2FE);
        SzDuel_AddHand(0, 0x2FE);
        break;
    case 0x98:
        SzDuel_InitHand(0);
        SzDuel_AddHand(0, 0xF);
        SzDuel_AddHand(0, 0x5);
        SzDuel_AddHand(0, 0x126);
        SzDuel_AddHand(0, 0x2FE);
        SzDuel_AddHand(0, 0x2FE);
        break;
    }
    SzDuel_PackHand(0);
}

typedef struct Tutorial_00178590 {
    u8 pad0[0x162];
    u16 timer;
    u8 pad164[0x3E];
    u16 step;
    u16 wait;
    u8 pad1A6[0xA];
    u8 text[1];
} Tutorial_00178590;

/* Runs one frame of tutorial lesson 4. `event` is the duel event (kind in bits 8-15). */
s32 TaTuto_Lesson4(s32 event, void *tutorial) {
#ifndef DOTR_DREAMCAST
    extern void SzPad_SetAnalogInfo();
#endif
    extern void func_00178320();
#ifndef DOTR_DREAMCAST
    extern void func_0027F630();
#endif
    extern void TaTuto_DrawTrapArea();
    extern s32 func_0027F890();
#ifndef DOTR_DREAMCAST
    extern void func_0027FA30();
    extern void func_0027FAB0();
#endif
    extern s32 func_0027FC20();
    Tutorial_00178590 *arg1 = tutorial;
    s32 x;
    s32 y;
    u16 flag = 0;
    u16 first;
    u16 last;
    u16 kind;
    s32 lo;
    s32 hi;
    s32 t;

    if (SzDuel_GetWindowDisp() != 0) {
        SzDuel_SetWindowDraw(1);
    } else {
        SzDuel_SetWindowDraw(0);
    }
    SzPad_SetAnalogInfo(0, 0, 0x80);
    SzPad_SetAnalogInfo(0, 1, 0x80);
    SzPad_SetAnalogInfo(0, 2, 0x80);
    SzPad_SetAnalogInfo(0, 3, 0x80);
    if (SzPad_Check(0, 0, 0x800) != 0) {
        return -2;
    }
    switch (arg1->step) {
    case 0x0:
        SzDuel_SetIgnoreJudge(1);
        arg1->step = 2;
        break;
    case 0x1:
        if (SzEffect_IsModelStandby2(0) != 0) {
            if (SzEffect_IsModelStandby2(0x100) != 0) {
                arg1->step = 0xD0;
            }
        }
        break;
    case 0x2:
    case 0x7:
    case 0xB:
    case 0x11:
    case 0x13:
    case 0x18:
    case 0x24:
    case 0x31:
    case 0x33:
    case 0x35:
    case 0x3A:
    case 0x41:
    case 0x47:
    case 0x4E:
    case 0x52:
    case 0x57:
    case 0x59:
    case 0x5C:
    case 0x60:
    case 0x68:
    case 0x70:
    case 0x77:
    case 0x7A:
    case 0x7D:
    case 0x86:
    case 0x8D:
    case 0x97:
    case 0x9E:
    case 0xA8:
    case 0xAB:
    case 0xAF:
    case 0xB3:
    case 0xB7:
    case 0xBB:
    case 0xBF:
    case 0xC4:
    case 0xC7:
    case 0xCB:
    case 0xCF:
    case 0xD3:
    case 0xD5:
    case 0xD7:
    case 0xD9:
    case 0xDB:
    case 0xDE:
    case 0xE3:
    case 0xE6:
    case 0xEA:
    case 0xEC:
    case 0xEE:
    case 0xF1:
    case 0xF5:
    case 0xF9:
    case 0xFE:
    case 0x103:
    case 0x107:
    case 0x10A:
    case 0x110:
    case 0x114:
    case 0x116:
    case 0x11B:
    case 0x11F:
    case 0x121:
    case 0x123:
    case 0x126:
    case 0x12B:
    case 0x12F:
    case 0x132:
    case 0x136:
    case 0x139:
    case 0x13F:
    case 0x141:
        switch (arg1->step) {
        case 0x141:
            first = 0x1E4;
            last = 0x1E4;
            kind = 1;
            break;
        case 0x13F:
            first = 0x1E1;
            last = 0x1E3;
            kind = 6;
            break;
        case 0x139:
            first = 0x1E0;
            last = 0x1E0;
            kind = 0;
            break;
        case 0x136:
            first = 0x1DA;
            last = 0x1DF;
            kind = 0;
            break;
        case 0x132:
            first = 0x1D8;
            last = 0x1D9;
            kind = 1;
            break;
        case 0x12F:
            first = 0x1D3;
            last = 0x1D7;
            kind = 0;
            break;
        case 0x12B:
            first = 0x1CD;
            last = 0x1D2;
            kind = 3;
            break;
        case 0x126:
            first = 0x1CB;
            last = 0x1CC;
            kind = 3;
            break;
        case 0x123:
            first = 0x1CA;
            last = 0x1CA;
            kind = 0;
            break;
        case 0x121:
            first = 0x1C9;
            last = 0x1C9;
            kind = 0;
            break;
        case 0x11F:
            first = 0x1C8;
            last = 0x1C8;
            kind = 0;
            break;
        case 0x11B:
            first = 0x1C4;
            last = 0x1C7;
            kind = 3;
            break;
        case 0x116:
            first = 0x1C3;
            last = 0x1C3;
            kind = 5;
            break;
        case 0x114:
            first = 0x1C2;
            last = 0x1C2;
            kind = 4;
            break;
        case 0x110:
            first = 0x1C0;
            last = 0x1C1;
            kind = 3;
            break;
        case 0x10A:
            first = 0x1BC;
            last = 0x1BF;
            kind = 2;
            break;
        case 0x107:
            first = 0x1BA;
            last = 0x1BB;
            kind = 0;
            break;
        case 0x103:
            first = 0x1B9;
            last = 0x1B9;
            kind = 0;
            break;
        case 0xFE:
            first = 0x1B8;
            last = 0x1B8;
            kind = 1;
            break;
        case 0xF9:
            first = 0x1B7;
            last = 0x1B7;
            kind = 0;
            break;
        case 0xF5:
            first = 0x1B3;
            last = 0x1B6;
            kind = 0;
            break;
        case 0xF1:
            first = 0x1B1;
            last = 0x1B2;
            kind = 1;
            break;
        case 0xEE:
            first = 0x1B0;
            last = 0x1B0;
            kind = 0;
            break;
        case 0xEC:
            first = 0x1AE;
            last = 0x1AF;
            kind = 0;
            break;
        case 0xEA:
            first = 0x1AD;
            last = 0x1AD;
            kind = 0;
            break;
        case 0xE6:
            first = 0x1AC;
            last = 0x1AC;
            kind = 0;
            break;
        case 0xE3:
            first = 0x1AA;
            last = 0x1AB;
            kind = 0;
            break;
        case 0xDE:
            first = 0x1A8;
            last = 0x1A9;
            kind = 0;
            break;
        case 0xDB:
            first = 0x1A4;
            last = 0x1A7;
            kind = 0;
            break;
        case 0xD9:
            first = 0x1A0;
            last = 0x1A3;
            kind = 0;
            break;
        case 0xD7:
            first = 0x19E;
            last = 0x19F;
            kind = 0;
            break;
        case 0xD5:
            first = 0x19A;
            last = 0x19D;
            kind = 0;
            break;
        case 0xD3:
            first = 0x195;
            last = 0x199;
            kind = 0;
            break;
        case 0xCF:
            first = 0x193;
            last = 0x194;
            kind = 1;
            break;
        case 0xCB:
            first = 0x18C;
            last = 0x192;
            kind = 0;
            break;
        case 0xC7:
            first = 0x187;
            last = 0x18B;
            kind = 1;
            break;
        case 0xC4:
            first = 0x186;
            last = 0x186;
            kind = 0;
            break;
        case 0xBF:
            first = 0x185;
            last = 0x185;
            kind = 0;
            break;
        case 0xBB:
            first = 0x182;
            last = 0x184;
            kind = 0;
            break;
        case 0xB7:
            first = 0x17F;
            last = 0x181;
            kind = 0;
            break;
        case 0xB3:
            first = 0x17E;
            last = 0x17E;
            kind = 1;
            break;
        case 0xAF:
            first = 0x178;
            last = 0x17D;
            kind = 0;
            break;
        case 0xAB:
            first = 0x174;
            last = 0x177;
            kind = 1;
            break;
        case 0xA8:
            first = 0x173;
            last = 0x173;
            kind = 0;
            break;
        case 0x9E:
            first = 0x170;
            last = 0x172;
            kind = 0;
            break;
        case 0x97:
            first = 0x16F;
            last = 0x16F;
            kind = 1;
            break;
        case 0x8D:
            first = 0x16C;
            last = 0x16E;
            kind = 0;
            break;
        case 0x86:
            first = 0x168;
            last = 0x16B;
            kind = 1;
            break;
        case 0x7D:
            first = 0x166;
            last = 0x167;
            kind = 0;
            break;
        case 0x7A:
            first = 0x165;
            last = 0x165;
            kind = 0;
            break;
        case 0x77:
            first = 0x163;
            last = 0x164;
            kind = 0;
            break;
        case 0x70:
            first = 0x162;
            last = 0x162;
            kind = 1;
            break;
        case 0x68:
            first = 0x15F;
            last = 0x161;
            kind = 0;
            break;
        case 0x60:
            first = 0x15E;
            last = 0x15E;
            kind = 0;
            break;
        case 0x5C:
            first = 0x15A;
            last = 0x15D;
            kind = 1;
            break;
        case 0x59:
            first = 0x157;
            last = 0x159;
            kind = 0;
            break;
        case 0x57:
            first = 0x156;
            last = 0x156;
            kind = 0;
            break;
        case 0x52:
            first = 0x155;
            last = 0x155;
            kind = 0;
            break;
        case 0x4E:
            first = 0x151;
            last = 0x154;
            kind = 0;
            break;
        case 0x47:
            first = 0x14F;
            last = 0x150;
            kind = 1;
            break;
        case 0x41:
            first = 0x14D;
            last = 0x14E;
            kind = 0;
            break;
        case 0x3A:
            first = 0x14B;
            last = 0x14C;
            kind = 1;
            break;
        case 0x35:
            first = 0x146;
            last = 0x14A;
            kind = 0;
            break;
        case 0x33:
            first = 0x143;
            last = 0x145;
            kind = 0;
            break;
        case 0x31:
            first = 0x142;
            last = 0x142;
            kind = 0;
            break;
        case 0x24:
            first = 0x141;
            last = 0x141;
            kind = 1;
            break;
        case 0x18:
            first = 0x13E;
            last = 0x140;
            kind = 0;
            break;
        case 0x13:
            first = 0x13D;
            last = 0x13D;
            kind = 0;
            break;
        case 0x11:
            first = 0x139;
            last = 0x13C;
            kind = 0;
            break;
        case 0xB:
            first = 0x138;
            last = 0x138;
            kind = 0;
            break;
        case 0x7:
            first = 0x137;
            last = 0x137;
            kind = 0;
            break;
        case 0x2:
            first = 0x130;
            last = 0x136;
            kind = 0;
            break;
        default:
            first = 0x130;
            last = 0x130;
            kind = 0;
            break;
        }
        if (kind == 2) {
            TaTuto_DrawTrapArea(arg1, 0x1E, 3, 5);
        }
        if (kind == 5) {
            TaTuto_DrawTrapArea(arg1, 0x1E, 2, 6);
        }
        if (func_0027FC20(first + 0x9DC, last + 0x9DC, arg1) == 1) {
            switch (kind) {
            case 6:
                SzDuel_SetWindowDisp(0);
                return 0x20;
            case 5:
                arg1->wait = 0;
                arg1->timer = 0;
                return 0x800;
            case 4:
                return 0x8000;
            case 3:
                return 0x800;
            case 2:
                arg1->wait = 0;
                arg1->timer = 0;
                break;
            case 1:
                SzDuel_SetWindowDisp(0);
                break;
            }
        }
        break;
    case 0x3:
    case 0x4:
    case 0x5:
    case 0x6:
    case 0xF:
    case 0x12:
    case 0x17:
    case 0x22:
    case 0x23:
    case 0x36:
    case 0x37:
    case 0x42:
    case 0x43:
    case 0x44:
    case 0x45:
    case 0x46:
    case 0x4F:
    case 0x50:
    case 0x51:
    case 0x56:
    case 0x5A:
    case 0x5B:
    case 0x69:
    case 0x6A:
    case 0x6B:
    case 0x6C:
    case 0x6D:
    case 0x6E:
    case 0x6F:
    case 0x78:
    case 0x79:
    case 0x7B:
    case 0x7C:
    case 0x8F:
    case 0x92:
    case 0x94:
    case 0x95:
    case 0x96:
    case 0xA9:
    case 0xAA:
    case 0xB0:
    case 0xB1:
    case 0xB2:
    case 0xB8:
    case 0xB9:
    case 0xBA:
    case 0xBC:
    case 0xBD:
    case 0xBE:
    case 0xC0:
    case 0xC1:
    case 0xC2:
    case 0xC3:
    case 0xC5:
    case 0xC6:
    case 0xCC:
    case 0xCD:
    case 0xCE:
    case 0xD4:
    case 0xD6:
    case 0xD8:
    case 0xDA:
    case 0xE4:
    case 0xE5:
    case 0xEB:
    case 0xED:
    case 0x105:
    case 0x106:
    case 0x10B:
    case 0x10F:
    case 0x122:
    case 0x130:
    case 0x131:
    case 0x137:
    case 0x138:
    case 0x13B:
    case 0x13C:
    case 0x13D:
    case 0x13E:
        if (arg1->wait++ > 0xC) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0xEB:
                return 8;
            case 0x13C:
                return 2;
            case 0x79:
            case 0xD4:
            case 0xE5:
            case 0xED:
            case 0x105:
            case 0x137:
            case 0x13E:
                return 0x10;
            case 0x3:
            case 0xB8:
                return 0x80;
            case 0x5:
            case 0x22:
            case 0x23:
            case 0x36:
            case 0x37:
            case 0x45:
            case 0x46:
            case 0x5A:
            case 0x5B:
            case 0x6E:
            case 0x6F:
            case 0x95:
            case 0x96:
            case 0xA9:
            case 0xAA:
            case 0xB0:
            case 0xB2:
            case 0xBA:
            case 0xC5:
            case 0xC6:
            case 0xCC:
            case 0xCE:
            case 0x10F:
            case 0x13B:
            case 0x13D:
                return 0x40;
            case 0x6:
            case 0x43:
            case 0x50:
            case 0x78:
            case 0xBD:
            case 0xC0:
            case 0xC1:
            case 0xC2:
            case 0xCD:
            case 0xE4:
                return 0x2000;
            case 0x6A:
            case 0x6B:
            case 0x6C:
            case 0xB1:
                return 0x8000;
            case 0x4:
            case 0xF:
            case 0x17:
            case 0x42:
            case 0x44:
            case 0x4F:
            case 0x51:
            case 0x56:
            case 0x69:
            case 0x6D:
            case 0x8F:
            case 0x92:
            case 0x94:
            case 0xB9:
            case 0xBE:
            case 0xC3:
                return 0x1000;
            case 0x12:
            case 0x7B:
            case 0x7C:
            case 0xD6:
            case 0xD8:
            case 0xDA:
            case 0x106:
            case 0x122:
            case 0x138:
                return 0x4000;
            case 0x10B:
            case 0x130:
            case 0x131:
                return 0x800;
            }
        }
        break;
    case 0x8:
    case 0x9:
    case 0xA:
    case 0xC:
    case 0xD:
    case 0xE:
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x19:
    case 0x1A:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20:
    case 0x21:
    case 0x28:
    case 0x29:
    case 0x2A:
    case 0x2B:
    case 0x2C:
    case 0x2D:
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x3E:
    case 0x3F:
    case 0x40:
    case 0x4B:
    case 0x4C:
    case 0x4D:
    case 0x53:
    case 0x54:
    case 0x55:
    case 0x61:
    case 0x62:
    case 0x63:
    case 0x64:
    case 0x65:
    case 0x66:
    case 0x67:
    case 0x74:
    case 0x75:
    case 0x76:
    case 0x7E:
    case 0x7F:
    case 0x80:
    case 0x81:
    case 0x82:
    case 0x83:
    case 0x84:
    case 0x85:
    case 0x8A:
    case 0x8B:
    case 0x8C:
    case 0x8E:
    case 0x90:
    case 0x91:
    case 0x93:
    case 0x9B:
    case 0x9C:
    case 0x9D:
    case 0x9F:
    case 0xA0:
    case 0xA1:
    case 0xA2:
    case 0xA3:
    case 0xA4:
    case 0xA5:
    case 0xA6:
    case 0xA7:
    case 0xDC:
    case 0xDD:
    case 0xE0:
    case 0xE1:
    case 0xE2:
    case 0xE7:
    case 0xE8:
    case 0xE9:
    case 0xEF:
    case 0xF0:
    case 0xF6:
    case 0xF7:
    case 0xF8:
    case 0xFA:
    case 0xFB:
    case 0xFC:
    case 0xFD:
    case 0xFF:
    case 0x108:
    case 0x10D:
    case 0x10E:
    case 0x118:
    case 0x119:
    case 0x11A:
    case 0x124:
    case 0x128:
    case 0x129:
    case 0x12A:
    case 0x13A:
        if (arg1->wait++ > 0x6) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x8:
            case 0x9:
            case 0xA:
            case 0x14:
            case 0x15:
            case 0x16:
            case 0x1E:
            case 0x1F:
            case 0x20:
            case 0x2B:
            case 0x2D:
            case 0x2E:
            case 0x2F:
            case 0x53:
            case 0x54:
            case 0x55:
            case 0x64:
            case 0x65:
            case 0x66:
            case 0x67:
            case 0x80:
            case 0x81:
            case 0x82:
            case 0x8E:
            case 0x90:
            case 0x91:
            case 0x93:
            case 0xA0:
            case 0xA2:
            case 0xA4:
            case 0xA6:
            case 0xFB:
            case 0xFC:
                return 0x2000;
            case 0xC:
            case 0xD:
            case 0xE:
            case 0x1C:
            case 0x1A:
            case 0x1B:
            case 0xF6:
                return 0x8000;
            case 0x19:
                return 0x4000;
            case 0x1D:
            case 0x21:
            case 0x29:
            case 0x2C:
            case 0x30:
            case 0x3F:
            case 0x4C:
            case 0x62:
            case 0x75:
            case 0x7F:
            case 0x83:
            case 0x8B:
            case 0x9C:
            case 0x9F:
            case 0xA1:
            case 0xA3:
            case 0xA5:
            case 0xA7:
            case 0xE1:
            case 0xF7:
            case 0x10E:
            case 0x119:
            case 0x129:
                return 0x1000;
            case 0x28:
            case 0x3E:
            case 0x4B:
            case 0x61:
            case 0x74:
            case 0x8A:
            case 0x9B:
            case 0xE0:
                return 0x80;
            case 0x2A:
            case 0x40:
            case 0x4D:
            case 0x63:
            case 0x76:
            case 0x84:
            case 0x85:
            case 0x8C:
            case 0x9D:
            case 0xE2:
            case 0x10D:
            case 0x118:
            case 0x11A:
            case 0x128:
            case 0x12A:
                return 0x40;
            case 0x7E:
            case 0xDC:
            case 0xDD:
            case 0xE7:
            case 0xE8:
            case 0xE9:
            case 0xEF:
            case 0xF0:
            case 0xFA:
            case 0xFF:
            case 0x108:
            case 0x124:
            case 0x13A:
                return 0x20;
            case 0xF8:
            case 0xFD:
                return 0x10;
            }
        }
        break;
    case 0x10:
    case 0x32:
    case 0x34:
    case 0x39:
    case 0x58:
        switch (arg1->step) {
        case 0x10:
            x = -0x9B;
            y = -0x55;
            break;
        case 0x32:
        case 0x39:
            x = -0xE8;
            y = -0x88;
            break;
        case 0x34:
        case 0x58:
            x = 0x68;
            y = -0x82;
            break;
        }
        func_0027F630(arg1, 0xA, 0x800, x, y);
        if (arg1->timer++ > 0x3C) {
            SzDuel_CloseHandCursor();
            arg1->wait = 0;
            arg1->timer = 0;
            arg1->step++;
        }
        break;
    case 0x5D:
    case 0xAC:
    case 0xC8:
    case 0xD0:
    case 0xF2:
    case 0x133:
    case 0x140:
        if (func_0027F890(8, -1, 0) == 1) {
            arg1->wait = 0;
                switch (arg1->step++) {
            case 0x5D:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0xAC:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                SzDuel_AddUnit(0, 3, 4, 7, 0);
                SzDuel_AddUnit(0, 4, 4, 0x126, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(0, 2, 4, 1);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                break;
            case 0xC8:
                SzDuel_CalcSummonPower(0, 4, 8);
                SzDuel_AddUnit(0, 2, 5, 0x11D, 0);
                SzDuel_AddUnit(0, 4, 5, 5, 0);
                SzDuel_AddUnit(0, 2, 6, 0x1A7, 0);
                SzDuel_AddUnit(0, 4, 6, 0x141, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(0, 2, 4, 1);
                SzDuel_SetUnitStatus(0, 3, 4, 1);
                SzDuel_SetUnitStatus(0, 4, 4, 1);
                SzDuel_SetUnitStatus(0, 5, 4, 1);
                break;
            case 0xD0:
                SzDuel_DelUnit(0, 1);
                SzDuel_DelUnit(0, 2);
                SzDuel_DelUnit(0, 3);
                SzDuel_DelUnit(0, 4);
                SzDuel_DelUnit(0, 5);
                SzDuel_AddUnit(0, 3, 3, 0x9C, 0);
                SzData_SetRankDirect(0, 0x9C, 0xC);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                func_00178320((u16)(arg1->step - 1));
                break;
            case 0xF2:
                SzDuel_DelUnit(0, 1);
                SzDuel_AddUnit(0, 2, 5, 0x321, 0);
                SzDuel_AddUnit(0, 4, 5, 0x33B, 0);
                SzDuel_SetUnitStatus(0, 6, 4, 1);
                SzDuel_SetUnitStatus(0, 7, 4, 1);
                SzDuel_MoveUnit(0, 0, 3, 6);
                break;
            case 0x133:
                SzDuel_DelUnit(0, 6);
                SzDuel_AddUnit(0, 2, 3, 0, 0);
                SzDuel_AddUnit(0, 3, 3, 0, 0);
                SzDuel_AddUnit(0, 4, 3, 0, 0);
                SzDuel_AddUnit(0, 3, 4, 0x345, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                SzDuel_SetUnitStatus(0, 2, 4, 1);
                SzDuel_SetUnitStatus(0, 3, 4, 1);
                break;
            case 0x140:
                break;
            }
        }
        break;
    case 0x25:
    case 0x3B:
    case 0x48:
    case 0x71:
    case 0x87:
    case 0x98:
    case 0xB4:
    case 0x100:
    case 0x111:
    case 0x11C:
    case 0x12C:
        if (arg1->step == 0x111 || arg1->step == 0x11C || arg1->step == 0x12C) {
            SzDuel_SetWindowDisp(0);
        }
        if (func_0027F890(0x10, -1, 0) == 1) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x25:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0x3B:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0x48:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0x71:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0x87:
                SzDuel_DelUnit(0, 1);
                SzDuel_DelUnit(0, 6);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0x98:
                SzDuel_DelUnit(0, 1);
                SzDuel_CalcSummonPower(0, 4, 8);
                func_00178320((u16)(arg1->step - 1));
                SzDuel_SetHandPhase(0, 1);
                SzDuel_SetPlayerCur(0, 3, 6);
                break;
            case 0xB4:
                SzDuel_DelUnit(0, 1);
                SzDuel_DelUnit(0, 2);
                SzDuel_AddUnit(0, 3, 5, 0x126, 0);
                SzDuel_SetUnitStatus(0, 1, 4, 1);
                break;
            case 0x100:
                SzDuel_DelUnit(0, 6);
                SzDuel_DelUnit(0, 7);
                SzDuel_AddUnit(0, 3, 5, 0x321, 0);
                SzDuel_AddUnit(1, 3, 3, 3, 0);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                break;
            case 0x111:
                SzDuel_DelUnit(1, 1);
                SzDuel_AddUnit(1, 3, 5, 3, 0);
                SzDuel_AddUnit(0, 2, 6, 0x321, 0);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                break;
            case 0x11C:
                SzDuel_DelUnit(1, 1);
                SzDuel_AddUnit(0, 0, 6, 0x33B, 0);
                SzDuel_AddUnit(1, 3, 5, 3, 0);
                SzDuel_AddUnit(1, 2, 4, 5, 0);
                SzDuel_AddUnit(1, 2, 5, 0xC, 0);
                SzDuel_SetUnitStatus(1, 1, 4, 1);
                SzDuel_SetUnitStatus(1, 2, 4, 1);
                SzDuel_SetUnitStatus(1, 3, 4, 1);
                break;
            case 0x12C:
                SzDuel_AddUnit(0, 3, 3, 0x321, 0);
                SzDuel_SetUnitStatus(0, 6, 4, 1);
                break;
            }
        }
        break;
    case 0x26:
    case 0x3C:
    case 0x49:
    case 0x5E:
    case 0x72:
    case 0x88:
    case 0x99:
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0xAD:
        SzDuel_SetPlayerCur(0, 4, 4);
        if ((tutorial_model_ready(1) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(2) != 0)) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0xB5:
        SzDuel_SetPlayerCur(0, 3, 6);
        if (tutorial_model_ready(1) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0xC9:
        SzDuel_SetPlayerCur(0, 3, 6);
        if ((tutorial_model_ready(2) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(3) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(4) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(5) != 0)) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0xD1:
        SzDuel_SetPlayerCur(0, 3, 3);
        if (tutorial_model_ready(1) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0xF3:
        SzDuel_SetPlayerCur(0, 3, 6);
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x101:
        SzDuel_SetPlayerCur(0, 3, 3);
        if (tutorial_model_ready(0x101) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x112:
        SzDuel_SetPlayerCur(0, 3, 6);
        if (tutorial_model_ready(0x101) != 0) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x11D:
        SzDuel_SetPlayerCur(0, 3, 6);
        if ((tutorial_model_ready(0x101) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(0x102) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(0x103) != 0)) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x12D:
        SzDuel_SetPlayerCur(0, 3, 3);
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x134:
        SzDuel_SetPlayerCur(0, 3, 4);
        if ((tutorial_model_ready(1) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(2) != 0) TUTORIAL_WAIT_AND (tutorial_model_ready(3) != 0)) {
            if (arg1->wait++ > 0x1E) {
                arg1->wait = 0;
                arg1->step++;
            }
        }
        break;
    case 0x5F:
    case 0xAE:
    case 0xCA:
    case 0xD2:
    case 0xF4:
    case 0x135:
        switch (arg1->step) {
        case 0x5F:
        case 0xAE:
        case 0xCA:
        case 0xD2:
        case 0xF4:
        case 0x135:
            flag = 1;
            break;
        }
        if (func_0027F890(8, 1, 1) == 1) {
            if (flag) {
                SzDuel_SetWindowDisp(1);
            }
            arg1->step++;
            arg1->wait = 0;
        }
        break;
    case 0x27:
    case 0x3D:
    case 0x4A:
    case 0x73:
    case 0x89:
    case 0x9A:
    case 0xB6:
    case 0x102:
    case 0x113:
    case 0x11E:
    case 0x12E:
        switch (arg1->step) {
        case 0x27:
        case 0x3D:
        case 0x4A:
        case 0x73:
        case 0x89:
        case 0x9A:
        case 0xB6:
        case 0x102:
        case 0x113:
        case 0x11E:
        case 0x12E:
            flag = 1;
            break;
        }
        if (func_0027F890(0x10, 1, 1) == 1) {
            if (flag) {
                SzDuel_SetWindowDisp(1);
            }
            arg1->step++;
            arg1->wait = 0;
        }
        break;
    case 0x38:
        arg1->step++;
        break;
    case 0xDF:
        lo = event & 0xFF;
        t = event & 0xFFFF;
        if (lo > 4) {
            return 0x8000;
        }
        if (lo <= 3) {
            return 0x2000;
        }
        hi = t >> 8;
        if (hi > 6) {
            return 0x1000;
        }
        if (hi <= 5) {
            return 0x4000;
        }
        arg1->step++;
        break;
    case 0x104:
        lo = event & 0xFF;
        t = event & 0xFFFF;
        if (lo > 3) {
            return 0x8000;
        }
        if (lo <= 2) {
            return 0x2000;
        }
        hi = t >> 8;
        if (hi > 5) {
            return 0x1000;
        }
        if (hi <= 4) {
            return 0x4000;
        }
        arg1->step++;
        break;
    case 0x117:
    case 0x127:
        lo = event & 0xFF;
        t = event & 0xFFFF;
        if (lo > 3) {
            return 0x2000;
        }
        if (lo <= 2) {
            return 0x8000;
        }
        hi = t >> 8;
        if (hi > 5) {
            return 0x4000;
        }
        if (hi <= 4) {
            return 0x1000;
        }
        arg1->step++;
        break;
    case 0x10C:
        lo = event & 0xFF;
        t = event & 0xFFFF;
        if (lo > 3) {
            return 0x2000;
        }
        if (lo <= 2) {
            return 0x8000;
        }
        hi = t >> 8;
        if (hi > 3) {
            return 0x4000;
        }
        if (hi <= 2) {
            return 0x1000;
        }
        arg1->step++;
        break;
    case 0x109:
        TaTuto_DrawTrapArea(arg1, 0x1E, 3, 5);
        if (arg1->wait++ > 0x3C) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x115:
        TaTuto_DrawTrapArea(arg1, 0x1E, 2, 6);
        if (arg1->wait++ > 0x3C) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x120:
        lo = event & 0xFF;
        t = event & 0xFFFF;
        if (lo > 0) {
            return 0x8000;
        }
        if (lo < 0) {
            return 0x2000;
        }
        hi = t >> 8;
        if (hi > 6) {
            return 0x1000;
        }
        if (hi <= 5) {
            return 0x4000;
        }
        SzDuel_SetPlayerCur(0, 0, 6);
        arg1->step++;
        return 0x10;
    case 0x125:
        lo = event & 0xFF;
        t = event & 0xFFFF;
        if (lo > 3) {
            return 0x8000;
        }
        if (lo <= 2) {
            return 0x2000;
        }
        hi = t >> 8;
        if (hi > 6) {
            return 0x1000;
        }
        if (hi <= 5) {
            return 0x4000;
        }
        arg1->step++;
        break;
    default:
        return -1;
    }
    return 0;
}

typedef struct Tutorial_0017AA70 {
    u8 pad0[0x162];
    u16 timer;
    u8 pad164[0x3E];
    u16 step;
    u16 wait;
} Tutorial_0017AA70;

/* Runs one frame of tutorial lesson 5. `event` is the duel event (kind in bits 8-15). */
s32 TaTuto_Lesson5(s32 event, void *tutorial) {
#ifndef DOTR_DREAMCAST
    extern void SzPad_SetAnalogInfo();
    extern void func_0027F630();
#endif
    extern s32 func_0027F890();
    extern s32 func_0027FC20();
    Tutorial_0017AA70 *arg1 = tutorial;
    s32 x;
    s32 y;
    u16 flag = 0;
    u16 first;
    u16 last;
    u16 kind;

    if (SzDuel_GetWindowDisp() != 0) {
        SzDuel_SetWindowDraw(1);
    } else {
        SzDuel_SetWindowDraw(0);
    }
    SzPad_SetAnalogInfo(0, 0, 0x80);
    SzPad_SetAnalogInfo(0, 1, 0x80);
    SzPad_SetAnalogInfo(0, 2, 0x80);
    SzPad_SetAnalogInfo(0, 3, 0x80);
    if (SzPad_Check(0, 0, 0x800) != 0) {
        return -2;
    }
    switch (arg1->step) {
    case 0x0:
        arg1->step = 2;
        break;
    case 0x1:
        if (SzEffect_IsModelStandby2(0) != 0) {
            if (SzEffect_IsModelStandby2(0x100) != 0) {
                arg1->step = 0x35;
            }
        }
        break;
    case 0x2:
    case 0xA:
    case 0xD:
    case 0x11:
    case 0x13:
    case 0x19:
    case 0x1C:
    case 0x20:
    case 0x22:
    case 0x24:
    case 0x27:
    case 0x2A:
    case 0x2E:
    case 0x30:
    case 0x32:
    case 0x36:
    case 0x39:
    case 0x3C:
    case 0x3E:
    case 0x40:
    case 0x42:
    case 0x44:
        switch (arg1->step) {
        case 0x44:
            first = 0x20C;
            last = 0x20C;
            kind = 0;
            break;
        case 0x42:
            first = 0x20A;
            last = 0x20B;
            kind = 1;
            break;
        case 0x40:
            first = 0x209;
            last = 0x209;
            kind = 0;
            break;
        case 0x3E:
            first = 0x208;
            last = 0x208;
            kind = 0;
            break;
        case 0x3C:
            first = 0x206;
            last = 0x207;
            kind = 0;
            break;
        case 0x39:
            first = 0x205;
            last = 0x205;
            kind = 0;
            break;
        case 0x36:
            first = 0x202;
            last = 0x204;
            kind = 0;
            break;
        case 0x32:
            first = 0x201;
            last = 0x201;
            kind = 1;
            break;
        case 0x30:
            first = 0x200;
            last = 0x200;
            kind = 0;
            break;
        case 0x2E:
            first = 0x1FD;
            last = 0x1FF;
            kind = 0;
            break;
        case 0x2A:
            first = 0x1FA;
            last = 0x1FC;
            kind = 2;
            break;
        case 0x27:
            first = 0x1F8;
            last = 0x1F9;
            kind = 0;
            break;
        case 0x24:
            first = 0x1F4;
            last = 0x1F7;
            kind = 0;
            break;
        case 0x22:
            first = 0x1F3;
            last = 0x1F3;
            kind = 0;
            break;
        case 0x20:
            first = 0x1F1;
            last = 0x1F2;
            kind = 0;
            break;
        case 0x1C:
            first = 0x1EF;
            last = 0x1F0;
            kind = 2;
            break;
        case 0x19:
            first = 0x1EE;
            last = 0x1EE;
            kind = 0;
            break;
        case 0x13:
            first = 0x1EC;
            last = 0x1ED;
            kind = 0;
            break;
        case 0x11:
            first = 0x1EA;
            last = 0x1EB;
            kind = 0;
            break;
        case 0xD:
            first = 0x1E9;
            last = 0x1E9;
            kind = 2;
            break;
        case 0xA:
            first = 0x1E7;
            last = 0x1E8;
            kind = 0;
            break;
        case 0x2:
            first = 0x1E5;
            last = 0x1E6;
            kind = 0;
            break;
        default:
            first = 0x1E5;
            last = 0x1E5;
            kind = 0;
            break;
        }
        if (func_0027FC20(first + 0x9DC, last + 0x9DC, arg1) == 1) {
            switch (kind) {
            case 2:
                SzDuel_SetWindowDisp(0);
                return 0x20;
            case 1:
                SzDuel_SetWindowDisp(0);
                break;
            }
        }
        break;
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x21:
        if (arg1->wait++ > 0xC) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x21:
                return 4;
            case 0x14:
            case 0x16:
                return 0x2000;
            case 0x15:
            case 0x17:
                return 0x8000;
            case 0x18:
                break;
            }
        }
        break;
    case 0x3:
    case 0x4:
    case 0x5:
    case 0x6:
    case 0x7:
    case 0x8:
    case 0x9:
    case 0xB:
    case 0xC:
    case 0x12:
    case 0x1A:
    case 0x25:
    case 0x28:
    case 0x2F:
    case 0x31:
    case 0x41:
        if (arg1->wait++ > 0x6) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x2F:
            case 0x31:
                return 1;
            case 0x1A:
                return 0x10;
            case 0x12:
                return 8;
            case 0x3:
            case 0xC:
                return 0x80;
            case 0x4:
                return 0x1000;
            case 0x5:
            case 0x8:
            case 0x9:
                return 0x40;
            case 0x6:
            case 0x7:
                return 0x2000;
            case 0xB:
            case 0x25:
            case 0x28:
                return 0x4000;
            case 0x41:
                return 0x600;
            }
        }
        break;
    case 0x1B:
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0x1B:
                return 0x20;
            }
        }
        break;
    case 0xE:
    case 0x1D:
    case 0x2B:
    case 0x33:
    case 0x43:
        if (func_0027F890(0x10, -1, 0) == 1) {
            arg1->wait = 0;
            switch (arg1->step++) {
            case 0xE:
                SzDuel_DelUnit(0, 1);
                break;
            case 0x1D:
            case 0x2B:
            case 0x33:
            case 0x43:
                break;
            }
        }
        break;
    case 0xF:
    case 0x1E:
    case 0x2C:
    case 0x34:
        if (arg1->wait++ > 0x1E) {
            arg1->wait = 0;
            arg1->step++;
        }
        break;
    case 0x10:
    case 0x1F:
    case 0x2D:
    case 0x35:
        switch (arg1->step) {
        case 0x10:
        case 0x1F:
        case 0x2D:
        case 0x35:
            flag = 1;
            break;
        }
        if (func_0027F890(0x10, 1, 1) == 1) {
            if (flag) {
                SzDuel_SetWindowDisp(1);
            }
            arg1->step++;
            arg1->wait = 0;
        }
        break;
    case 0x23:
    case 0x26:
    case 0x29:
        switch (arg1->step) {
        case 0x23:
            arg1->step = 0x26;
            return 0;
        case 0x26:
            x = -0x48;
            y = 0x14;
            break;
        case 0x29:
            x = -0xA8;
            y = 0x3C;
            break;
        }
        func_0027F630(arg1, 0xA, 0x800, x, y);
        if (arg1->timer++ > 0x3C) {
            SzDuel_CloseHandCursor();
            arg1->wait = 0;
            arg1->timer = 0;
            arg1->step++;
        }
        break;
    case 0x37:
        SzPad_SetAnalogInfo(0, 2, 0);
        if (arg1->timer++ > 0x6) {
            arg1->wait = 0;
            arg1->timer = 0;
            arg1->step++;
        }
        break;
    case 0x38:
        if (arg1->timer++ >= 0xC) {
            SzPad_SetAnalogInfo(0, 2, 0xFF);
            if (arg1->timer > 0x12) {
                arg1->wait = 0;
                arg1->timer = 0;
                arg1->step++;
            }
        }
        break;
    case 0x3A:
        SzPad_SetAnalogInfo(0, 3, 0xFF);
        if (arg1->timer++ > 0x6) {
            arg1->wait = 0;
            arg1->timer = 0;
            arg1->step++;
        }
        break;
    case 0x3B:
        if (arg1->timer++ >= 0xC) {
            SzPad_SetAnalogInfo(0, 3, 0);
            if (arg1->timer > 0x12) {
                arg1->wait = 0;
                arg1->timer = 0;
                arg1->step++;
            }
        }
        break;
    case 0x3D:
        SzPad_SetAnalogInfo(0, 1, 0);
        if (arg1->timer++ > 0x6) {
            arg1->wait = 0;
            arg1->timer = 0;
            arg1->step++;
        }
        break;
    case 0x3F:
        if (arg1->timer++ >= 0xC) {
            SzPad_SetAnalogInfo(0, 1, 0xFF);
            if (arg1->timer > 0x12) {
                arg1->wait = 0;
                arg1->timer = 0;
                arg1->step++;
            }
        }
        break;
    default:
        return -1;
    }
    return 0;
}
