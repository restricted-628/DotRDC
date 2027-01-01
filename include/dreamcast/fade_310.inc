static s32 DOTR_LOCAL_FADE(void *timer, s32 tex) {
    (void)tex;
    if (!ShFx_isTimer(timer)) return 0;
    dotr_b_mesh_fade(timer);
    return 1;
}
