/* Sets the colour of unit `id`'s model ((side << 8) | unit; `id` then holds the model slot). */
#ifdef DOTR_DREAMCAST
void SzEffect_SetModelRgba2(s32 id, const void *color) {
#else
void SzEffect_SetModelRgba2(s32 id, s32 color) {
#endif
    SzEffect_SetModelRgbaX(id, -1, color);
}

/* Sets the colour (`mode`, `value`) of unit `id`'s model (side in the high byte, slot in the low byte). */
#ifdef DOTR_DREAMCAST
s32 SzEffect_SetModelRgbaX(s32 id, s32 mode, const void *value) {
#else
s32 SzEffect_SetModelRgbaX(s32 id, s32 mode, s32 value) {
#endif
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    return SzModel_SetRgba(id, mode, value);
#else
    return SzModel_SetRgba(id, mode, (void *) value);
#endif
}

/* The colour of the effect target's model. */
#ifdef DOTR_DREAMCAST
void SzEffect_GetModelRgba(u8 *arg0) {
#else
void SzEffect_GetModelRgba(s32 arg0) {
    extern s32 SzEffect_GetModelRgba2();
#endif

    SzEffect_GetModelRgba2(effectTarget, arg0);
}

/* The colour of unit `id`'s model ((side << 8) | unit) into `out`. */
s32 SzEffect_GetModelRgba2(s32 id, u8 *out) {
    if (SzEffect_GetModelRgbaX(id, out) >= 0) {
        return 1;
    }
    return 0;
}

/* The colour of unit `id`'s model into `out` (side in the high byte, slot in the low byte). */
s32 SzEffect_GetModelRgbaX(s32 id, u8 *out) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side = id >> 8;
    s32 slot = id & 0xFF;

    out[3] = 0x80;
    out[0] = 0x80;
    out[1] = 0x80;
    out[2] = 0x80;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return -1;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return -1;
    }
    return SzModel_GetRgba(id, out);
}
