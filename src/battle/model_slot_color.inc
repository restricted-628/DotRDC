s32 SzModel_GetRgba(s32 index, void *out) {
    if ((u32)index >= 0x54 || modelSlots[index] == NULL)
        return -1;
    u8 *slot = (u8 *)modelSlots[index];
    if (out != NULL) {
        u8 color[4];
        __builtin_memcpy(color, slot + 0x12c, sizeof(color));
        __builtin_memcpy(out, color, sizeof(color));
    }
    return slot[0x1f8] & 3;
}

/* The recovered slot struct only names its prefix. Use the actual slot base
 * for the later flag byte. Load all four input bytes before any color store. */
s32 SzModel_SetRgba(s32 index, s32 mixMode, const void *rgba) {
    if ((u32)index >= 0x54 || modelSlots[index] == NULL)
        return 0;
    u8 *slot = (u8 *)modelSlots[index];
    if ((u32)mixMode < 4)
        slot[0x1f8] = (slot[0x1f8] & ~3u) | (u8)mixMode;
    u8 color[4] = {0x80, 0x80, 0x80, 0x80};
    if (rgba != NULL)
        __builtin_memcpy(color, rgba, sizeof(color));
    __builtin_memcpy(slot + 0x12c, color, sizeof(color));
    return 1;
}
