/* Sea reflection state belongs to the authored draw, never the replay.
 * The reflected camera and per-actor overrides are values: no model colour,
 * global view or temporary render surface is left installed by capture. */
static int ripple_step(void) {
    return (int)(3.0f * (func_0019A5C8() / 2147483648.0f)) != 0;
}

static void sea_ripples(dotr_battle_mirror_t *plan, float *eye) {
    extern s16 sTrimX[4], sTrimY[4], sFlipX, sFlipY;
    if (!(SzGame_GetFrameCount() & 1) && !SzModel_GetPauseFlag(8)) {
        float d = RhGeom_GetVectorScalor(eye);
        int range = d <= 100 ? 12 : d <= 600 ? 6 + (int)(600.0f / d) : 6;
        for (int i = 3; i > 0; --i) {
            sTrimX[i] = sTrimX[i-1];
            sTrimY[i] = sTrimY[i-1];
        }
        if (ripple_step()) sTrimX[0] += sFlipX;
        if (ripple_step()) sTrimY[0] += sFlipY;
        int x = sTrimX[0] < 0 ? -sTrimX[0] : sTrimX[0];
        if (x > range || (x > range / 2 && !ripple_step()))
            sFlipX = sTrimX[0] > 0 ? -1 : 1;
        if (sTrimY[0] > 2 * range || sTrimY[0] < 0 ||
            (sTrimY[0] > range && !ripple_step()))
            sFlipY = sTrimY[0] > range ? -1 : 1;
    }
    for (int i = 0; i < 4; ++i) {
        plan->layer[i].x_offset = sTrimX[i];
        plan->layer[i].bottom_offset = sTrimY[i];
        plan->layer[i].opacity = 16;
    }
    plan->layer[4].opacity = 48;
}

int dotr_battle_capture_mirror(dotr_battle_mirror_t *out) {
    extern s32 battleLoadedStage;
    extern float D_00292310[4][4], D_00292350[3];
    if (!out) return -EINVAL;
    if (battleLoadedStage != 4) return -ESTALE;
    float *eye = (float *)SzView_GetSP(0);
    if (!eye) return -ENODATA;
    _Alignas(16) float center[4], normal[4], toward[4];
    Ex3d_GetPointsAverage(4, D_00292310, center);
    Ex3d_GetSurfaceNormal(4, D_00292310, normal);
    Ex3d_GetViewVector(eye, 4, D_00292310[0], toward);
    if (!(RhGeom_InnerProduct(toward, normal) > 0)) return 0;

    dotr_battle_mirror_t plan = {.count=1, .slots={15}};
    for (int side = 0; side < 2; ++side) {
        int unit = battleStateWords[side];
        if (unit < 0) continue;
        const u8 *card = (const u8 *)SzDuel_GetUnit(unit >> 8, unit & 255);
        if (!card) continue;
        unsigned slot = card[0x46];
        if (!SzModel_IsModelDisp(slot)) continue;
        u8 color[4];
        if (SzModel_GetRgba(slot, color) < 0) return -ESTALE;
        plan.actor_alpha[plan.count-1] = color[3];
        plan.slots[plan.count++] = slot;
    }
    plan.slots[plan.count++] = 7;
    plan.slots[plan.count++] = 16;
    __builtin_memcpy(plan.light, D_00292350, sizeof plan.light);

    /* The mirror helper saves one view. It must not pop a caller's view
     * if the two-entry camera stack is already full. */
    _Alignas(16) struct {
        float matrix[16], position[4], direction[4], reserved[8];
        int roll, tail[3];
    } camera;
    _Static_assert(sizeof camera == 0x90, "reflection view");
    if (viewStackIndex || !RhView_PushFakeMirror(center, normal, &camera)) return -EBUSY;
    __builtin_memcpy(plan.eye, camera.position, sizeof plan.eye);
    __builtin_memcpy(plan.direction, camera.direction, sizeof plan.direction);
    plan.roll = camera.roll;
    if (!RhView_PopFakeMirror(&camera)) return -EIO;
    sea_ripples(&plan, eye);
    *out = plan;
    return 1;
}
