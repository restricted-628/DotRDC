#ifdef DOTR_DREAMCAST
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
#else
typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} Color_001F2660;

/* Model slot `index`'s colour into `out`. */
s32 SzModel_GetRgba(s32 index, void *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    if (out != NULL) {
        *(Color_001F2660 *)out = *(Color_001F2660 *)&obj->pad040[0xEC];
    }
    return *(u8 *)((u8 *)obj + 0x1F8) & 3;
}
#endif

#ifdef DOTR_DREAMCAST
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
#else
typedef struct {
    u8 mode : 2;
    u8 reserved : 6;
} Flags_001F26E0;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} Color_001F26E0;

/* Sets model slot `index`'s colour (`mode` says how it mixes). */
s32 SzModel_SetRgba(s32 index, s32 mixMode, void *rgba) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (mixMode >= 0 && mixMode < 4) {
        ((Flags_001F26E0 *)((u8 *)obj + 0x1F8))->mode = mixMode;
    }
    if (rgba != NULL) {
        *(Color_001F26E0 *)&obj->pad040[0xEC] = *(Color_001F26E0 *)rgba;
    } else {
        obj->pad040[0xEC] = obj->pad040[0xED] = obj->pad040[0xEE] = 0x80;
        obj->pad040[0xEF] = 0x80;
    }
    return 1;
}
#endif
