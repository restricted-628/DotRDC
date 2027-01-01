#include "common.h"

/* shape c572:01E00080: Ta_SetGravityEffect moves the target unit's
 * model and card to a reserved board square. No graphics submission. */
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
