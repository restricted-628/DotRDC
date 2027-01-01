/* The duel screen, part 7 of 12: hand actions, turns, card sessions, card nodes, card drawing and cursors. Starts where it does for the compiler (see README, How the files are split). */

#include "common.h"
#include "dreamcast/duel_card_draw.h"
#include "dreamcast/practice_mode.h"
#include "dreamcast/afterimage_draw.h"
#include "dreamcast/campaign_starter.h"
#include "dreamcast/c605_card.h"
#include "dreamcast/duel_leader_base.h"
#include <errno.h>

/* Fills side `side`'s hand at the start of its turn: lays out the cards it holds and, if `draw`, draws up to five
   (with the destiny draw). */
void lSzDuel_InitHandUp(s32 side, s32 draw) {
    u16 ids[4];
    s16 w[4];
    u8 *g = duelState.b;
    u8 *p;
    s32 i;
    s32 x;
    s32 cnt;
    s32 flag;
    s32 ok;
    s32 id;
    s32 n;
    s32 have;
    s32 v;
    s16 r;
    s32 idx;

    p = duelState.b + side * 0x350;
    SzDuel_PackHand(side);
    lSzDuel_InitHandInfo(side, 0, 999, 0, 0, 0, 0);
    x = -250;
    for (i = 0; i < g[0xD49]; i++) {
        v = SzDuel_InqHand(side, i);
        if (v < 0) {
            v = 999;
        } else {
            v &= 0xFFF;
        }
        lSzDuel_InitHandInfo(side, i + 1, v, x, 0x1C0, x, -8);
        x += 0x7D;
    }
    if (draw != 0) {
        have = SzDuel_GetHandCount(side);
        n = SzDuel_GetDeckCount(side);
        cnt = have + n;
        cnt = cnt < 5 ? cnt : 5;
        ok = n > 0;
        flag = 0;
        if (ok) {
            ok = p[0x344] > 0;
        }
        if (ok && !(p[0x344] & 0x80)) {
            flag = 1;
        }
        if (flag) {
            cnt = cnt + 1 < 5 ? cnt + 1 : 5;
        }
        for (; i < cnt; i++) {
            id = 999;
            if (flag && i + 1 >= cnt) {
                if (Ta_GetDestinyDraw(side, ids, w, 0) >= 0) {
                    r = func_001A22C0(100.0f * ((f32)func_0019A5C8() / 2147483648.0f));
                    idx = 2;
                    if (r < w[0]) {
                        idx = 0;
                    } else if (r < w[0] + w[1]) {
                        idx = 1;
                    } else {
                    }
                    id = ids[idx];
                }
            }
            if (id == 999) {
                id = SzDuel_DrawDeck(side);
            }
            SzDuel_AddHand(side, id);
            lSzDuel_InitHandInfo(side, i + 1, id, 0x2EE, 0x1C0, 0x2EE, -8);
        }
        for (; i < 5; i++) {
            SzDuel_AddHand(side, 999);
            lSzDuel_InitHandInfo(side, i + 1, 999, 0, 0, 0, 0);
        }
    } else {
        for (; i < 5; i++) {
            lSzDuel_InitHandInfo(side, i + 1, 999, 0, 0, 0, 0);
        }
    }
    g[0xD4A] = SzDuel_GetHandCount(side);
    for (i = 0; i < g[0xD4A]; i++) {
        g[0xD2C + i] = i + 1;
    }
}

extern s32 CRC_CardConstInfo;

