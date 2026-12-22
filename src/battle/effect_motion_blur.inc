/* Starts a motion blur on the effect target's model. */
void SzEffect_ReqMotionBlur(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    SzEffect_ReqMotionBlur2(effectSource, arg0, arg1, arg2, arg3, arg4);
}

/* Starts a motion blur trail on unit `id`'s model. */
s32 SzEffect_ReqMotionBlur2(s32 id, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_ReqMotionBlur();
#endif
    s32 hi;
    s32 lo;

    hi = id >> 8;
    lo = id & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(hi, lo);
    if (id < 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    return SzModel_ReqMotionBlur(id, (s16)arg1, arg2, (void *)arg3, (void *)arg4, arg5);
#else
    return SzModel_ReqMotionBlur(id, arg1, arg2, arg3, arg4, arg5);
#endif
}
