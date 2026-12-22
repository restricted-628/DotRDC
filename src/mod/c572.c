#include "common.h"

/* shape c572:01E00080: Ta_SetGravityEffect moves the target unit's
 * model and card to a reserved board square. No graphics submission. */
#ifdef DOTR_DREAMCAST
typedef struct {
    Vec4f card, model;
    s32 unit, left;
} GravityMove;

static s32 func_01E00080_c572(void *work, s32 code) {
    GravityMove *move = work;
    if (code >= 0) {
        move->unit = SzEffect_GetTarget();
        SzEffect_SetBusyFlag2(move->unit, 1);
        SzDuel_CalcUnitPos(code & 255, code >> 8, 0, &move->card);
        move->model = move->card;
        move->model.y = 50.0f;
        move->left = 32;
        return 0;
    }

    /* Keep the two authored tail ticks (steps 0 and -1), and read each
     * live position independently: a hidden model must not stall its card. */
    const s32 steps = move->left - 2;
    Vec4f pos;
    if (SzEffect_IsModelStandby2(move->unit)) {
        SzEffect_GetModelPos2(move->unit, &pos);
        LkOBJ_TransitVector(&pos, &move->model, steps);
        SzEffect_SetModelPos2(move->unit, &pos);
    }
    if (SzEffect_IsCardStandby2(move->unit)) {
        SzEffect_GetCardPos2(move->unit, &pos);
        LkOBJ_TransitVector(&pos, &move->card, steps);
        SzEffect_SetCardPos2(move->unit, &pos);
    }
    if (--move->left > 0)
        return 0;
    SzEffect_SetBusyFlag2(move->unit, 0);
    return 8;
}
#else

typedef struct {
    Vec4f eye;
    Vec4f at;
    Vec4f eye1;
    Vec4f at1;
    s32 n;
    s32 left;
    s32 tick;
    s32 pad4C;
    s32 ch;
    s32 id;
    s32 cam;
    u8 pad5C[4];
} Move_c572_01E00080;

static s32 func_01E00080_c572(s32 arg0, s32 code) {
    DOTR_PS2_IMPORT(extern u8 *func_00207500(void);)
    DOTR_PS2_IMPORT(extern void func_00195108(void *, s32);)
    DOTR_PS2_IMPORT(extern s32 func_001F5380(void);)
    DOTR_PS2_IMPORT(extern s32 func_001F5970(s32 unit, s32 on);)
    DOTR_PS2_IMPORT(extern void func_001E10F0(s32, s32, s32, void *);)
    DOTR_PS2_IMPORT(extern s32 func_001F5EC0(s32);)
    DOTR_PS2_IMPORT(extern s32 func_001F5F90(s32, void *);)
    DOTR_PS2_IMPORT(extern void func_00104490(f32 *pos, f32 *target, s32 steps);)
    DOTR_PS2_IMPORT(extern s32 func_001F5F00(s32 id, void *pos);)
    DOTR_PS2_IMPORT(extern s32 func_001F5AF0(s32);)
    DOTR_PS2_IMPORT(extern s32 func_001F5BD0(s32 unit, void *outVec);)
    DOTR_PS2_IMPORT(extern void func_001F5B70(s32, void *);)

    Move_c572_01E00080 *m = (Move_c572_01E00080 *)arg0;

    (s32)func_00207500();
    if (code >= 0) {
        func_00195108(m, 0x60);
        m->pad4C = 0;
        m->left = 0x20;
        m->tick = 0;
        m->cam = func_001F5380();
        func_001F5970(m->cam, 1);
        m->n = 30;
        m->ch = code & 0xFF;
        m->id = code >> 8;
        func_001E10F0(m->ch, m->id, 0, &m->at1);
        func_001E10F0(m->ch, m->id, 0, &m->eye1);
        m->eye1.y = 50.0f;
        return 0;
    }
    if (func_001F5EC0(m->cam) != 0) {
        func_001F5F90(m->cam, &m->eye.x);
        func_00104490(&m->eye.x, &m->eye1.x, m->n);
        func_001F5F00(m->cam, &m->eye);
    }
    if (func_001F5AF0(m->cam) != 0) {
        func_001F5BD0(m->cam, &m->at);
        func_00104490(&m->at.x, &m->at1.x, m->n);
        func_001F5B70(m->cam, &m->at);
    }
    m->n--;
    m->tick++;
    m->left--;
    if (m->left <= 0) {
        func_001F5970(m->cam, 0);
        return 8;
    }
    return 0;
}
#endif