typedef struct {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bit2 : 1;
    s8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Flags_001D8080;

/* Card control record `index`, or NULL. */
static inline u8 *lookup_001D8080(s32 index) {
    if (index < 0 || index >= 6) {
        return NULL;
    }
    return cardControls + index * 0xA0;
}

/* Frees a card draw record. */
static inline void releaseModel_001D8080(u8 *model) {

    if (model != NULL) {
        SzDuel_ClearDrawCard(model);
        *(s32 *)(model + 0x90) = 0;
    }
}

/* Frees a card control record and its card. */
static inline void freeSlot_001D8080(u8 *slot) {
    if (slot != NULL) {
        if (*(u8 **)slot != NULL) {
            releaseModel_001D8080(*(u8 **)slot);
        }
        SzDuel_ClearCardControl(slot);
    }
}

/* Puts side `side`'s picked hand cards back into the hand. */
s32 lSzDuel_InitHandCancel(s32 side) {
    u8 *base;
    u8 *slot;
    s32 index;
    s32 step;
    s32 result;
    u8 *candidate;

    base = duelState.b;
    if (CRC_CardConstInfo != 0 && *(void **)(*(u8 **)(base + 0x6CC) + 4) != NULL) {
        if ((slot = cardControls) != NULL && *(u8 **)slot != NULL) {
            freeSlot_001D8080(slot);
        }
        ((Flags_001D8080 *)(*(u8 **)(base + 0x6CC) + 0x57))->bit7 = 0;
        ((Flags_001D8080 *)(*(u8 **)(base + 0x6CC) + 0x58))->bit0 = 0;
        ((Flags_001D8080 *)(*(u8 **)(base + 0x6CC) + 0x58))->bit2 = 0;
        ((Flags_001D8080 *)(*(u8 **)(*(u8 **)(base + 0x6CC) + 4) + 0x83))->bit7 = 0;
    }

    step = -0xFA;
    index = 0;
    do {
        result = SzDuel_InqHand(side, index);
        if (result >= 0 && (result & 0xFFF) != 999) {
            candidate = lookup_001D8080(index + 1);
            if (candidate != NULL && *(s32 *)candidate != 0) {
                ((Flags_001D8080 *)(candidate + 0x9F))->bit2 = 1;
                ((Flags_001D8080 *)(candidate + 0x9F))->bit4 = 0;
                lSzDuel_SetCardCtl(candidate, step, 0x1C0, step, -8, 0x80, 0x80);
            }
        }
        index++;
        step += 0x7D;
    } while (index < 5);

    base[0xD4A] = SzDuel_GetHandCount(side);
    for (index = 0; index < base[0xD4A]; index++) {
        base[0xD2C + index] = index + 1;
    }
    return 1;
}

extern u8 D_003181DE;

typedef struct Flags_001D82C0 {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bit2 : 1;
    s8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Flags_001D82C0;

typedef struct Vec4_001D82C0 {
    f32 x, y, z, w;
} Vec4_001D82C0;

typedef struct Model_001D82C0 {
    Vec4_001D82C0 position;
    Vec4_001D82C0 rotation;
    u8 pad20[0x10];
    Vec4_001D82C0 scale;
    u8 color[4];
    u8 pad44[0x3D];
    Flags_001D82C0 flags81;
    u8 pad82;
    Flags_001D82C0 flags83;
    u8 pad84[0xC];
    void *owner;
    u8 pad94[0xC];
} Model_001D82C0;

typedef struct Item_001D82C0 {
    s32 unk0;
    Model_001D82C0 *model;
    u8 pad8[0x4B];
    u8 unk53;
    u8 pad54[3];
    Flags_001D82C0 flags57;
    Flags_001D82C0 flags58;
    u8 pad59[3];
} Item_001D82C0;

typedef struct Copy90_001D82C0 {
    dotr_quadword words[9];
} Copy90_001D82C0;

typedef struct Node_001D82C0 {
    Model_001D82C0 *model;
    u8 pad4[0xC];
    Vec4_001D82C0 position;
    Vec4_001D82C0 target;
    Vec4_001D82C0 rotation;
    s32 values40[4];
    s32 values50[4];
    Vec4_001D82C0 values60;
    Vec4_001D82C0 scale;
    s32 values80[4];
    u8 pad90[8];
    s16 speed;
    s16 unk9A;
    s32 index : 26;
    s8 bit2 : 1;
    s8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Node_001D82C0;

typedef struct State_001D82C0 {
    u8 pad0[0x6CC];
    Item_001D82C0 *selected;
    u8 pad6D0[0x65C];
    s8 slots[0x1E];
    u8 mode;
    u8 padD4B[3];
    u8 count;
    u8 current;
} State_001D82C0;

/* A free card request record, cleared. */
static inline Model_001D82C0 *get_model_001D82C0(void) {
    Model_001D82C0 *model = (Model_001D82C0 *)cardRequests;
    s32 count = 0;
    do {
        if (model->owner == NULL) {
            SzDuel_ClearDrawCard(model);
            return model;
        }
        count++;
        model++;
    } while (count < 0x20);
    return NULL;
}

/* Lines up side `side`'s picked hand cards for a fusion combo. */
s32 lSzDuel_InitHandCombo(s32 side) {
    extern void *SzDuel_GetCardInfo();
    State_001D82C0 *state = (State_001D82C0 *)duelState.b;
    s32 next;
    Item_001D82C0 *copy;
    Node_001D82C0 *primary;
    Model_001D82C0 *model;
    s32 i;
    s32 slot;
    s32 x;
    s32 y;
    Node_001D82C0 *node;
    s32 baseX;
    s32 initial;

    if (D_003181DE > 1) {
        initial = state->count;
    } else {
        initial = 1;
    }
    next = initial + 1;
    state->slots[0] = 6;
    if (state->selected != NULL) {
        if (state->selected->model != NULL) {
            primary = (Node_001D82C0 *)cardControls;
            copy = SzDuel_GetCardInfo(2, 0);
            if (primary != NULL && copy != NULL) {
                *copy = *state->selected;
                copy->unk53 = 0;
                primary->model = get_model_001D82C0();
                model = primary->model;
                if (model != NULL) {
                    copy->model = model;
                    copy->model->owner = copy;
                    *(Copy90_001D82C0 *)model = *(Copy90_001D82C0 *)state->selected->model;
                    model->color[3] = 0x80;
                    model->color[0] = 0x80;
                    model->color[1] = 0x80;
                    model->color[2] = 0x80;
                    model->flags83.bit7 = 1;
                    model->flags81.bit5 = 1;
                    primary->bit3 = 1;
                    primary->position = model->position;
                    Ex3d_GetPointOnScreen(&primary->target, -125.0f, -8.0f);
                    primary->bit4 = 1;
                    primary->rotation = model->rotation;
                    primary->values40[0] = 0;
                    primary->values40[1] = 0x10000;
                    primary->values40[2] = 0x10000;
                    primary->values40[3] = 0;
                    primary->bit5 = 1;
                    primary->values50[0] = 0;
                    primary->values50[1] = 0;
                    primary->values50[2] = 0;
                    primary->values50[3] = 0;
                    Ex3d_GetLookVector(&primary->values60);
                    primary->bit6 = 1;
                    primary->scale = model->scale;
                    primary->values80[0] = 0x3EF00000;
                    primary->values80[1] = 0x3EFA6F4E;
                    primary->values80[2] = 0x3F800000;
                    primary->values80[3] = 0;
                    primary->speed = 0x80;
                    primary->unk9A = 0;
                    SzDuel_DoCardControl0(primary);
                    state->slots[0] = primary->index = 0;
                }
            }
            state->selected->flags58.bit0 = 1;
            state->selected->flags57.bit7 = 1;
            state->selected->flags58.bit2 = 1;
            state->selected->model->flags83.bit7 = 1;
        }
    }
    baseX = -250;
    i = 0;
    do {
        s32 index = i + 1;
        if (index < 0 || index >= 6) {
            node = NULL;
        } else {
            node = (Node_001D82C0 *)(index * 0xA0 + cardControls);
        }
        if (node != NULL && node->model != NULL) {
            s32 result = SzDuel_InqHand(side, i);
            if (result >= 0 && (result & 0xFFF) != 999) {
                slot = (result & 0xF000) >> 12;
                y = 448;
                x = baseX;
                if (state->count == 0 && i == state->current) {
                    slot = 1;
                }
                switch (state->mode) {
                case 1:
                    if (slot == 1) {
                        y = -8;
                        node->bit4 = 1;
                        x = 0;
                    }
                    break;
                default:
                    if (slot != 0) {
                        if (state->selected != NULL) {
                            x = (slot - 1) * 16 + 125;
                            y = -8;
                        } else if (slot == 1) {
                            x = -125;
                            y = -8;
                        } else {
                            x = (slot - 2) * 16 + 125;
                            y = -8;
                        }
                        node->bit4 = 1;
                    }
                    break;
                }
                node->bit2 = 0;
                Ex3d_GetPointOnScreen(&node->position, (f32)baseX, -8.0f);
                Ex3d_GetPointOnScreen(&node->target, (f32)x, (f32)y);
                node->rotation.x = 0;
                node->rotation.y = 0;
                node->rotation.z = 0;
                node->rotation.w = 0;
                node->values40[0] = 0;
                node->values40[1] = 0x10000;
                node->values40[2] = 0;
                node->values40[3] = 0;
                node->speed = 0x80;
                node->unk9A = 0;
                SzDuel_DoCardControl0(node);
                if (slot == 0) {
                    state->slots[next++] = node->index;
                } else {
                    state->slots[slot] = node->index;
                }
            }
        }
        i++;
        baseX += 125;
    } while (i < 5);
    return 1;
}

typedef struct Model_001D8880 {
    u8 pad0[0x40];
    u8 r;
    u8 g;
    u8 b;
    u8 pad43[0x4D];
    void *unk90;
} Model_001D8880;

typedef struct Slot_001D8880 {
    Model_001D8880 *model;
} Slot_001D8880;

/* Card control record `index`, or NULL. */
static inline Slot_001D8880 *lookup_001D8880(s32 index) {
    if (index < 0 || index >= 6) {
        return NULL;
    }
    return (Slot_001D8880 *) (cardControls + index * 0xA0);
}

/* Dims the hand cards whose level is above side `side`'s summon power (`dim` = 0 lights them all). */
s32 lSzDuel_InitHandDark(s32 side, s32 dim) {
    s32 i;
    Slot_001D8880 *slot;
    Model_001D8880 *model;
    s32 summonPower;
    s32 cardLevel;
    s32 other;
    s32 bits;
    s32 flag;

    bits = SzGame_GetMenuNum(0x1D);
    flag = (bits & (1 << side)) ? 1 : 0;
    other = side ^ 1;
    if (flag) {
        if (SzDuel_GetPlayer(side) < 0x20 && SzDuel_GetPlayer(other) >= 0x64) {
            dim = 0;
        }
    } else if ((u16) SzPad_Check(side, 1, 2) == 0) {
        dim = 0;
    }

    for (i = 0; i < 6; i++) {
        slot = lookup_001D8880(i);
        if (slot != NULL && slot->model != NULL) {
            model = slot->model;
            summonPower = SzDuel_GetSummonPower(side);
            cardLevel = SzDuel_GetUnitLevel2(slot->model->unk90, 0);
            if (dim != 0 && summonPower < cardLevel) {
                model->r = 0x40;
                model->g = 0x40;
                model->b = 0x40;
            } else {
                model->r = 0x80;
                model->g = 0x80;
                model->b = 0x80;
            }
        }
    }
    return 1;
}

typedef struct Flags81_001D89F0 {
    s8 : 4;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 : 1;
} Flags81_001D89F0;

typedef struct FlagsHigh_001D89F0 {
    s8 : 7;
    s8 enabled : 1;
} FlagsHigh_001D89F0;

typedef struct Flags58_001D89F0 {
    s8 bit0 : 1;
    s8 : 1;
    s8 bit2 : 1;
    s8 : 5;
} Flags58_001D89F0;

typedef struct Model_001D89F0 {
    u8 pad00[0x10];
    f32 position[4];
    f32 rotation[4];
    f32 scale[4];
    u8 pad40[0x41];
    Flags81_001D89F0 flags81;
    u8 pad82;
    FlagsHigh_001D89F0 flags83;
    u8 pad84[0xC];
    void *owner;
    u8 pad94[0xC];
} Model_001D89F0;

typedef struct Entry_001D89F0 {
    u8 pad00[4];
    Model_001D89F0 *model;
    u8 pad08[0x34];
    u16 id;
    u8 pad3E[2];
    u8 field40;
    u8 field41;
    u8 pad42[2];
    s8 player;
    s8 slot;
    u8 pad46[2];
    s8 field48;
    u8 pad49[0xE];
    FlagsHigh_001D89F0 flags57;
    Flags58_001D89F0 flags58;
} Entry_001D89F0;

typedef union Status_001D89F0 {
    struct {
        u32 slot : 26;
        u32 : 6;
    } index;
    struct {
        u8 pad[3];
        s8 : 2;
        s8 bit2 : 1;
        s8 bit3 : 1;
        s8 : 4;
    } flags;
} Status_001D89F0;

typedef struct Slot_001D89F0 {
    Model_001D89F0 *model;
    u8 pad04[0x98];
    Status_001D89F0 status;
} Slot_001D89F0;

/* Card control record `index`, or NULL. */
static inline Slot_001D89F0 *lookupSlot_001D89F0(s32 index) {
    if (index < 0 || index >= 6) {
        return NULL;
    }
    return (Slot_001D89F0 *)(cardControls + index * 0xA0);
}

/* A free card request record, cleared. */
static inline Model_001D89F0 *allocateModel_001D89F0(void) {
    Model_001D89F0 *candidate;
    s32 i;

    candidate = (Model_001D89F0 *)cardRequests;
    i = 0;
    do {
        if (candidate->owner == NULL) {
            SzDuel_ClearDrawCard(candidate);
            return candidate;
        }
        i++;
        candidate++;
    } while (i < 32);
    return NULL;
}

/* Sets hand slot `slot` of side `side` to `card`, moving from (fromX, fromY) to (toX, toY) on screen. */
s32 lSzDuel_InitHandInfo(s32 side, s32 handSlot, s32 card, s32 fromX, s32 fromY, s32 toX, s32 toY) {
    extern void *SzDuel_GetCardInfo();
    u8 *player;
    Entry_001D89F0 *entry;
    Slot_001D89F0 *slot;
    Model_001D89F0 *model;

    player = duelState.b + side * 0x350;
    entry = SzDuel_GetCardInfo(2, handSlot);
    if (entry == NULL) {
        return 0;
    }
    SzDuel_InitCardInfo(entry, card);
    entry->player = side;
    entry->slot = handSlot;
    entry->field40 = player[0x33D];
    entry->field41 = player[0x33E];
    if (entry->id != 999) {
        slot = lookupSlot_001D89F0(handSlot);
        entry->field48 = Ta_GetSummonRev(side, entry->id);
        if (slot != NULL) {
            if (slot->model == NULL) {
                slot->model = allocateModel_001D89F0();
            }
            model = slot->model;
            if (model != NULL) {
                entry->model = model;
                entry->model->owner = entry;
                model->scale[0] = 0.46875f;
                model->scale[1] = 0.489130437f;
                model->scale[2] = 1.0f;
                model->scale[3] = 0.0f;
                model->position[0] = 0.0f;
                model->position[1] = 0.0f;
                model->position[2] = 0.0f;
                model->position[3] = 0.0f;
                model->flags83.enabled = 1;
                model->flags81.bit4 = 0;
                model->flags81.bit6 = 0;
                model->flags81.bit5 = 1;
                Ex3d_GetLookVector(model->rotation);
                slot->status.flags.bit2 = 1;
                slot->status.flags.bit3 = 1;
                lSzDuel_SetCardCtl(slot, fromX, fromY, toX, toY, 0, 0x80);
                slot->status.index.slot = handSlot;
            }
        }
    }
    entry->flags57.enabled = 1;
    entry->flags58.bit0 = 1;
    entry->flags58.bit2 = 1;
    return 1;
}

typedef struct Flags_001D8CD0 {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bit2 : 1;
    s8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Flags_001D8CD0;

typedef struct Index_001D8CD0 {
    u32 index : 26;
    u32 flags : 6;
} Index_001D8CD0;

/* A free card request record, cleared. */
static inline u8 *allocate_001D8CD0(void) {
    u8 *p = cardRequests;
    s32 i = 0;

    do {
        if (*(s32 *)(p + 0x90) == 0) {
            SzDuel_ClearDrawCard(p);
            return p;
        }
        i++;
        p += 0xA0;
    } while (i < 32);
    return NULL;
}

/* Sets hand slot `slot` of side `side` to `card` at (x, y) in 3D. */
s32 lSzDuel_InitHandInfo2(s32 side, s32 slot, s32 card, s32 x, s32 y) {
    extern void *SzDuel_GetCardInfo();
    u8 *player;
    u8 *object;
    u8 *entry;
    u8 *resource;

    player = duelState.b + side * 0x350;
    object = SzDuel_GetCardInfo(2, slot);
    if (object == NULL) {
        return 0;
    }
    SzDuel_InitCardInfo(object, card);
    *(s8 *)(object + 0x44) = side;
    *(s8 *)(object + 0x45) = slot;
    *(u8 *)(object + 0x40) = *(u8 *)(player + 0x33D);
    *(u8 *)(object + 0x41) = *(u8 *)(player + 0x33E);
    if (*(u16 *)(object + 0x3C) != 999) {
        if (slot < 0 || slot >= 6) {
            entry = NULL;
        } else {
            entry = cardControls + slot * 0xA0;
        }
        if (entry != NULL) {
            if (*(u8 **)entry == NULL) {
                *(u8 **)entry = allocate_001D8CD0();
            }
            resource = *(u8 **)entry;
            if (resource != NULL) {
                *(u8 **)(object + 4) = resource;
                *(u8 **)(*(u8 **)(object + 4) + 0x90) = object;
                *(s32 *)(resource + 0x30) = 0x3EF00000;
                *(s32 *)(resource + 0x34) = 0x3EFA6F4E;
                *(s32 *)(resource + 0x38) = 0x3F800000;
                *(s32 *)(resource + 0x3C) = 0;
                *(s32 *)(resource + 0x10) = 0;
                *(s32 *)(resource + 0x14) = 0;
                *(s32 *)(resource + 0x18) = 0;
                *(s32 *)(resource + 0x1C) = 0;
                ((Flags_001D8CD0 *)(resource + 0x83))->bit6 = 1;
                ((Flags_001D8CD0 *)(resource + 0x83))->bit7 = 1;
                ((Flags_001D8CD0 *)(resource + 0x81))->bit4 = 1;
                ((Flags_001D8CD0 *)(resource + 0x81))->bit6 = 1;
                ((Flags_001D8CD0 *)(resource + 0x81))->bit5 = 1;
                Ex3d_GetLookVector((resource + 0x20));
                ((Flags_001D8CD0 *)(entry + 0x9F))->bit2 = 0;
                ((Flags_001D8CD0 *)(entry + 0x9F))->bit3 = 1;
                lSzDuel_SetCardCtl2(entry, x, y, x, y, 128, 128);
                ((Index_001D8CD0 *)(entry + 0x9C))->index = slot;
            }
        }
        *(s8 *)(object + 0x48) = Ta_GetSummonRev(side, *(u16 *)(object + 0x3C));
    }
    ((Flags_001D8CD0 *)(object + 0x57))->bit7 = 1;
    ((Flags_001D8CD0 *)(object + 0x58))->bit0 = 1;
    ((Flags_001D8CD0 *)(object + 0x58))->bit2 = 1;
    return 1;
}

/* Starts card control `control` moving on screen from (fromX, fromY) to (toX, toY) over `frames` frames. */
s32 lSzDuel_SetCardCtl(void *control, s32 fromX, s32 fromY, s32 toX, s32 toY, s32 delay, s32 frames) {
    if (control == NULL) {
        return 0;
    }
    *(f32 *)((u8 *)control + 0x10) = (f32) fromX;
    *(f32 *)((u8 *)control + 0x14) = (f32) fromY;
    *(s32 *)((u8 *)control + 0x18) = 0;
    *(s32 *)((u8 *)control + 0x1C) = 0;
    *(f32 *)((u8 *)control + 0x20) = (f32) toX;
    *(f32 *)((u8 *)control + 0x24) = (f32) toY;
    *(s32 *)((u8 *)control + 0x28) = 0;
    *(s32 *)((u8 *)control + 0x2C) = 0;
    *(s16 *)((u8 *)control + 0x98) = (s16) frames;
    *(s16 *)((u8 *)control + 0x9A) = (s16) delay;
    SzDuel_DoCardControl0(control);
    return 1;
}

/* Starts card control `control` moving in 3D from (fromX, fromY) to (toX, toY) over `frames` frames. */
s32 lSzDuel_SetCardCtl2(void *control, s32 fromX, s32 fromY, s32 toX, s32 toY, s32 delay, s32 frames) {
    if (control == NULL) {
        return 0;
    }
    Ex3d_GetPointOnScreen((u8 *) control + 0x10, (f32) fromX, (f32) fromY);
    Ex3d_GetPointOnScreen((u8 *) control + 0x20, (f32) toX, (f32) toY);
    *(s16 *)((u8 *) control + 0x98) = (s16) frames;
    *(s16 *)((u8 *) control + 0x9A) = (s16) delay;
    SzDuel_DoCardControl0(control);
    return 1;
}

/* Turns the camera to the current side's cursor at (x, z) over `frames` frames. */
void lSzDuel_LockCamera(s32 frames, s32 x, s32 z) {
    f32 look[4];
    f32 target[4];
    u8 *side;

    side = duelState.b + (duelState.s.turnOwner * 0x350);
    SzView_IV2V(side + 0x1D0, look);
    target[0] = (f32) x;
    target[2] = (f32) z;
    target[1] = (f32) *(s8 *)(side + 0x345);
    SzView_ReqCamera(0, 0, 3, (u16)frames, 0, target);
    SzView_ReqCamera(0, 0, 4, frames & 0xFFFF, 0, look);
}

/* A direct hit frames the last step across the screen. Ordinary battles
 * keep the turn player's heading. Retain a small horizontal component so
 * the look-at basis and burning card agree at the end of the move. */
void lSzDuel_LockCamera2(s32 frames, s32 column0, s32 row0, s32 column1, s32 row1) {
    const DuelPlayer *player = DUEL_PLAYER(duelState.s.turnOwner);
    const s32 dx = column1 - column0, dz = row1 - row0;
    s32 heading = player->cameraOrbit[1];
    const Unit *target = (const Unit *)SzDuel_GetMapUnit(column1, row1);
    if (target && target->slot == 0 && (dx || dz)) {
        const s32 angle = (s32)(dotr_atan2f((f32)dz, (f32)dx) * (65536.f / 6.2831855f));
        heading = ((angle + 0x80) & ~0xff) + 0x4000;
    }
    s32 orbit[4] = {150, heading, 0x3ff0, player->cameraOrbit[3]};
    f32 camera[4];
    f32 pos[4] = {(column0 + column1 - 6) * 25.f, (f32)player->cursorHeight,
                  (row0 + row1 - 6) * 25.f, 0.f};

    SzView_IV2V(orbit, camera);
    SzView_ReqCamera(0, 0, 3, (u16)frames, 0, pos);
    SzView_ReqCamera(0, 0, 4, (u16)frames, 0, camera);
}

typedef struct {
    u8 pad0[0x40];
    u8 x;
    u8 y;
    u8 pad42[2];
    u8 owner;
    u8 slot;
    u8 pad46[0x11];
    s8 pad57 : 4;
    s8 flag : 1;
    s8 pad57b : 3;
} Card_001D9420;

/* Whether a board card is hidden from the player watching (face down and not theirs). */
s32 lSzDuel_IsUnitHide(void *unit) {
    u8 *duel = duelState.b;
    s32 result;
    void **cell;
    s32 me;
    s32 other;
    s32 flag;
    Card_001D9420 *card = unit;
    s32 target;
    s32 bits;

    result = 0;
    if (card != NULL) {
        cell = SzDuel_GetMapInfo(card->x, card->y);
        bits = SzGame_GetMenuNum(0x1D);
        flag = (bits & (1 << card->owner)) ? 1 : 0;
        me = duel[0xD3C];
        other = duel[0xD3C] ^ 1;
        if (card->owner >= 2) {
            return 0;
        }
        if (cell == NULL || *cell != card) {
            if (flag) {
                if (SzDuel_GetPlayer(me) < 0x20 && SzDuel_GetPlayer(other) >= 0x64) {
                    result = 1;
                }
            } else if ((u16) SzPad_Check(duel[0xD3C], 1, 2) == 0) {
                result = 1;
            }
        } else {
            result = Ta_IsUnitHide((s32) card, duel[0xD3C]);
            if (result == 0 && card->flag == 0) {
                target = Ta_IsUnitControl(card->owner, card->slot);
                if (flag) {
                    if (SzDuel_GetPlayer(me) < 0x20 && SzDuel_GetPlayer(other) >= 0x64 && SzDuel_GetPlayer(target) < 0x20) {
                        result = 1;
                    }
                } else if (duel[0xD3C] == target) {
                    if ((u16) SzPad_Check(duel[0xD3C], 1, 2) == 0) {
                        result = 1;
                    }
                } else {
                    result = 1;
                }
            }
        }
    }
    return result;
}

/* Debug: steps through cards with the pad. */
void SzDuel_ActCardTest(void) {
    u8 *p = cardTestState;
    if (SzPad_Check(0, 2, 0x1000) != 0) {
        *(s32 *)(p + 0x5C) = (*(s32 *)(p + 0x5C) + 0x10400) % 0x10000;
    }
    if (SzPad_Check(0, 2, 0x4000) != 0) {
        *(s32 *)(p + 0x5C) = (*(s32 *)(p + 0x5C) + 0xFC00) % 0x10000;
    }
    if (SzPad_Check(0, 2, 0x2000) != 0) {
        *(s32 *)(p + 0x60) = (*(s32 *)(p + 0x60) + 0x10400) % 0x10000;
    }
    if (SzPad_Check(0, 2, 0x8000) != 0) {
        *(s32 *)(p + 0x60) = (*(s32 *)(p + 0x60) + 0xFC00) % 0x10000;
    }
    if (SzPad_Check(0, 2, 8) != 0) {
        *(s32 *)(p + 0x64) = (*(s32 *)(p + 0x64) + 0x10400) % 0x10000;
    }
    if (SzPad_Check(0, 2, 4) != 0) {
        *(s32 *)(p + 0x64) = (*(s32 *)(p + 0x64) + 0xFC00) % 0x10000;
    }
    if (SzPad_Check(0, 2, 2) != 0) {
        *(s32 *)(p + 0x70) = (*(s32 *)(p + 0x70) + 0x357) % 854;
    }
    if (SzPad_Check(0, 2, 1) != 0) {
        *(s32 *)(p + 0x70) = (*(s32 *)(p + 0x70) + 0x355) % 854;
    }
    if (SzPad_Check(0, 0, 0x10) != 0) {
        SzDebug_OutputFrameBuffer();
    }
}

typedef struct {
    u8 pad0[0x1D0];
    u8 f1D0[0x16D];
    u8 x;
    u8 z;
    u8 pad33F[6];
    s8 y;
    s8 active : 1;
    u8 pad347[9];
} Player_001D9820;

typedef struct {
    Player_001D9820 players[4];
    u8 padD40[0x26];
    s8 : 7;
    s8 flagD66 : 1;
    s8 flagD67 : 1;
} State_001D9820;

/* Starts side `side`'s turn: makes it the turn owner and moves the camera to its cursor. */
void SzDuel_InitTurn(s32 unused, s32 side) {
    extern s32 func_001A22C0(f32);
    State_001D9820 *state = (State_001D9820 *)duelState.b;
    Player_001D9820 *p;
    s32 x;
    s32 z;
    Player_001D9820 *cur;
    f32 pos[4];
    f32 saved[4];

    duelState.s.turnOwner = side;
    p = (Player_001D9820 *)(duelState.b + side * 0x350);
    z = func_001A22C0((f32)((p->z - 3) * 50));
    x = func_001A22C0((f32)((p->x - 3) * 50));
    cur = (Player_001D9820 *)(duelState.b + duelState.s.turnOwner * 0x350);
    SzView_IV2V(cur->f1D0, saved);
    pos[0] = (f32)x;
    pos[2] = (f32)z;
    pos[1] = (f32)cur->y;
    /* The first lesson step runs under black, then the 32-step turn
     * reveal and camera move overlap. Queue the complete target vector. */
    pos[3] = 1.0f;
    SzView_ReqCamera(0, 0, 3, 0x20, 0, pos);
    SzView_ReqCamera(0, 0, 4, 0x20, 0, saved);
    p->active = 1;
    if (TaTuto_IsTuto(side) != 0) {
        p = state->players;
    }
    TaLogic_AdjustLogicData(p);
    state->flagD66 = 1;
    state->flagD67 = state->flagD66;
}

/* Starts drawing cards (palette 2). */
void SzDuel_StartCardSession(void) {
    dotr_overlay_card_start();
}


/* Ends drawing cards. */
void SzDuel_FinishCardSession(void) {
    dotr_overlay_card_finish();
}


/* Sets the depth cards are drawn at. */
void SzDuel_SetCardDefPrioZ(s32 z) {
    D_003180E4 = z;
}

/* Sets the depth windows are drawn at. */
void SzDuel_SetWindowDefPrioZ(s32 z) {
    duelState.s.depth = z;
}


typedef union {
    dotr_quadword q;
    s32 i[4];
    f32 f[4];
} Vec_001D9F00;

typedef struct {
    s16 value : 12;
    s16 flags : 4;
} Count_001D9F00;

typedef struct {
    s8 unused : 4;
    s8 mode : 1;
    s8 split : 1;
    s8 rotation : 1;
    s8 flag7 : 1;
} Flags_001D9F00;

typedef struct {
    u64 lower : 32;
    u64 color : 24;
    u64 upper : 8;
} Packet_001D9F00;

typedef struct {
    u8 pad00[0x10];
    s32 position[4];
    u8 rotation[0x10];
    u8 orientation[0x10];
    u8 pad40[8];
    s16 field48;
    s16 field4A;
    s32 field4C;
    s64 field50;
    u8 pad58[0x20];
    u8 *vertices;
    s32 field7C;
    union {
        Count_001D9F00 count;
        struct {
            u8 low;
            Flags_001D9F00 flags;
        } bytes;
    } control80;
    Count_001D9F00 count82;
} Object_001D9F00;

extern Vec_001D9F00 D_00291540;
extern Vec_001D9F00 D_00291550;
extern Vec_001D9F00 D_00291560;
extern Vec_001D9F00 D_00291570;
extern Vec_001D9F00 D_00291580;

/* Builds the 3D card `card` (its corners on screen) for drawing; `withShadow` adds its shadow node. Returns 0 if
   off screen. */
int dotr_duel_card_world(void *card, int withShadow) {
    Vec_001D9F00 point;
    Vec_001D9F00 transformed;
    dotr_quadword matrix[4];
    dotr_quadword projection[4];
    Object_001D9F00 *object = card;

    point = D_00291540;
    if (object->control80.bytes.flags.split) {
        dotr_quadword rotationMatrix[4];
        dotr_quadword translationMatrix[4];
        Vec_001D9F00 position;
        Vec_001D9F00 height;
        void *orientation;

        position = D_00291550;
        position.i[0] = object->position[0];
        position.i[2] = object->position[2];
        height = D_00291560;
        height.i[1] = object->position[1];
        orientation = object->control80.bytes.flags.rotation ? object->orientation : NULL;
        RhGeom_GetScaleRotXYZTransMatrix(rotationMatrix, NULL, object->rotation, object);
        RhGeom_GetRotXYZMatrix(translationMatrix, &height);
        RhGeom_MulMatrixRev((s32)translationMatrix, (s32)rotationMatrix);
        RhGeom_GetScaleRotXYZTransMatrix(matrix, orientation, &position, NULL);
        RhGeom_MulMatrixRev((s32)matrix, (s32)translationMatrix);
    } else {
        dotr_quadword rotationMatrix[4];
        Vec_001D9F00 position;
        Vec_001D9F00 height;
        void *orientation;

        position = D_00291570;
        position.i[0] = object->position[0];
        position.i[2] = object->position[2];
        height = D_00291580;
        height.i[1] = object->position[1];
        orientation = object->control80.bytes.flags.rotation ? object->orientation : NULL;
        RhGeom_GetScaleRotXYZTransMatrix(rotationMatrix, NULL, &height, object);
        RhGeom_GetScaleRotXYZTransMatrix(matrix, orientation, &position, NULL);
        RhGeom_MulMatrixRev((s32)matrix, (s32)rotationMatrix);
    }
    RhView_GetWorldViewMatrix(projection);
    RhGeom_MulMatrix(projection, matrix);
    RhGeom_MulMatrixVector(&point, projection, &point);
    object->count82.value = (s16)SzDuel_GetCardNodeUnit(object->control80.bytes.flags.mode, object->vertices);
    Ex3d_NodeL2V(projection, object->count82.value, object->vertices, 0, NULL, -1, NULL);
    if (withShadow)
        object->count82.value = dotr_card_clip(object->count82.value, object->vertices, (void *)object->field7C);
    if (object->count82.value < 3)
        return 0;
    Ex3d_GetViewVectorForNode(NULL, object->count82.value, object->vertices, transformed.f);
    return RhGeom_InnerProduct(transformed.f, point.f) <= 0.0f ? 0 : 1;
}

typedef struct {
    s8 reserved0 : 4;
    s8 flag4 : 1;
    s8 reserved5 : 1;
    s8 flag6 : 1;
    s8 reserved7 : 1;
} FlagByte_001DA2B0;

typedef struct {
    s16 count : 12;
    s16 reserved : 4;
} Count_001DA2B0;

typedef union {
    s16 value;
    Count_001DA2B0 bits;
    struct {
        u8 low;
        FlagByte_001DA2B0 flags;
    } bytes;
} Flags_001DA2B0;

typedef struct {
    u8 pad0[0x48];
    s16 field48;
    s16 field4A;
    s32 field4C;
    s64 field50;
    u8 pad58[0x20];
    void *vertices;
    s32 field7C;
    Flags_001DA2B0 field80;
    Count_001DA2B0 field82;
} Object_001DA2B0;

typedef struct {
    u8 pad0[0x10];
    u64 lower : 32;
    u64 color : 24;
    u64 upper : 8;
    u8 pad18[0x18];
} Vertex_001DA2B0;

/* Builds card `card` as a flat card on screen at (x, y); `large` draws the big version. */
int dotr_duel_card_screen(void *card, int large, float fparg0, float fparg1) {
    Object_001DA2B0 *object;
    void *temp_s1;

    object = card;
    temp_s1 = (object->field80.bytes.flags.flag6 == 0) ? NULL : ((u8 *) object + 0x30);
    object->field82.count = (s16) SzDuel_GetCardNodeUnitOnScreen(
            object->field80.bytes.flags.flag4,
            fparg0,
            fparg1,
            object->vertices,
            temp_s1);
    if (large)
        object->field82.count = dotr_card_clip(object->field82.count, object->vertices, (void *)object->field7C);
    return 1;
}

/* Keep the controller's vertex stride and priority field. Native effect
 * capture consumes the clipped view positions just like ordinary cards. */
static void prepare_module_card(Object_001DA2B0 *node) {
    const int count = node->field82.count;
    if (count < 0) {
        node->field82.count = 0;
        return;
    }
    const u32 priority = *(u32 *)(duelState.b + 0xC54);
    for (int i = 0; i < count; ++i)
        ((Vertex_001DA2B0 *)node->vertices)[i].color = priority;
}

s32 SzDuel_GetCardNode(void *card, s32 withShadow) {
    const int facing = dotr_duel_card_world(card, withShadow);
    prepare_module_card(card);
    return facing;
}

s32 SzDuel_GetCardNodeOnScreen(void *card, s32 large, f32 x, f32 y) {
    const int status = dotr_duel_card_screen(card, large, x, y);
    prepare_module_card(card);
    return status;
}

/* The corners of a card shape (`mode` picks small, large, or the shadow) into `dst`. */
s32 SzDuel_GetCardNodeUnit(s32 mode, void *dst) {
    f32 negativeHalfWidth;
    f32 negativeHalfHeight;
    f32 halfHeight;
    f32 uMax;
    f32 vMax;
    f32 halfWidth;
    f32 width;
    f32 height;

    width = 120.0f;
    height = 180.0f;
    if (mode != 0) {
        width = 256.0f;
        height = 368.0f;
    }
    halfWidth = width / 2.0f;
    halfHeight = height / 2.0f;
    vMax = height / 512.0f;
    uMax = width / 512.0f;
    *(u8 *)((u8 *)dst + 0x18) = 0x80;
    *(u8 *)((u8 *)dst + 0x19) = 0x80;
    *(u8 *)((u8 *)dst + 0x1A) = 0x80;
    *(u8 *)((u8 *)dst + 0x1B) = 0x80;
    *(s32 *)((u8 *)dst + 0x1C) = 0x3F800000;
    negativeHalfWidth = -halfWidth;
    *(f32 *)((u8 *)dst + 0x0) = negativeHalfWidth;
    *(f32 *)((u8 *)dst + 0x4) = halfHeight;
    *(s32 *)((u8 *)dst + 0x8) = 0;
    *(s32 *)((u8 *)dst + 0xC) = 0x3F800000;
    *(s32 *)((u8 *)dst + 0x20) = 0;
    *(s32 *)((u8 *)dst + 0x24) = 0;

    *(u8 *)((u8 *)dst + 0x48) = 0x80;
    *(u8 *)((u8 *)dst + 0x49) = 0x80;
    *(u8 *)((u8 *)dst + 0x4A) = 0x80;
    *(u8 *)((u8 *)dst + 0x4B) = 0x80;
    *(s32 *)((u8 *)dst + 0x4C) = 0x3F800000;
    *(f32 *)((u8 *)dst + 0x30) = negativeHalfWidth;
    negativeHalfHeight = -halfHeight;
    *(f32 *)((u8 *)dst + 0x34) = negativeHalfHeight;
    *(s32 *)((u8 *)dst + 0x38) = 0;
    *(s32 *)((u8 *)dst + 0x3C) = 0x3F800000;
    *(s32 *)((u8 *)dst + 0x50) = 0;
    *(f32 *)((u8 *)dst + 0x54) = vMax;

    *(u8 *)((u8 *)dst + 0x78) = 0x80;
    *(u8 *)((u8 *)dst + 0x79) = 0x80;
    *(u8 *)((u8 *)dst + 0x7A) = 0x80;
    *(u8 *)((u8 *)dst + 0x7B) = 0x80;
    *(s32 *)((u8 *)dst + 0x7C) = 0x3F800000;
    *(f32 *)((u8 *)dst + 0x60) = halfWidth;
    *(f32 *)((u8 *)dst + 0x64) = negativeHalfHeight;
    *(s32 *)((u8 *)dst + 0x68) = 0;
    *(s32 *)((u8 *)dst + 0x6C) = 0x3F800000;
    *(f32 *)((u8 *)dst + 0x80) = uMax;
    *(f32 *)((u8 *)dst + 0x84) = vMax;

    *(u8 *)((u8 *)dst + 0xA8) = 0x80;
    *(u8 *)((u8 *)dst + 0xA9) = 0x80;
    *(u8 *)((u8 *)dst + 0xAA) = 0x80;
    *(u8 *)((u8 *)dst + 0xAB) = 0x80;
    *(s32 *)((u8 *)dst + 0xAC) = 0x3F800000;
    *(f32 *)((u8 *)dst + 0x90) = halfWidth;
    *(f32 *)((u8 *)dst + 0x94) = halfHeight;
    *(s32 *)((u8 *)dst + 0x98) = 0;
    *(s32 *)((u8 *)dst + 0x9C) = 0x3F800000;
    *(f32 *)((u8 *)dst + 0xB0) = uMax;
    *(s32 *)((u8 *)dst + 0xB4) = 0;
    return 4;
}

typedef struct Vertex_001DA5E0 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
    u8 pad10[8];
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    f32 u;
    f32 v;
    u8 pad28[8];
} Vertex_001DA5E0;

/* The corners of a card drawn flat on screen at (x, y) into `vertices`, scaled by `scaleIn` (two floats; NULL = 1.0). */
s32 SzDuel_GetCardNodeUnitOnScreen(s32 large, f32 x, f32 y, void *vertices, void *scaleIn) {
    f32 *scale = scaleIn;
    f32 width;
    f32 height;
    f32 halfWidth;
    f32 halfHeight;
    f32 z;
    Vertex_001DA5E0 *vertex;

    width = large ? 256 : 120;
    height = large ? 368 : 180;
    vertex = vertices;
    halfWidth = (scale ? width * scale[0] : width) / 2.0f;
    halfHeight = (scale ? height * scale[1] : height) / 2.0f;
    z = SzView_GetScreenDistance(0);

    vertex[0].r = 0x80;
    vertex[0].g = 0x80;
    vertex[0].b = 0x80;
    vertex[0].a = 0x80;
    vertex[0].q = 1.0f;
    vertex[0].x = x - halfWidth;
    vertex[0].y = y - halfHeight;
    vertex[0].z = z;
    vertex[0].w = 1.0f;
    vertex[0].u = 0.0f;
    vertex[0].v = 0.0f;

    vertex[1].r = 0x80;
    vertex[1].g = 0x80;
    vertex[1].b = 0x80;
    vertex[1].a = 0x80;
    vertex[1].q = 1.0f;
    vertex[1].x = x - halfWidth;
    vertex[1].y = y + halfHeight;
    vertex[1].z = z;
    vertex[1].w = 1.0f;
    vertex[1].u = 0.0f;
    vertex[1].v = height / 512.0f;

    vertex[2].r = 0x80;
    vertex[2].g = 0x80;
    vertex[2].b = 0x80;
    vertex[2].a = 0x80;
    vertex[2].q = 1.0f;
    vertex[2].x = x + halfWidth;
    vertex[2].y = y + halfHeight;
    vertex[2].z = z;
    vertex[2].w = 1.0f;
    vertex[2].u = width / 512.0f;
    vertex[2].v = height / 512.0f;

    vertex[3].r = 0x80;
    vertex[3].g = 0x80;
    vertex[3].b = 0x80;
    vertex[3].a = 0x80;
    vertex[3].q = 1.0f;
    vertex[3].x = x + halfWidth;
    vertex[3].y = y - halfHeight;
    vertex[3].z = z;
    vertex[3].w = 1.0f;
    vertex[3].u = width / 512.0f;
    vertex[3].v = 0.0f;
    return 4;
}

/* Draws card `card` as described by `draw`. */
void SzDuel_SetupCard(void *card, void *draw) {
    dotr_overlay_card_setup(card, draw);
}

typedef struct {
    u16 count;
    u16 prim;
    u32 flags;
    u64 regs;
} Tag_001DA7F0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} XYZ_001DA7F0;

typedef struct {
    u64 tag[2];
    u8 r, g, b, a;
    f32 q;
    u64 uv0;
    XYZ_001DA7F0 xyz0;
    u64 uv1;
    XYZ_001DA7F0 xyz1;
    u64 pad[4];
} Sprite_001DA7F0;

typedef struct {
    u64 tag[2];
    u8 r, g, b, a;
    f32 q;
    XYZ_001DA7F0 xyz0;
    XYZ_001DA7F0 xyz1;
    u64 end;
} Solid_001DA7F0;

typedef struct {
    u16 u : 14;
    u16 pad0 : 2;
    u16 v : 14;
    u16 pad1 : 2;
} UV_001DA7F0;

typedef struct {
    u8 tex;
    u8 pad;
    u16 u0;
    u16 v0;
    u16 u1;
    u16 v1;
} Entry_001DA7F0;

typedef struct {
    u16 x;
    u16 y;
} Pos_001DA7F0;

typedef struct {
    Pos_001DA7F0 name;
    Pos_001DA7F0 attr;
    Pos_001DA7F0 stars;
    Pos_001DA7F0 pic;
    Pos_001DA7F0 atkLabel;
    Pos_001DA7F0 atk;
    Pos_001DA7F0 defLabel;
    Pos_001DA7F0 def;
} Layout_001DA7F0;

typedef struct {
    s8 unused0 : 5;
    s8 card : 1;
    s8 unused6 : 2;
} GameFlags_001DA7F0;

typedef struct {
    u8 pad0[0x6A0];
    s32 slots[9];
    u8 pad6C4[0xD64 - 0x6C4];
    GameFlags_001DA7F0 flags;
} Game_001DA7F0;

typedef struct {
    s8 unused0 : 6;
    s8 alt : 1;
    s8 unused7 : 1;
} CardFlags_001DA7F0;

typedef struct {
    u8 pad0[0x3C];
    u16 id;
    u8 kind;
    u8 attr;
    u8 atk0;
    u8 def0;
    u8 atk1;
    u8 def1;
    u8 owner;
    u8 pad45[0x57 - 0x45];
    CardFlags_001DA7F0 flags;
} Card_001DA7F0;


struct Draw_001DA7F0_s {
    u8 pad0[0x44];
    u8 b, g, r, a;
    u8 pad48[0x81 - 0x48];
    s8 unused81 : 4;
    s8 large : 1;
    s8 unused81b : 3;
    u8 pad82;
    u8 unused83 : 4;
    u8 blend : 2;
    u8 unused83b : 2;
};

static enum dotr_duel_card_face card_face_route(const Card_001DA7F0 *card, s32 mode) {
    if (!card)
        return DOTR_CARD_BLANK;
    const bool hidden = SzGame_GetMenuNum(0x1E) != 0 && mode == 1 &&
                        lSzDuel_IsUnitHide((void *)card) != 0;
    if (card->id >= 0x356 && card->owner <= 1)
        return DOTR_CARD_BACK;
    if (hidden)
        return DOTR_CARD_CONCEALED;
    return card->id >= 0x356 || card->id == 0x29F ? DOTR_CARD_BLANK : DOTR_CARD_FACE;
}


typedef struct Packet_001DBC40 {
    u8 pad00[0x18];
    u8 red;
    u8 green;
    u8 blue;
    u8 alpha;
    u8 pad1C[0x14];
} Packet_001DBC40;

typedef struct Data_001DBC40 {
    u8 pad00[0x40];
    u8 blue;
    u8 green;
    u8 red;
    u8 alpha;
    u8 pad44[0x34];
    Packet_001DBC40 *packets;
    u8 pad7C[5];
    s8 flags : 7;
    s8 update : 1;
    s16 count : 12;
    s16 unused : 4;
} Data_001DBC40;

typedef struct {
    f32 position[4];
    u32 reserved, priority;
    u8 rgba[4];
    f32 weight, u, v;
    u8 unused[8];
} DotrCardProjectedNode;
_Static_assert(sizeof(DotrCardProjectedNode) == 0x30, "authored projected vertex");

static int capture_card_material(const Card_001DA7F0 *card, const Draw_001DA7F0 *draw,
                                 dotr_duel_card_material_t *out) {
    const enum dotr_duel_card_face face = card_face_route(card, SzGame_GetMode(1));
    *out = (dotr_duel_card_material_t){
        .face = face, .skin = 7, .large = draw->large != 0,
        .picture = UINT16_MAX, .alternate_picture = UINT16_MAX, .name = UINT16_MAX,
        .tint_mode = draw->blend, .tint = {draw->r, draw->g, draw->b, draw->a},
    };
    if (face == DOTR_CARD_BLANK)
        return 0;
    if (face == DOTR_CARD_CONCEALED || face == DOTR_CARD_BACK) {
        out->skin = 8 + card->owner;
        return 0;
    }
    const unsigned type = card->kind >> 5;
    out->skin = type;
    out->picture = card->id;
    /* Freeze the owner's art selection with this draw, even on a cold
     * cache. The name, level and stats still belong to the base card. */
    const int alternate = SzData_ExchSpecial(card->owner, card->id);
    if (alternate >= 0 && alternate < 871)
        out->alternate_picture = alternate;
    out->name = SzDuel_GetMsgName(card->id);
    out->attribute = SzDuel_Kind2Attr(type, card->attr);
    const int level = SzDuel_GetUnitLevel2((void *)card, 0);
    /* SzDuel_GetUnitLevel2 caps levels at 12. A missing record gives -1:
     * the original star loop emits nothing, but the face is still valid. */
    out->level = level > 0 ? level : 0;
    if (type == 0) {
        if (SzDuel_GetUnitConstEffect2((void *)card, 0) != NULL)
            out->skin = 6;
        out->show_stats = 1;
        const unsigned p1 = card->flags.alt ? card->atk1 : card->atk0;
        const unsigned p2 = card->flags.alt ? card->def1 : card->def0;
        const int addr = (s32)card;
        int atk = Ta_GetParamOfs(addr, p1, p2, 1) + SzDuel_GetUnitAP2((void *)card, 0);
        int def = Ta_GetParamOfs(addr, p1, p2, 0) + SzDuel_GetUnitDP2((void *)card, 0);
        out->attack = atk < 0 ? 0 : atk > 9999 ? 9999 : atk;
        out->defense = def < 0 ? 0 : def > 9999 ? 9999 : def;
    }
    return 0;
}

void dotr_duel_effect_card_session(void) {
    u8 *base = duelState.b;
    *(s32 *)(base + 0xC54) = 0;
    base[0xD64] &= (u8)~0x20;
}

int dotr_duel_capture_card_material(const void *source, const void *node,
                                    dotr_duel_card_material_t *out) {
    if (!node || !out)
        return -EINVAL;
    return capture_card_material(source, node, out);
}

static unsigned card_rgba8(unsigned value) {
    return value < 128 ? (value * 255u + 64u) >> 7 : 255;
}

/* A rejected projection has not published a draw or acquired media.
 * Remember the first instance of each fault for reporting after flip. */
static struct { int id, corner; unsigned depth; } card_skip[2];
static unsigned card_skip_pending, card_skip_seen;

static int skip_board_card(const Card_001DA7F0 *card, int corner, float depth) {
    const unsigned kind = corner >= 0;
    if (!(card_skip_seen & (1u << kind))) {
        card_skip[kind].id = card ? card->id : -1;
        card_skip[kind].corner = corner;
        __builtin_memcpy(&card_skip[kind].depth, &depth, sizeof(depth));
        card_skip_seen |= 1u << kind;
        card_skip_pending |= 1u << kind;
    }
    return 0;
}

/* Project the clipped polygon once, directly into ordered PVR corners.
 * The original card has one uniform color and UVs in 512-unit space.
 * Keep signed off-screen positions and the actual reciprocal camera depth. */
static int capture_view_card(const void *source, const void *node, dotr_duel_card_draw_t *out,
                             bool allow_update, bool board) {
    if (!node || !out)
        return -EINVAL;
    const Data_001DBC40 *data = node;
    const int count = data->count;
    if (count < 3)
        return count < 0 ? -EBADMSG : 0;
    if (!data->packets || count > DOTR_CARD_CORNERS)
        return -EBADMSG;
    dotr_card_lens_t lens;
    if (!dotr_rhview_card_lens(&lens))
        return board ? skip_board_card(source, -1, 0.0f) : -ERANGE;
    dotr_duel_card_draw_t next = {.count = count};
    const dotr_card_vertex_t *vertices = (const void *)data->packets;
    const bool update = allow_update && data->update;
    const unsigned argb = !update ? 0xffffffffu :
        (card_rgba8(data->alpha) << 24) | (card_rgba8(data->red) << 16) |
        (card_rgba8(data->green) << 8) | card_rgba8(data->blue);
    for (int i = 0; i < count; ++i) {
        const dotr_card_vertex_t *v = &vertices[i];
        const float z = v->position[2];
        if (!(z > 0.0f))
            return board ? skip_board_card(source, i, z) : -ERANGE;
        const float q = 1.0f / z;
        const float x = lens.x + v->position[0] * lens.fx * q;
        const float y = lens.y + v->position[1] * lens.fy * q;
        const float u = v->u * 512.0f, t = v->v * 512.0f;
        next.corners[i] = (dotr_duel_card_corner_t){x, y, q, u, t, argb};
    }
    const int status = capture_card_material(source, node, &next.material);
    if (status < 0)
        return status;
    *out = next;
    return 1;
}

static int capture_module_card(const void *source, const void *node, dotr_duel_card_draw_t *out,
                               const dotr_duel_card_material_t *bound, unsigned depth) {
    if (!node || !out)
        return -EINVAL;
    const Data_001DBC40 *data = node;
    const int count = data->count;
    if (count < 3)
        return count < 0 ? -EBADMSG : 0;
    if (!data->packets || count > DOTR_CARD_CORNERS)
        return -EBADMSG;
    const DotrCardProjectedNode *vertices = (const void *)data->packets;
    dotr_duel_card_draw_t next = {.count = (uint8_t)count};
    if (bound) {
        next.material = *bound;
    } else {
        const int status = capture_card_material(source, node, &next.material);
        if (status < 0)
            return status;
    }

    dotr_card_lens_t lens;
    if (!dotr_rhview_card_lens(&lens)) return -ERANGE;
    const float priority = dotr_u32_float(depth) * 0x1p-24f;
    for (int i = 0; i < count; ++i) {
        const DotrCardProjectedNode *v = &vertices[i];
        const float z = v->position[2];
        if (!(z > 0.0f))
            return -ERANGE;
        const unsigned r = card_rgba8(v->rgba[0]);
        const unsigned g = card_rgba8(v->rgba[1]);
        const unsigned b = card_rgba8(v->rgba[2]);
        const unsigned a = card_rgba8(v->rgba[3]);
        const float q = 1.0f / z;
        const float x = lens.x + v->position[0] * lens.fx * q;
        const float y = lens.y + v->position[1] * lens.fy * q;
        next.corners[i] = (dotr_duel_card_corner_t){
            .x = x, .y = y, .reciprocal_w = depth ? priority : q,
            .u = v->u * 512.0f, .v = v->v * 512.0f,
            .argb = a << 24 | r << 16 | g << 8 | b,
        };
    }
    *out = next;
    return 1;
}

int dotr_duel_capture_card_draw(const void *source, const void *node, dotr_duel_card_draw_t *out) {
    return capture_view_card(source, node, out, true, false);
}

int dotr_duel_capture_board_card(const void *source, const void *node, dotr_duel_card_draw_t *out) {
    return capture_view_card(source, node, out, true, true);
}

void dotr_duel_report_card_skip(void) {
    extern int printf(const char *, ...);
    while (card_skip_pending) {
        const unsigned i = __builtin_ctz(card_skip_pending);
        printf("DotR board card skipped: %s id=%d corner=%d depth=%08x\n",
               i ? "depth" : "lens", card_skip[i].id, card_skip[i].corner, card_skip[i].depth);
        card_skip_pending &= card_skip_pending - 1;
    }
}

int dotr_duel_capture_rule_card(const void *source, const void *node, dotr_duel_card_draw_t *out) {
    return capture_view_card(source, node, out, false, false);
}

int dotr_duel_capture_effect_card_draw(const void *source, const void *node, dotr_duel_card_draw_t *out) {
    return capture_module_card(source, node, out, NULL, 0);
}

int dotr_duel_capture_bound_card_draw(const dotr_duel_card_material_t *material, const void *node,
                                      unsigned depth, dotr_duel_card_draw_t *out) {
    return material ? capture_module_card(NULL, node, out, material, depth) : -EINVAL;
}

int dotr_duel_capture_join_card(const void *source, float x, unsigned alpha, dotr_duel_card_draw_t *out) {
    if (!source || !out || alpha > 128)
        return -EINVAL;
    _Alignas(16) u8 draw[0x90] = {0};
    _Alignas(16) dotr_card_vertex_t projected[4];
    Object_001DA2B0 *object = (void *)draw;
    Data_001DBC40 *node = (void *)draw;
    SzDuel_ClearDrawCard(draw);
    draw[0x81] &= ~0x40u; /* The authored join cards clear colored. */
    node->alpha = alpha;
    object->vertices = projected;
    dotr_duel_card_screen(draw, 0, x, 0.0f);
    const int status = dotr_duel_capture_card_draw(source, draw, out);
    if (status > 0) {
        out->mode = DOTR_CARD_EFFECT_DRAW;
        /* The preprojected screen card uses SzDuel_SetCardDefPrioZ. */
        for (unsigned i = 0; i < out->count; ++i)
            out->corners[i].reciprocal_w = 0xfffffe * 0x1p-24f;
    }
    return status;
}

int dotr_duel_capture_map_reward(int side, int x, int rotation, dotr_duel_card_draw_t *out) {
    if (!out || (unsigned)side > 1)
        return -EINVAL;
    /* Taku_Camp_Card_Get: the first argument slides across the screen;
     * the last one is the Y rotation, not a screen depth. */
    _Alignas(16) u8 draw[0x90] = {0};
    SzDuel_ClearDrawCard(draw);
    Object_001D9F00 *node = (void *)draw;
    node->control80.bytes.flags.mode = 1;
    node->control80.bytes.flags.split = 1;
    node->control80.bytes.flags.rotation = 1;
    node->control80.bytes.flags.flag7 = 0;
    const float scale[2] = {0.5f, 0.5f};
    __builtin_memcpy(node->orientation, scale, sizeof scale);
    Ex3d_GetLookVector(node->rotation);
    node->position[0] = node->position[2] = node->position[3] = 0;
    node->position[1] = rotation;
    Ex3d_GetPointOnScreen(draw, (float)x, 0.0f);
    const int facing = dotr_duel_card_world(draw, 1);
    /* The original initializes id 999 and sets only its owner. No stats,
     * database access, card session or depth-state change is required. */
    const Card_001DA7F0 card = {.id = 999, .owner = side};
    return dotr_duel_capture_card_draw(facing ? &card : NULL, draw, out);
}

int dotr_duel_capture_starter_card(unsigned row, float x, float y, dotr_duel_card_draw_t *out) {
    if (!out || row >= 871)
        return -EINVAL;
    _Alignas(16) s32 input[24], draw[36] = {0};
    _Alignas(16) dotr_card_vertex_t projected[4];
    Object_001DA2B0 *node = (void *)draw;
    SzDuel_ClearDrawCard(draw);
    /* Exact scale words from Taku_DECK_CARD_DISP. Its zero parameter
     * disables clipping, and the cleared node selects the large card. */
    const uint32_t scale_words[2] = {0x3ef00000, 0x3efa6f4e};
    float scale[2];
    __builtin_memcpy(scale, scale_words, sizeof(scale));
    SzDuel_InitCardInfo(input, row);
    node->vertices = projected;
    node->field82.count = SzDuel_GetCardNodeUnitOnScreen(node->field80.bytes.flags.flag4,
                                                       x, y, projected, scale);
    const int status = dotr_duel_capture_card_draw(input, draw, out);
    if(status > 0) {
        for(unsigned i = 0; i < out->count; ++i)
            out->corners[i].reciprocal_w = (0xfffff8u + 1u) * 0x1p-24f;
    }
    return status;
}

unsigned dotr_duel_dealt_rows(uint16_t rows[5]) {
    const unsigned side = SzDuel_GetTurnOwner();
    if (side > 1) return 0;
    const unsigned control = DUEL_PLAYER(side)->duelistId;
    if (control != 0x64 && control != 0x65 &&
        (side || !dotr_lesson_pair(control, DUEL_PLAYER(1)->duelistId)))
        return 0;
    unsigned count = 0;
    /* The foreground hand emits in descending slot order. */
    for (int i = SzDuel_GetHandCount(side); i > 0; --i) {
        unsigned id = SzDuel_InqHand(side, i-1) & 0xfff;
        if (id < 0x356 && id != 0x29f)
            rows[count++] = SzData_ExchSpecial(side, id);
    }
    return count;
}

/* Mode init has already packed the lesson deck. Mirror InitHandUp's ordinary
 * draws without advancing the deck, allocating nodes or rolling destiny. */
int dotr_duel_opening_hand(dotr_duel_hand_draw_t *out) {
    out->count = 0;
    if (!dotr_lesson_pair(DUEL_PLAYER(0)->duelistId, DUEL_PLAYER(1)->duelistId))
        return 0;
    const unsigned side = SzDuel_GetTurnOwner();
    if (side > 1)
        return -ERANGE;
    const DuelPlayer *player = DUEL_PLAYER(side);
    const int have = SzDuel_GetHandCount(side);
    const int deck = SzDuel_GetDeckCount(side);
    int count = have + deck < 5 ? have + deck : 5;
    if (deck && player->destinyDraw && !(player->destinyDraw & 0x80) && count == 5)
        --count;
    for (int i = 0; i < count; ++i) {
        const int raw = i < have ? SzDuel_InqHand(side, i) : SzDuel_InqDeck(side, i - have);
        const unsigned id = raw & 0xfff;
        if (id >= 0x356 || id == 0x29f)
            continue;
        _Alignas(16) u8 input[96] = {0};
        Entry_001D89F0 *entry = (void *)input;
        SzDuel_InitCardInfo(input, id);
        entry->player = side;
        entry->slot = i + 1;
        entry->field40 = player->cursorX;
        entry->field41 = player->cursorZ;
        entry->field48 = Ta_GetSummonRev(side, id);
        entry->flags57.enabled = entry->flags58.bit0 = entry->flags58.bit2 = -1;
        const Draw_001DA7F0 draw = {0};
        dotr_duel_card_material_t *m = &out->cards[out->count].material;
        int status = capture_card_material((const void *)input, &draw, m);
        if (status < 0)
            return status;
        if (m->face == DOTR_CARD_FACE)
            ++out->count;
    }
    return 0;
}

int dotr_duel_capture_starter_material(unsigned row, dotr_duel_card_material_t *out) {
    if (!out || row >= 871)
        return -EINVAL;
    _Alignas(16) s32 input[24], draw[36] = {0};
    SzDuel_ClearDrawCard(draw);
    SzDuel_InitCardInfo(input, row);
    return dotr_duel_capture_card_material(input, draw, out);
}

int dotr_duel_capture_popup_cards(dotr_duel_card_draw_t cards[5]) {
    const DuelState *d=&duelState.s;
    if(!cards) return -EINVAL;
    if(d->popupState[0]==11) {
        /* The treasure uses the starter's two scale words and screen node. */
        if(d->popupState[2]==18) return -EBADMSG;
        dotr_duel_effect_card_session();
        int rc=dotr_duel_capture_starter_card(d->popupValue[0],0,488-8*d->popupPos[0][1],cards);
        if(rc<=0) return rc ? rc : -EBADMSG;
        cards->mode=DOTR_CARD_EFFECT_DRAW;
        for(unsigned i=0;i<cards->count;++i)
            cards->corners[i].reciprocal_w=0xfffffe * 0x1p-24f;
        return 1;
    }
    if(d->popupState[2]!=18) return 0;
    unsigned side=d->popupValue[2], count=0;
    if(side>1) return -EBADMSG;
    dotr_duel_effect_card_session();
    for(int i=0;i<5;++i) {
        int id=SzDuel_InqHand(side,i);
        if(id<0 || (id&0xfff)==999) continue;
        if((id&0xfff)>=854) return -ERANGE;
        _Alignas(16) u8 input[96]={0}, draw[0x90]={0};
        _Alignas(16) dotr_card_vertex_t vertices[4];
        SzDuel_InitCardInfo(input,id&0xfff);
        input[0x44]=side;
        SzDuel_ClearDrawCard(draw);
        draw[0x81]&=~0x50u;
        ((Object_001DA2B0 *)draw)->vertices=vertices;
        dotr_duel_card_screen(draw,0,d->popupPos[2][0]-250+125*i,d->popupPos[2][1]);
        int rc=dotr_duel_capture_card_draw(input,draw,&cards[count]);
        if(rc<=0) return rc ? rc : -EBADMSG;
        cards[count].mode=DOTR_CARD_EFFECT_DRAW;
        for(unsigned k=0;k<cards[count].count;++k)
            cards[count].corners[k].reciprocal_w=0xfffffe * 0x1p-24f;
        ++count;
    }
    return count;
}


/* Draws a card node. */
void SzDuel_DrawCard(s32 node) {
    const Data_001DBC40 *data = (const void *)node;
    unsigned depth = 0xffffff;
    if(data && data->packets && data->count >= 3 && data->count <= DOTR_CARD_CORNERS) {
        const DotrCardProjectedNode *vertices = (const void *)data->packets;
        depth = vertices[0].priority & 0xffffff;
        for(int i = 1; i < data->count; ++i)
            if((vertices[i].priority & 0xffffff) != depth)
                depth = 0; /* Reject mixed depths at the uniform-depth anchor. */
    }
    dotr_overlay_card_draw(data, depth);
}



typedef union {
    dotr_quadword q[4];
    f32 v[4][4];
} Points_001DC790;


extern Points_001DC790 D_00291590;
extern u8 leaderBaseIcons[]; /* original: gSzDuel_Base */
extern u8 DeckLeaderRoseSize;

int dotr_duel_capture_leader_base(unsigned side, const float position[3], uint8_t alpha,
                                 bool outline, dotr_duel_leader_base_t *out) {
    if(side > 1 || !position || !out)
        return -EINVAL;
    const Unit *leader = (const Unit *)SzDuel_GetUnit(side, 0);
    if(!leader || leader->cardModel)
        return 0;
    const MapInfo *tile = SzDuel_GetMapInfo(leader->locCol, leader->locRow);
    if(!tile)
        return -ENODATA;
    const unsigned gain = leader->status.fCardBusy || leader->modelStatusFlags.fCardColBusy ?
                          128u : tile->mapAlpha;

    Points_001DC790 points = D_00291590;
    const float size = (16.666666f * DeckLeaderRoseSize) / 128.0f;
    points.v[0][0] = points.v[1][0] = size;
    points.v[2][0] = points.v[3][0] = -size;
    points.v[0][2] = points.v[3][2] = size;
    points.v[1][2] = points.v[2][2] = -size;
    float rotation[4];
    Points_001DC790 matrix;
    SzModel_GetRot(leader->modelId, rotation);
    rotation[2] = rotation[0] = 0;
    RhGeom_GetRotXYZMatrix(&matrix, rotation);
    RhGeom_MulMatrixVectorArray(&points, &matrix, &points, 4);

    dotr_duel_leader_base_t result = {
        .outline_rgb = {(tile->BorderOutline.r * gain) >> 7,
                        (tile->BorderOutline.g * gain) >> 7,
                        (tile->BorderOutline.b * gain) >> 7},
        .intensity = (leader->CardHighlight * gain) >> 7,
        .opacity = alpha, .side = side, .outline = outline,
    };
    for(unsigned i = 0; i < 4; ++i) {
        for(unsigned axis = 0; axis < 3; ++axis)
            result.corners[i][axis] = position[axis] + points.v[i][axis];
    }
    *out = result;
    return 1;
}
