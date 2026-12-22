/* Effect helpers, part 4 of 4 of one original Konami file: the object helpers the effect scripts call (OBJ_*, MODEL_*, CARD_*, PAINT_*, ...). */

#include "common.h"
#ifdef DOTR_DC_FUSED_TRS
#include "dreamcast/model_placement.h"
#endif

typedef struct Rect_00105D00 {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s32 padding[2];
} Rect_00105D00;

/* Fills effect record `dst` with the built-in data of `kind` number `index`. */
void RH2_DATA_IN(void *dst, s16 kind, s16 index) {
    Rect_00105D00 rect;

    if (kind == 0) {
        rect.x = 0x40;
        rect.y = 0;
        rect.w = 0x3F;
        rect.h = 0x3F;
        *(Rect_00105D00 *)dst = rect;
        return;
    } else if (kind == 1) {
        rect.x = 0xF0;
        rect.y = index * 0x10;
        rect.w = 0x10;
        rect.h = 0x10;
        *(Rect_00105D00 *)dst = rect;
        return;
    } else if (kind == 2) {
        rect.w = 0x1F;
        rect.h = 0x40;
        if (index == 0) {
            rect.x = 0x8F;
            rect.y = 0;
            *(Rect_00105D00 *)dst = rect;
            return;
        } else {
            rect.x = 0x8F;
            rect.y = 0x3F;
            *(Rect_00105D00 *)dst = rect;
            return;
        }
    } else if (kind == 3) {
        rect.x = 0x80;
        rect.y = 0x80;
        rect.w = 0x7F;
        rect.h = 0x3F;
        *(Rect_00105D00 *)dst = rect;
        return;
    } else if (kind == 4) {
        rect.w = 0x3F;
        rect.h = 0x20;
        if (index == 0) {
            rect.x = 0x80;
            rect.y = 0x80;
            *(Rect_00105D00 *)dst = rect;
            return;
        } else if (index == 1) {
            rect.x = 0x80;
            rect.y = 0xA0;
            *(Rect_00105D00 *)dst = rect;
            return;
        } else if (index == 2) {
            rect.x = 0xC0;
            rect.y = 0x80;
            *(Rect_00105D00 *)dst = rect;
            return;
        } else if (index == 3) {
            rect.x = 0xC0;
            rect.y = 0xA0;
            *(Rect_00105D00 *)dst = rect;
            return;
        }
    } else if (kind == 5) {
        rect.x = 0x8F;
        rect.y = 0;
        rect.w = 0x1F;
        rect.h = 0x7F;
        *(Rect_00105D00 *)dst = rect;
        return;
    } else if (kind == 6) {
        rect.x = 0xB0;
        rect.y = 0;
        rect.w = 0x3B;
        rect.h = 0x1F;
        *(Rect_00105D00 *)dst = rect;
        return;
    }
    rect.x = 0;
    rect.y = 0;
    rect.w = 0x60;
    rect.h = 0x60;
    *(Rect_00105D00 *)dst = rect;
}

typedef struct Rect_00106080 {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s32 unk8;
    s32 unkC;
} Rect_00106080;

/* Fills effect record `dst` with the built-in data of `kind` number `index` (second table). */
void RH2_DATA_IN2(void *dst, s16 kind, s16 index) {
    Rect_00106080 rect;

    if (kind == 0x8C) {
        if (index == 0) {
            rect.x = 1;
            rect.y = 1;
            rect.w = 0x1E;
            rect.h = 0x7E;
        }
    } else if (kind == 0x8D) {
        if (index == 0) {
            rect.x = 0;
            rect.y = 0x80;
        } else if (index == 1) {
            rect.x = 0x20;
            rect.y = 0x80;
        } else if (index == 2) {
            rect.x = 0x40;
            rect.y = 0x80;
        }
        rect.w = 0x1F;
        rect.h = 0x7F;
    } else if (kind == 0x8E) {
        if (index < 4) {
            rect.x = 0x21;
            rect.y = (index << 5) + 1;
        } else {
            rect.x = 0x41;
            rect.y = ((index - 4) << 5) + 1;
        }
        rect.w = 0x1E;
        rect.h = 0x1E;
    } else if (kind == 0x8F) {
        rect.x = 0x60;
        rect.y = 0xF0;
        rect.w = 0x9F;
        rect.h = 0xF;
    } else if (kind == 0x96) {
        rect.x = (index * 0x2C) + 0xA;
        rect.y = 0;
        rect.w = 0x2B;
        rect.h = 0x7F;
    } else if (kind == 0x97) {
        rect.x = 0x8F;
        rect.y = 0;
        rect.w = 0x1F;
        rect.h = 0x7F;
    } else if (kind == 0x98) {
        rect.x = 0xB0;
        rect.y = 0;
        rect.w = 0x3B;
        rect.h = 0x1F;
    } else if (kind == 0x99) {
        rect.x = 0xF1;
        rect.y = index * 0x10;
        rect.w = 0xE;
        rect.h = 0xF;
    } else if (kind == 0x9A) {
        rect.x = (index << 5) + 0xB1;
        rect.y = 0x21;
        rect.w = 0x1E;
        rect.h = 0x1E;
    } else if (kind == 0x9B) {
        if (index < 2) {
            rect.x = (index << 5) + 0xB1;
            rect.y = 0x41;
        } else {
            rect.x = ((index - 2) << 5) + 0xB1;
            rect.y = 0x61;
        }
        rect.w = 0x1E;
        rect.h = 0x1E;
    } else if (kind == 0x9C) {
        rect.x = 0x80;
        rect.y = 0x81;
        rect.w = 0x7F;
        rect.h = 0x3F;
    } else if (kind == 0x9D) {
        if (index < 4) {
            rect.x = (index << 5) + 0x80;
            rect.y = 0xC1;
        } else {
            rect.x = ((index - 4) << 5) + 0x80;
            rect.y = 0xE1;
        }
        rect.w = 0x1F;
        rect.h = 0x1F;
    } else if (kind == 0x9E) {
        rect.x = 1;
        rect.y = (index * 0xA) + 0xD1;
        rect.w = 8;
        rect.h = 8;
    } else if (kind == 0x9F) {
        if (index < 2) {
            rect.x = (index * 0x3B) + 0xB;
            rect.y = 0x81;
        } else {
            rect.x = ((index - 2) * 0x3B) + 0xB;
            rect.y = 0xC1;
        }
        rect.w = 0x38;
        rect.h = 0x3F;
    } else if (kind == 0x64) {
        rect.w = 0x12;
        rect.h = 0x1F;
        if (index == 0) {
            rect.x = 1;
            rect.y = 1;
        } else if (index == 1) {
            rect.x = 0x15;
            rect.y = 1;
        } else if (index == 2) {
            rect.x = 0x29;
            rect.y = 1;
        } else if (index == 3) {
            rect.x = 0x3D;
            rect.y = 1;
        } else if (index == 4) {
            rect.x = 1;
            rect.y = 0x21;
        } else if (index == 5) {
            rect.x = 0x15;
            rect.y = 0x21;
        } else if (index == 6) {
            rect.x = 0x29;
            rect.y = 0x21;
        } else if (index == 7) {
            rect.x = 0x3D;
            rect.y = 0x21;
        }
    } else if (kind == 0x65) {
        rect.x = 0x50;
        rect.y = 0;
        rect.w = 0x2F;
        rect.h = 0x3F;
    } else if (kind == 0x6E) {
        rect.x = index << 6;
        rect.y = 0;
        rect.w = 0x3F;
        rect.h = 0x3F;
    } else if (kind == 0x3C) {
        rect.x = index << 6;
        rect.y = 0;
        rect.w = 0x3F;
        rect.h = 0x3F;
    } else if (kind == 0x3D) {
        rect.w = 0x1F;
        rect.h = 0x1F;
        if (index == 0) {
            rect.x = 0x21;
            rect.y = 0;
        } else if (index == 1) {
            rect.x = 0x21;
            rect.y = 0x21;
        } else if (index == 2) {
            rect.x = 0x41;
            rect.y = 0;
        } else if (index == 3) {
            rect.x = 0x41;
            rect.y = 0x21;
        }
    } else if (kind == 0x5A) {
        rect.x = index << 6;
        rect.y = 1;
        rect.w = 0x3F;
        rect.h = 0x3F;
    } else if (kind == 0x14) {
        if (index < 4) {
            rect.x = index << 5;
            rect.y = 1;
        } else {
            rect.x = (index - 4) << 5;
            rect.y = 0x21;
        }
        rect.w = 0x1F;
        rect.h = 0x1F;
    } else if (kind == 0x82) {
        rect.w = 0x12;
        rect.h = 0x1F;
        if (index == 0) {
            rect.x = 1;
            rect.y = 0x41;
        } else if (index == 1) {
            rect.x = 0x15;
            rect.y = 0x41;
        } else if (index == 2) {
            rect.x = 0x29;
            rect.y = 0x41;
        } else if (index == 3) {
            rect.x = 0x3D;
            rect.y = 0x41;
        } else if (index == 4) {
            rect.x = 1;
            rect.y = 0x61;
        } else if (index == 5) {
            rect.x = 0x15;
            rect.y = 0x61;
        } else if (index == 6) {
            rect.x = 0x29;
            rect.y = 0x61;
        } else if (index == 7) {
            rect.x = 0x3D;
            rect.y = 0x61;
        }
    } else if (kind == 0x83) {
        if (index < 2) {
            rect.x = (index * 0x18) + 0x51;
            rect.y = 0x51;
        } else {
            rect.x = ((index - 2) * 0x18) + 0x51;
            rect.y = 0x51;
        }
        rect.w = 0x17;
        rect.h = 0x16;
    } else if (kind == 0x50) {
        rect.x = 1;
        rect.y = (index * 0xA) + 1;
        rect.w = 8;
        rect.h = 8;
    } else if (kind == 0xA) {
        if (index < 5) {
            rect.x = (index * 0x18) + 1;
            rect.y = 1;
        } else {
            rect.x = ((index - 5) * 0x18) + 1;
            rect.y = 0x21;
        }
        rect.w = 0x17;
        rect.h = 0x1F;
    } else if (kind == 0x1E) {
        if (index < 4) {
            rect.x = index * 0x10;
            rect.y = 0;
        } else if (index < 8) {
            rect.x = (index - 4) * 0x10;
            rect.y = 0x10;
        } else if (index < 0xC) {
            rect.x = (index - 8) * 0x10;
            rect.y = 0x20;
        } else if (index < 0x10) {
            rect.x = (index - 0xC) * 0x10;
            rect.y = 0x30;
        }
        rect.w = 0x10;
        rect.h = 0x10;
    }

    *(Rect_00106080 *)dst = rect;
}

/* Takes a free object slot (of `count`) from an effect's work area and clears it; returns it, or 0. (original: SHOKI_OBJ) */
s32 INIT_OBJ(s32 work, s32 arg1, s32 count, s32 noReuse) {
    s32 i;
    s32 offset;
    u8 *slot;

    for (i = 0; i < count; i++) {
        if ((noReuse == 0) && (*(s16 *)((u8 *)work + i * 0xC0 + 0xD04) == 0)) {
            offset = i * 0xC0;
            slot = (u8 *)work + offset + 0xC60;
            func_00195108(slot, 0xC0);
            *(s16 *)(offset + (s32)work + 0xD04) = i + 1;
            return (s32)slot;
        }
    }
    return 0;
}

/* Stores a float vector as integers into the first or (`second`) the second half of `out`. */
#ifdef DOTR_DREAMCAST
void PV_IN_(void *packet, const void *vector, s32 second) {
    u8 *dst = (u8 *)packet + (second ? 8 : 0);
    const u8 *src = vector;
    /* Callers supply packet records and embedded XYZW fields, not
     * necessarily C arrays. Preserve the retail load/convert/store order. */
    for (unsigned i = 0; i < 4; ++i) {
        f32 component;
        s16 packed;
        __builtin_memcpy(&component, src + 4*i, sizeof(component));
        packed = (s16)func_001A22C0(component);
        __builtin_memcpy(dst + 2*i, &packed, sizeof(packed));
    }
}
#else
void PV_IN_(s16 *out, f32 *vec, s32 second) {
    if (second == 0) {
        out[0] = func_001A22C0(vec[0]);
        out[1] = func_001A22C0(vec[1]);
        out[2] = func_001A22C0(vec[2]);
        out[3] = func_001A22C0(vec[3]);
    } else {
        out[4] = func_001A22C0(vec[0]);
        out[5] = func_001A22C0(vec[1]);
        out[6] = func_001A22C0(vec[2]);
        out[7] = func_001A22C0(vec[3]);
    }
}
#endif

/* dst += src (3 floats). */
void POS_POS(void *dstVec, void *srcVec) {
    f32 *dst = dstVec;
    f32 *src = srcVec;

    dst[0] += src[0];
    dst[1] += src[1];
    dst[2] += src[2];
}

/* Fades an object's two alphas down by `step`; 1 once below `limit`. */
s32 OBJECT_RGB_A_OFF(void *obj, s32 step, s32 limit) {
    ((u8 *)obj)[0xAF] = (u8)(((u8 *)obj)[0xAF] - step);
    ((u8 *)obj)[0xB3] = (u8)(((u8 *)obj)[0xB3] - step);
    return (((u8 *)obj)[0xAF] < (limit & 0xFF)) ? 1 : 0;
}

/* Fades an object's two alphas up by `step`; 1 once above `limit`. */
s32 OBJECT_RGB_A_ON(void *obj, s32 step, s32 limit) {
    *((u8 *)obj + 0xAF) = (u8)(*((u8 *)obj + 0xAF) + step);
    *((u8 *)obj + 0xB3) = (u8)(*((u8 *)obj + 0xB3) + step);
    return *((u8 *)obj + 0xAF) > (limit & 0xFF) ? 1 : 0;
}

/* Brightens (`darken` 0) or darkens an RGB colour by `step`. */
s32 OBJECT_RGB_INOFF(u8 *rgb, s32 step, s32 arg2, s32 darken) {
    if (darken == 0) {
        rgb[0] += step;
        rgb[1] += step;
        rgb[2] += step;
    } else {
        rgb[0] -= step;
        rgb[1] -= step;
        rgb[2] -= step;
    }
    return 0;
}

typedef struct Data_00106C50 {
    u8 padding[3];
    u8 value;
} Data_00106C50;

/* Fades an object's alpha up (`down` 0) or down by `step` towards `limit`; 1 once there. */
s32 OBJECT_RGBA_INOFF(void *obj, s32 step, s32 limit, s32 down) {
    Data_00106C50 *data = obj;
    u8 alpha;
    u8 alpha2;

    if (down == 0) {
        alpha = data->value;
        if ((s32) alpha < (limit & 0xFF)) {
            data->value = alpha + step;
        } else {
            return 1;
        }
    } else {
        alpha2 = data->value;
        if ((limit & 0xFF) < (s32) alpha2) {
            data->value = alpha2 - step;
        } else {
            return 1;
        }
    }
    return 0;
}

/* Clears `size` bytes at `address` and returns it. */
s32 OBJ_ADDRESS_IN(s32 address, s32 size) {
    func_00195108((void *)(address), (s16)size);
    return address;
}

/* Sets the x and z of a point on a circle of radius `radius` at `degrees` (from `sinTable`). */
s32 XC_ZS_IN(void *out, s32 degrees, s32 radius, s32 sinTable) {
    ((f32 *)out)[0] = (f32)radius * SIN_COS_INRAD(sinTable, degrees, 1);
    ((f32 *)out)[2] = (f32)radius * SIN_COS_INRAD(sinTable, degrees, 0);
    return 0;
}

/* Adds `step` to an angle in degrees, kept within -359..359. */
s32 RAD_IN_360_(s32 step, s16 *angle) {
    *angle += step;
    if (*angle >= 360 || *angle < -359) {
        *angle %= 360;
    }
    return 0;
}

/* Sets a 3-float vector to (x, y, z). */
void OBJ_SCL2(void *out, f32 x, f32 y, f32 z) {
    ((f32 *)out)[0] = x;
    ((f32 *)out)[1] = y;
    ((f32 *)out)[2] = z;
}

/* Converts a rotation in degrees (x, y, z) into the game's angle units into `out`. */
void OBJ_ROT(f32 x, f32 y, f32 z, s32 *out) {
    extern s32 func_001A22C0(f32);

    out[0] = func_001A22C0(x);
    out[1] = func_001A22C0(y);
    out[2] = func_001A22C0(z);
}

/* Converts a float vector into integers. */
void OBJ_I_V_IN(s32 *dst, f32 *src) {
    extern s32 func_001A22C0(f32);

    dst[0] = func_001A22C0(src[0]);
    dst[1] = func_001A22C0(src[1]);
    dst[2] = func_001A22C0(src[2]);
}

/* dst *= src (3 floats, one by one). (original: OBJ_VE_SCL_KAKE) */
void OBJ_VE_SCL_MUL(void *dstVec, void *srcVec) {
    f32 *dst = dstVec;
    f32 *src = srcVec;

    dst[0] *= src[0];
    dst[1] *= src[1];
    dst[2] *= src[2];
}

/* Multiplies four vectors by `srcVec`, one by one. (original: OBJ_VE_SCL_KAKE_4) */
void OBJ_VE_SCL_MUL_4(void *dstVecs, void *srcVec) {
    f32 *matrix = (f32 *)dstVecs;
    f32 *scale = (f32 *)srcVec;

    matrix[0] *= scale[0];
    matrix[1] *= scale[1];
    matrix[2] *= scale[2];
    matrix[4] *= scale[0];
    matrix[5] *= scale[1];
    matrix[6] *= scale[2];
    matrix[8] *= scale[0];
    matrix[9] *= scale[1];
    matrix[10] *= scale[2];
    matrix[12] *= scale[0];
    matrix[13] *= scale[1];
    matrix[14] *= scale[2];
}

/* Adds `src` to four vectors. */
void POS_POS_4(f32 *dst, f32 *src) {
    dst[0] += src[0];
    dst[1] += src[1];
    dst[2] += src[2];
    dst[4] += src[0];
    dst[5] += src[1];
    dst[6] += src[2];
    dst[8] += src[0];
    dst[9] += src[1];
    dst[10] += src[2];
    dst[12] += src[0];
    dst[13] += src[1];
    dst[14] += src[2];
}

/* Adds `amount` to axis `axis` (0 x, 1 y, 2 z) of four vectors. */
s32 XYZ_POS_4(void *vecs, s64 axis, f32 amount) {
    f32 (*matrix)[4] = (f32 (*)[4])vecs;

    if (axis == 0) {
        matrix[0][0] += amount;
        matrix[1][0] += amount;
        matrix[2][0] += amount;
        matrix[3][0] += amount;
    } else if ((s16)axis == 1) {
        matrix[0][1] += amount;
        matrix[1][1] += amount;
        matrix[2][1] += amount;
        matrix[3][1] += amount;
    } else {
        matrix[0][2] += amount;
        matrix[1][2] += amount;
        matrix[2][2] += amount;
        matrix[3][2] += amount;
    }
    return 0;
}

/* Copies a vector a -> b, or b -> a when `reverse`. */
s32 POINT_IN_VECTOR_(void *a, void *b, s32 reverse) {
    if (reverse == 0) {
        ((f32 *)a)[0] = ((f32 *)b)[0];
        ((f32 *)a)[1] = ((f32 *)b)[1];
        ((f32 *)a)[2] = ((f32 *)b)[2];
    } else {
        ((f32 *)b)[0] = ((f32 *)a)[0];
        ((f32 *)b)[1] = ((f32 *)a)[1];
        ((f32 *)b)[2] = ((f32 *)a)[2];
    }
    return 0;
}

/* Shrinks a scale value by one step. */
static inline void reduce_00107180(f32 *value) {
    *value -= 0.18f;
    if (*value < 0.0f) {
        *value = 0.0f;
    }
}

/* Shrinks unit `id`'s model by one step (when `on`). */
s32 MODEL_OFF(s32 id, s32 arg1, s32 arg2, s32 on) {
    f32 values[3];

    if ((SzEffect_IsModelStandby2(id) != 0) && (on != 0)) {
        SzEffect_GetModelScale2(id, values);
        reduce_00107180(values);
        reduce_00107180(&values[1]);
        reduce_00107180(&values[2]);
        SzEffect_SetModelScale2(id, values);
    }
    return 0;
}

/* Fades unit `id`'s card out by one step; 1 once it is gone. */
s32 CARD_OFF(s32 id) {
    u8 data[4];
    u8 alpha;

    if (SzEffect_IsCardStandby2(id) != 0) {
        SzEffect_GetCardRgba2(id, data);
        alpha = data[3];
        if (alpha > 0x14) {
            data[3] = alpha - 0x13;
        } else {
            data[3] = 0;
        }
        SzEffect_SetCardRgba2(id, (s32) data);
        if (data[3] == 0) {
            return 1;
        }
    }
    return 0;
}

/* Gives unit `id`'s model its full size again (when `on`). */
s32 MODEL_ON(s32 id, s32 arg1, s32 on) {
    f32 scale[3];

    if ((SzEffect_IsModelStandby2(id) != 0) && (on != 0)) {
        scale[0] = 1.0f;
        scale[1] = 1.0f;
        scale[2] = 1.0f;
        SzEffect_SetModelScale2(id, scale);
    }
    return 0;
}

/* Grows a scale value by `amount`, up to 1. */
static inline void add_clamped_00107370(f32 *value, f32 amount) {
    *value += amount;
    if (!(*value <= 1.0f)) {
        *value = 1.0f;
    }
}

/* Grows unit `id`'s model by `step`, up to full size. */
s32 MODEL_SCL_ON_1(s32 id, f32 step) {
    f32 color[3];

    if (SzEffect_IsModelStandby2(id) != 0) {
        SzEffect_GetModelScale2(id, color);
        add_clamped_00107370(&color[0], step);
        add_clamped_00107370(&color[1], step);
        add_clamped_00107370(&color[2], step);
        SzEffect_SetModelScale2(id, color);
    }
    return 0;
}

/* Shrinks a scale value by `amount`. */
static inline void subtract_00107450(f32 *value, f32 amount) {
    *value -= amount;
    if (*value < 0.0f) {
        *value = 0.0f;
    }
}

/* Shrinks unit `id`'s model by `step`. */
s32 MODEL_SCL_OFF_1(s32 id, f32 step) {
    f32 values[3];

    if (SzEffect_IsModelStandby2(id) != 0) {
        SzEffect_GetModelScale2(id, values);
        subtract_00107450(&values[0], step);
        subtract_00107450(&values[1], step);
        subtract_00107450(&values[2], step);
        SzEffect_SetModelScale2(id, values);
    }
    return 0;
}

/* Grows a scale value by `amount`, up to its limit. */
static inline void add_limited_00107510(f32 *value, f32 amount) {
    *value += amount;
#ifdef DOTR_DREAMCAST
    /* 0.1f is the first binary32 value above the binary64 threshold. */
    if (*value >= 0.1f) {
#else
    if (*value > 0.1) {
#endif
        *value = 0.1f;
    }
}

/* Grows unit `id`'s card by `step`. */
s32 CARD_SCL_ON_1(s32 id, f32 step) {
    f32 values[3];

    if (SzEffect_IsCardStandby2(id) != 0) {
        SzEffect_SetCardScale2(id, (s32)values);
        add_limited_00107510(&values[0], step);
        add_limited_00107510(&values[1], step);
        add_limited_00107510(&values[2], step);
        SzEffect_SetCardScale2(id, (s32)values);
    }
    return 0;
}

/* Fades unit `id`'s card in by `step`; 1 once it is fully shown. */
s32 CARD_ON(s32 id, s32 step) {
    u8 color[4];

    if (SzEffect_IsCardStandby2(id) != 0) {
        SzEffect_GetCardRgba2(id, color);
        color[3] += step;
        if (color[3] >= 0x80) {
            color[3] = 0x80;
        }
        SzEffect_SetCardRgba2(id, (s32) color);
        if (color[3] >= 0x80) {
            return 1;
        }
    }
    return 0;
}

/* Sets an RGB colour. */
s32 OBJ_RGB_IN(void *rgb, s8 r, s8 g, s8 b) {
    ((s8 *)rgb)[0] = r;
    ((s8 *)rgb)[1] = g;
    ((s8 *)rgb)[2] = b;
    return 0;
}

/* Copies an RGBA colour. */
s32 OBJ_GsRGB_RGB_IN(u8 *dstRgba, u8 *srcRgba) {
    dstRgba[0] = srcRgba[0];
    dstRgba[1] = srcRgba[1];
    dstRgba[2] = srcRgba[2];
    dstRgba[3] = srcRgba[3];
    return 0;
}

typedef struct {
    f32 x;
    f32 y;
} FloatPair_00107740;

typedef union {
    struct {
        u8 bytes[4];
        f32 value;
    } packed;
    FloatPair_00107740 pair;
} PackedPair_00107740;

/* Copies an RGBA colour into a GS colour word. */
void OBJ_GsRGB_RGB_IN2(void *dstColor, void *srcColor) {
    PackedPair_00107740 temp;
    u8 *src = srcColor;

    temp.packed.bytes[0] = src[0];
    temp.packed.bytes[1] = src[1];
    temp.packed.bytes[2] = src[2];
    temp.packed.bytes[3] = src[3];
    temp.packed.value = 1.0f;
    *(FloatPair_00107740 *)dstColor = temp.pair;
}

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
} Rgbaq_00107790;

typedef struct {
    Rgbaq_00107790 rgbaq;
    u64 st;
    u64 xyz;
} Vertex_00107790;

typedef struct {
    u8 tag[0x10];
    Vertex_00107790 v[4];
} Packet_00107790;

/* An RGBAQ word for a colour. */
static inline Rgbaq_00107790 rgbaq_00107790(u8 *color) {
    Rgbaq_00107790 c;

    c.r = color[0];
    c.g = color[1];
    c.b = color[2];
    c.a = color[3];
    c.q = 1.0f;
    return c;
}

/* Sets the colour of a textured quad's corners: all (`which` 0), the top two (1) or the bottom two (2). */
#ifdef DOTR_DREAMCAST
/* Overlay packet views need not have the alignment of a native u64.
 * The two GS layouts share a 16-byte header but not a vertex stride. */
static s32 set_quad_rgba(void *prim, const void *color, s32 which, unsigned stride) {
    if ((unsigned)which <= 2) {
        const f32 q=1.0f;
        for (unsigned i=which==2 ? 2u : 0u; i<(which==1 ? 2u : 4u); ++i) {
            u8 *dst=(u8 *)prim+16+i*stride;
            u8 rgbaq[8];
            __builtin_memcpy(rgbaq, color, 4);
            __builtin_memcpy(rgbaq+4, &q, 4);
            __builtin_memcpy(dst, rgbaq, 8);
        }
    }
    return 0;
}
s32 GT4_IN_RGBA(void *prim, const void *rgba, s32 which) {
    _Static_assert(__builtin_offsetof(Packet_00107790,v)==16 && sizeof(Vertex_00107790)==24, "GT4 layout");
    return set_quad_rgba(prim,rgba,which,sizeof(Vertex_00107790));
}
#else
s32 GT4_IN_RGBA(void *prim, u8 *color, s32 which) {
    Packet_00107790 *packet = prim;

    if (which == 0) {
        packet->v[0].rgbaq = rgbaq_00107790(color);
        packet->v[1].rgbaq = rgbaq_00107790(color);
        packet->v[2].rgbaq = rgbaq_00107790(color);
        packet->v[3].rgbaq = rgbaq_00107790(color);
    } else if (which == 1) {
        packet->v[0].rgbaq = rgbaq_00107790(color);
        packet->v[1].rgbaq = rgbaq_00107790(color);
    } else if (which == 2) {
        packet->v[2].rgbaq = rgbaq_00107790(color);
        packet->v[3].rgbaq = rgbaq_00107790(color);
    }
    return 0;
}
#endif

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
} Rgbaq_00107990;

typedef struct {
    Rgbaq_00107990 rgbaq;
    u64 xyz;
} Vertex_00107990;

typedef struct {
    u8 tag[0x10];
    Vertex_00107990 v[4];
} Packet_00107990;

/* An RGBAQ word for a colour. */
static inline Rgbaq_00107990 rgbaq_00107990(u8 *color) {
    Rgbaq_00107990 c;

    c.r = color[0];
    c.g = color[1];
    c.b = color[2];
    c.a = color[3];
    c.q = 1.0f;
    return c;
}

/* Sets the colour of a flat quad's corners: all (`which` 0), the top two (1) or the bottom two (2). */
#ifdef DOTR_DREAMCAST
s32 G4_IN_RGBA(void *prim, const void *rgba, s32 which) {
    _Static_assert(__builtin_offsetof(Packet_00107990,v)==16 && sizeof(Vertex_00107990)==16, "G4 layout");
    return set_quad_rgba(prim,rgba,which,sizeof(Vertex_00107990));
}
#else
s32 G4_IN_RGBA(void *prim, u8 *color, s32 which) {
    Packet_00107990 *packet = prim;

    if (which == 0) {
        packet->v[0].rgbaq = rgbaq_00107990(color);
        packet->v[1].rgbaq = rgbaq_00107990(color);
        packet->v[2].rgbaq = rgbaq_00107990(color);
        packet->v[3].rgbaq = rgbaq_00107990(color);
    } else if (which == 1) {
        packet->v[0].rgbaq = rgbaq_00107990(color);
        packet->v[1].rgbaq = rgbaq_00107990(color);
    } else if (which == 2) {
        packet->v[2].rgbaq = rgbaq_00107990(color);
        packet->v[3].rgbaq = rgbaq_00107990(color);
    }
    return 0;
}
#endif

/* The x and z distances from a card (its position plus offset) to a point. */
void CARD_X_Z_IN_(f32 *outX, f32 *outZ, void *card, void *point) {
    f32 dx;
    f32 dz;

    *outX = ((f32 *)point)[0] - (((f32 *)card)[0] + ((f32 *)card)[4]);
    *outZ = ((f32 *)point)[2] - (((f32 *)card)[2] + ((f32 *)card)[6]);
    dx = *outX;
    *outX = func_001A6C60(dx * dx);
    dz = *outZ;
    *outZ = func_001A6C60(dz * dz);
}

/* Fills a sine table for 0..90 degrees. */
#ifdef DOTR_DREAMCAST
#if defined(__sh__)
/* Exact binary32 results of the original degree loop in round-to-nearest. */
static const f32 effect_sine_by_degree[91] = {
    0.0f, 0x1.1df0b2p-6f, 0x1.1de58cp-5f, 0x1.acbc76p-5f, 0x1.1db8f6p-4f,
    0x1.64fd6cp-4f, 0x1.ac260ap-4f, 0x1.f32d46p-4f, 0x1.1d06cap-3f, 0x1.4060b8p-3f,
    0x1.63a1aap-3f, 0x1.86c6e0p-3f, 0x1.a9cd9cp-3f, 0x1.ccb324p-3f, 0x1.ef74c2p-3f,
    0x1.0907dcp-2f, 0x1.1a40aep-2f, 0x1.2b637ep-2f, 0x1.3c6ef4p-2f, 0x1.4d61bcp-2f,
    0x1.5e3a88p-2f, 0x1.6ef802p-2f, 0x1.7f98e0p-2f, 0x1.901bd2p-2f, 0x1.a07f92p-2f,
    0x1.b0c2d8p-2f, 0x1.c0e460p-2f, 0x1.d0e2e4p-2f, 0x1.e0bd2ap-2f, 0x1.f071eep-2f,
    0x1.000000p-1f, 0x1.07b314p-1f, 0x1.0f5194p-1f, 0x1.16daeep-1f, 0x1.1e4e8ap-1f,
    0x1.25abd2p-1f, 0x1.2cf230p-1f, 0x1.34211ap-1f, 0x1.3b37fcp-1f, 0x1.423648p-1f,
    0x1.491b76p-1f, 0x1.4fe6f8p-1f, 0x1.56984ap-1f, 0x1.5d2ee2p-1f, 0x1.63aa44p-1f,
    0x1.6a09e8p-1f, 0x1.704d4ep-1f, 0x1.7673fep-1f, 0x1.7c7d7cp-1f, 0x1.82694cp-1f,
    0x1.8836fcp-1f, 0x1.8de614p-1f, 0x1.937626p-1f, 0x1.98e6c2p-1f, 0x1.9e377ap-1f,
    0x1.a367e6p-1f, 0x1.a8779ep-1f, 0x1.ad663ap-1f, 0x1.b2335cp-1f, 0x1.b6dea2p-1f,
    0x1.bb67b0p-1f, 0x1.bfce28p-1f, 0x1.c411b6p-1f, 0x1.c83202p-1f, 0x1.cc2ebcp-1f,
    0x1.d00794p-1f, 0x1.d3bc3cp-1f, 0x1.d74c6ap-1f, 0x1.dab7d8p-1f, 0x1.ddfe40p-1f,
    0x1.e11f66p-1f, 0x1.e41b02p-1f, 0x1.e6f0e2p-1f, 0x1.e9a0c8p-1f, 0x1.ec2a80p-1f,
    0x1.ee8dd6p-1f, 0x1.f0ca9ap-1f, 0x1.f2e0a2p-1f, 0x1.f4cfc4p-1f, 0x1.f697d6p-1f,
    0x1.f838bap-1f, 0x1.f9b24ap-1f, 0x1.fb046ap-1f, 0x1.fc2f02p-1f, 0x1.fd31fap-1f,
    0x1.fe0d3cp-1f, 0x1.fec0b8p-1f, 0x1.ff4c5ep-1f, 0x1.ffb028p-1f, 0x1.ffec0ap-1f,
    0x1.000000p+0f,
};
#endif

void dotr_init_sine_storage(void *storage) {
#if defined(__sh__)
    /* KOS starts in round-to-nearest. Keep the arithmetic path when the
       caller selects a different rounding mode or enables FP exceptions. */
    const unsigned rounding_and_enables = 0x00000f83u;
    if (!(__builtin_sh_get_fpscr() & rounding_and_enables)) {
        __builtin_memcpy(storage, effect_sine_by_degree, sizeof(effect_sine_by_degree));
        return;
    }
#endif
    u8 *dst = storage;
    for (s16 i = 0; i < 91; ++i) {
        f32 value = func_001A6A88((3.1415927f * (f32)i) / 180.0f);
        __builtin_memcpy(dst + i * sizeof(value), &value, sizeof(value));
    }
}
void SIN_IN_PSYS(f32 *table) {
    dotr_init_sine_storage(table);
}
#else
void SIN_IN_PSYS(f32 *table) {
    s16 i;
    f32 *dst;

    dst = table;
    for (i = 0; i < 91; i++) {
        *dst = func_001A6A88((3.1415927f * (f32)i) / 180.0f);
        dst++;
    }
}
#endif

/* Fills `count` sine and cosine entries, `step` degrees apart (and one step ahead), for a particle system. */
void SIN_IN_PSYS2(void *table, s32 step, s32 count) {
    s16 i;
    s32 angle;
    f32 *p;
    f32 radians;

    p = table;
    i = 0;
    angle = 0;
    while (i < count) {
        radians = (3.1415927f * (f32)angle) / 180.0f;
        p[0] = func_001A6A88(radians);
        p[20] = func_001A6898(radians);
        radians = (3.1415927f * (f32)(step + angle)) / 180.0f;
        p[40] = func_001A6A88(radians);
        p[60] = func_001A6898(radians);
        angle += step;
        p++;
        i++;
    }
}

/* Moves two x/z pairs of `dst` by (src - base). */
s32 V0IN_V1_V2_XZ(void *dstVec, void *srcVec, void *baseIn) {
    f32 *dst = dstVec;
    f32 *src = srcVec;
    f32 *base = baseIn;

    dst[0] += src[0] - base[0];
    dst[2] += src[2] - base[2];
    dst[4] += src[0] - base[0];
    dst[6] += src[2] - base[2];
    return 0;
}

typedef struct Fields_00107E40 {
    u8 padding[0xA0];
    f32 value;
    u8 padding_a4[4];
    s16 first;
    s16 second;
} Fields_00107E40;

/* Stores two angles and a height. */
s32 OBJ_RR2H_IN(f32 angle0, f32 angle1, f32 height, void *out) {
    Fields_00107E40 *fields = out;

    fields->first = func_001A22C0(angle0);
    fields->second = func_001A22C0(angle1);
    fields->value = height;
    return 0;
}

/* Stores two angles and a height in a particle system. */
s32 PSYS_RR2H_IN(void *psys, f32 angle0, f32 angle1, f32 height) {
    *(f32 *)((u8 *)psys + 0x449C) = angle0;
    *(f32 *)((u8 *)psys + 0x44A0) = angle1;
    *(f32 *)((u8 *)psys + 0x44A4) = height;
    return 0;
}

/* Sets a colour from the built-in colour table, entry `index` of `kind`. */
s32 OBJ_GsRGB_RGB_IN_DATA(u8 *out, s32 kind, s16 index) {
    if (index == 0) {
        out[0] = 0xFF;
        out[1] = 0xFF;
        out[2] = 0xFF;
    } else if (index == 1) {
        out[0] = 0xFF;
        out[1] = 0;
        out[2] = 0;
    } else if (index == 2) {
        out[0] = 0;
        out[1] = 0xFF;
        out[2] = 0;
    } else if (index == 3) {
        out[0] = 0;
        out[1] = 0;
        out[2] = 0xFF;
    } else if (index == 4) {
        out[0] = 0xFF;
        out[1] = 0xFF;
        out[2] = 0;
    } else if (index == 5) {
        out[0] = 0xFF;
        out[1] = 0;
        out[2] = 0xFF;
    } else if (index == 6) {
        out[0] = 0;
        out[1] = 0xFF;
        out[2] = 0xFF;
    } else if (index == 7) {
        out[0] = 0xFF;
        out[1] = 0x80;
        out[2] = 0xFF;
    } else if (index == 8) {
        out[0] = 0x80;
        out[1] = 0;
        out[2] = 0xFF;
    } else if (index == 9) {
        out[0] = 0xFF;
        out[1] = 0x80;
        out[2] = 0;
    } else {
        out[0] = 0xFF;
        out[1] = 0xFF;
        out[2] = 0xFF;
    }
    return 0;
}

/* The sine (`cosine` 0) or cosine of `degrees` from a 0..90 degree sine table. */
#ifdef DOTR_DREAMCAST
static f32 dotr_read_sine(s32 base, int index) {
    f32 value;
    __builtin_memcpy(&value, (const u8 *)base + index * sizeof(value), sizeof(value));
    return value;
}
#define DOTR_LOOKUP_SINE(i) dotr_read_sine(tableIn, (i))
#else
#define DOTR_LOOKUP_SINE(i) (*(table += (i)))
#endif
f32 SIN_COS_INRAD(s32 tableIn, s32 degrees, s32 cosine) {
    f32 result;
#ifndef DOTR_DREAMCAST
    f32 *table = (f32 *)tableIn;
#endif

    if (cosine == 0) {
        if ((s16)degrees >= 360) {
            degrees = (s16)(degrees % 360);
        }
        if ((s16)degrees <= -360) {
            degrees = (s16)(degrees % 360);
        }
        if ((s16)degrees < 0) {
            degrees = (s16)(degrees + 360);
        }

        if ((s16)degrees < 90) {
            result = DOTR_LOOKUP_SINE((s16)degrees);
        } else if ((s16)degrees < 180) {
            result = DOTR_LOOKUP_SINE(90 - (s16)(degrees - 90));
        } else if ((s16)degrees < 270) {
            result = DOTR_LOOKUP_SINE((s16)(degrees - 180));
            result *= -1.0f;
        } else {
            result = DOTR_LOOKUP_SINE(90 - (s16)(degrees - 270));
            result *= -1.0f;
        }
    } else {
        if ((s16)degrees >= 360) {
            degrees = (s16)(degrees % 360);
        }
        if ((s16)degrees <= -360) {
            degrees = (s16)(degrees % 360);
        }
        if ((s16)degrees < 0) {
            degrees = (s16)(degrees + 360);
        }

        if ((s16)degrees < 90) {
            result = DOTR_LOOKUP_SINE(90 - (s16)degrees);
        } else if ((s16)degrees < 180) {
            result = DOTR_LOOKUP_SINE((s16)(degrees - 90));
            result *= -1.0f;
        } else if ((s16)degrees < 270) {
            result = DOTR_LOOKUP_SINE(90 - (s16)(degrees - 180));
            result *= -1.0f;
        } else {
            result = DOTR_LOOKUP_SINE((s16)(degrees - 270));
        }
    }

    return result;
}

#undef DOTR_LOOKUP_SINE

/* The angle in degrees (0..359) of the direction (x, y). */
s32 tanD_360_(s64 x, s64 y) {
    s64 ax;
    s64 ay;

    if (x == 0 && y == 0) {
        return 0;
    }
    ax = func_00195070(x);
    ay = func_00195070(y);
    if (ax + ay == 0) {
        return 0;
    }
    if (y >= 0) {
        if (x > 0) {
            if (ax == ay) {
                return 45;
            } else if (ay < ax) {
                return func_001A0660(ay * 45, ax);
            } else {
                return 90 - func_001A0660(ax * 45, ay);
            }
        } else {
            if (ax == ay) {
                return 135;
            } else if (ay < ax) {
                return 180 - func_001A0660(ay * 45, ax);
            } else {
                return func_001A0660(ax * 45, ay) + 90;
            }
        }
    } else {
        if (x > 0) {
            if (ax == ay) {
                return 315;
            } else if (ay < ax) {
                return 360 - func_001A0660(ay * 45, ax);
            } else {
                return func_001A0660(ax * 45, ay) + 270;
            }
        } else {
            if (ax == ay) {
                return 225;
            } else if (ay < ax) {
                return func_001A0660(ay * 45, ax) + 180;
            } else {
                return 270 - func_001A0660(ax * 45, ay);
            }
        }
    }
}

typedef struct UV_00108500 {
    u64 u : 14;
    u64 : 2;
    u64 v : 14;
    u64 : 34;
} UV_00108500;

typedef struct Rect_00108500 {
    s16 x;
    s16 y;
    s16 width;
    s16 height;
} Rect_00108500;

/* A texture coordinate at the edge of a panel. */
static inline s32 edge_uv_00108500(s32 extent, s32 origin) {
    return (origin + extent) << 4;
}

/* Sets a panel's texture coordinates for frame `frame`. */
void POLPAN_UVIN_(void *prim, void *rectIn, s32 frame) {
    Rect_00108500 *rect = rectIn;

    if (frame == 0) {
        ((UV_00108500 *)((u8 *)prim + 0x18))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x18))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x30))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x30))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x48))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x48))->v = edge_uv_00108500(rect->height, rect->y);
        ((UV_00108500 *)((u8 *)prim + 0x60))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x60))->v = edge_uv_00108500(rect->height, rect->y);
    } else if (frame == 1) {
        ((UV_00108500 *)((u8 *)prim + 0x18))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x18))->v = edge_uv_00108500(rect->height, rect->y);
        ((UV_00108500 *)((u8 *)prim + 0x30))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x30))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x48))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x48))->v = edge_uv_00108500(rect->height, rect->y);
        ((UV_00108500 *)((u8 *)prim + 0x60))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x60))->v = (rect->y << 4);
    } else if (frame == 10) {
        ((UV_00108500 *)((u8 *)prim + 0x48))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x48))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x18))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x18))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x60))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x60))->v = edge_uv_00108500(rect->height, rect->y);
        ((UV_00108500 *)((u8 *)prim + 0x30))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x30))->v = edge_uv_00108500(rect->height, rect->y);
    } else {
        ((UV_00108500 *)((u8 *)prim + 0x30))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x30))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x18))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x18))->v = (rect->y << 4);
        ((UV_00108500 *)((u8 *)prim + 0x60))->u = (rect->x << 4);
        ((UV_00108500 *)((u8 *)prim + 0x60))->v = edge_uv_00108500(rect->height, rect->y);
        ((UV_00108500 *)((u8 *)prim + 0x48))->u = edge_uv_00108500(rect->width, rect->x);
        ((UV_00108500 *)((u8 *)prim + 0x48))->v = edge_uv_00108500(rect->height, rect->y);
    }
}

struct DotrPaintVector {
    float x, y, z, w;
};
union DotrMatrixAngles {
    struct DotrPaintVector f;
    int i[4];
};
#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

typedef struct {
    f32 sine, cosine;
} DotrPaintRotation;

static DotrPaintRotation dotr_paint_rotation(s32 table, s16 angle) {
    s32 degrees = angle;
    if (degrees < 0 || degrees >= 360) {
        degrees %= 360;
        if (degrees < 0)
            degrees += 360;
    }

    if (degrees < 90)
        return (DotrPaintRotation){dotr_read_sine(table, degrees), dotr_read_sine(table, 90 - degrees)};
    if (degrees < 180)
        return (DotrPaintRotation){dotr_read_sine(table, 180 - degrees), -dotr_read_sine(table, degrees - 90)};
    if (degrees < 270)
        return (DotrPaintRotation){-dotr_read_sine(table, degrees - 180), -dotr_read_sine(table, 270 - degrees)};
    return (DotrPaintRotation){-dotr_read_sine(table, 360 - degrees), dotr_read_sine(table, degrees - 270)};
}

/* The angle is a signed EE halfword. Access only the selected word. */
static inline s16 dotr_paint_angle(const void *angles, s32 axis) {
    s32 angle;
    const s32 lane = axis == 2 ? 2 : 1 - axis;
    __builtin_memcpy(&angle, (const u8 *)angles + lane * sizeof(angle), sizeof(angle));
    return (s16)angle;
}

/* Only XYZ is defined by the rotation. Leave the caller's fourth lane alone. */
static void dotr_paint_rotate_row(struct DotrPaintVector *row, s32 axis, DotrPaintRotation rotation) {
    const f32 c = rotation.cosine, s = rotation.sine;
    if (axis == 0) {
        const f32 x = row->x, z = row->z;
        row->x = x * c + z * -s;
        row->z = x * s + z * c;
    } else if (axis == 1) {
        const f32 y = row->y, z = row->z;
        row->y = y * c + z * s;
        row->z = y * -s + z * c;
    } else {
        const f32 x = row->x, y = row->y;
        row->x = x * c + y * s;
        row->y = x * -s + y * c;
    }
}

int MATRIX_XYZ_ININ33(void *row_v, void *v_v, int axis, int unit) {
    if ((u32)axis < 3u)
        dotr_paint_rotate_row(row_v, axis, dotr_paint_rotation(unit, dotr_paint_angle(v_v, axis)));
    return 0;
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
#else
extern float func_00108030_b(int unit, short angle, int cosine);
#define S_108950(a) func_00108030_b(unit, (a), 0)
#define C_108950(a) func_00108030_b(unit, (a), 1)

/* Transforms one vector by the rotation of `axis`. */
int MATRIX_XYZ_ININ33(void *row_v, void *v_v, int axis, int unit)
{
    struct DotrPaintVector * row = row_v;
    struct DotrPaintVector * v = v_v;
    union DotrMatrixAngles rot = *(union DotrMatrixAngles *)v;
    struct DotrPaintVector out;
    int a;

    if (axis == 0) {
        a = rot.i[1];
        out.x = row->x * C_108950(a) + row->z * -S_108950(a);
        out.y = row->y;
        out.z = row->x * S_108950(a) + row->z * C_108950(a);
        *row = out;
    }
    if (axis == 1) {
        out.x = row->x;
        out.y = row->y * C_108950(rot.i[0]) + row->z * S_108950(rot.i[0]);
        out.z = row->y * -S_108950(rot.i[0]) + row->z * C_108950(rot.i[0]);
        *row = out;
    }
    if (axis == 2) {
        a = rot.i[2];
        out.x = row->x * C_108950(a) + row->y * S_108950(a);
        out.y = row->x * -S_108950(a) + row->y * C_108950(a);
        out.z = row->z;
        *row = out;
    }
    return 0;
}
#undef S_108950
#undef C_108950
#endif

typedef struct Vec4_00108BE0 {
    f32 x, y, z, w;
} Vec4_00108BE0;

/* Rotates `srcVec` around axis `axis` (0 y, 1 x, 2 z) by the angle with cosine `c` and sine `s` into `outVec`. */
void RAD_XYZ_IN(void *outVec, void *srcVec, s64 axis, f32 c, f32 s) {
    Vec4_00108BE0 input;
    Vec4_00108BE0 output;

    input = *(Vec4_00108BE0 *)srcVec;
    if (axis == 0) {
        output.x = c * input.x + -s * input.z;
        output.z = s * input.x + c * input.z;
        output.y = input.y;
    }
    if ((s16)axis == 1) {
        output.x = input.x;
        output.y = s * input.y + c * input.z;
        output.z = -c * input.y + s * input.z;
    }
    if ((s16)axis == 2) {
        output.x = c * input.x + s * input.y;
        output.y = -s * input.x + c * input.y;
        output.z = input.z;
    }
    *(Vec4_00108BE0 *)outVec = output;
}

typedef struct Vec4_00108CE0 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_00108CE0;

/* Sets four corners of a w x h rectangle centred on 0. */
s32 PAINT_VECTOR_4TG_SET_IN(void *corners, f32 halfW, f32 halfH) {
    Vec4_00108CE0 *vertices = corners;
    f32 negative_x;
    f32 negative_y;

    negative_x = -halfW;
    vertices[0].x = negative_x;
    vertices[0].y = halfH;
    vertices[0].z = 0.0f;
    vertices[1].x = halfW;
    vertices[1].y = halfH;
    vertices[1].z = 0.0f;
    vertices[2].x = negative_x;
    negative_y = -halfH;
    vertices[2].y = negative_y;
    vertices[2].z = 0.0f;
    vertices[3].x = halfW;
    vertices[3].y = negative_y;
    vertices[3].z = 0.0f;
    return 0;
}

/* Sets four corners of a rectangle lying flat in x and z. */
s32 PAINT_VECTOR_4TG_SET_IN2(void *dst, f32 x, f32 z) {
    f32 (*vertices)[4] = dst;

    vertices[0][0] = -x;
    vertices[0][1] = 0.0f;
    vertices[0][2] = z;
    vertices[1][0] = x;
    vertices[1][1] = 0.0f;
    vertices[1][2] = z;
    vertices[2][0] = -x;
    vertices[2][1] = 0.0f;
    vertices[2][2] = -z;
    vertices[3][0] = x;
    vertices[3][1] = 0.0f;
    vertices[3][2] = -z;
    return 0;
}

/* Sets the four corners of board square (x, z) (`mode` picks the layout). */
s32 PAINT_VECTOR_4TG_SET_INMAP4(void *corners, s32 xIn, s32 z, s16 mode) {
    f32 x;
    f32 y;
    f32 *coords = corners;

    if (mode == 0) {
        x = (f32) -(s16) xIn;
        y = (f32) z;
        coords[0] = x;
        coords[1] = y;
        coords[2] = 0.0f;
        coords[4] = 0.0f;
        coords[5] = y;
        coords[6] = 0.0f;
        coords[8] = x;
        coords[9] = 0.0f;
        coords[10] = 0.0f;
        coords[12] = 0.0f;
        coords[13] = 0.0f;
        coords[14] = 0.0f;
    } else if (mode == 1) {
        x = (f32) xIn;
        y = (f32) z;
        coords[0] = x;
        coords[1] = y;
        coords[2] = 0.0f;
        coords[4] = 0.0f;
        coords[5] = y;
        coords[6] = 0.0f;
        coords[8] = x;
        coords[9] = 0.0f;
        coords[10] = 0.0f;
        coords[12] = 0.0f;
        coords[13] = 0.0f;
        coords[14] = 0.0f;
    } else if (mode == 2) {
        x = (f32) -(s16) xIn;
        coords[0] = x;
        y = (f32) -(s16) z;
        coords[1] = y;
        coords[2] = 0.0f;
        coords[4] = 0.0f;
        coords[5] = y;
        coords[6] = 0.0f;
        coords[8] = x;
        coords[9] = 0.0f;
        coords[10] = 0.0f;
        coords[12] = 0.0f;
        coords[13] = 0.0f;
        coords[14] = 0.0f;
    } else if (mode == 3) {
        x = (f32) xIn;
        coords[0] = x;
        y = (f32) -(s16) z;
        coords[1] = y;
        coords[2] = 0.0f;
        coords[4] = 0.0f;
        coords[5] = y;
        coords[6] = 0.0f;
        coords[8] = x;
        coords[9] = 0.0f;
        coords[10] = 0.0f;
        coords[12] = 0.0f;
        coords[13] = 0.0f;
        coords[14] = 0.0f;
    }
    return 0;
}

typedef struct {
    s32 data[16];
} Matrix_00108EF0;

/* Builds an object's matrix: world-to-screen times its scale, rotation and position. */
#ifdef DOTR_DREAMCAST
void S_I_P_IN(void *outMatrix, void *scale, void *rot, void *pos) {
#else
void S_I_P_IN(void *outMatrix, s32 scale, s32 rot, s32 pos) {
    extern void RhGeom_GetScaleRotXYZTransMatrix(void *, s32, s32, s32);
#endif
#ifndef DOTR_DC_FUSED_TRS
    Matrix_00108EF0 local;
#endif
    Matrix_00108EF0 world;

    RhView_GetWorldScreenMatrix(&world);
#ifdef DOTR_DC_FUSED_TRS
    dotr_apply_trs(outMatrix, &world, scale, rot, pos);
#else
    RhGeom_GetScaleRotXYZTransMatrix(&local, scale, rot, pos);
    RhGeom_MulMatrix(&world, &local);
    *(Matrix_00108EF0 *)outMatrix = world;
#endif
}

#include "projected_quad.inc"

#ifndef DOTR_DREAMCAST
typedef struct Color_00109050 {
    u64 low : 32;
    u64 rgb : 24;
    u64 high : 8;
} Color_00109050;

/* Projects a white line's corners and sorts it into the draw list. */
s32 PAINT_PIRM_LG2(s32 corners, void *prim, s32 count, s32 ot) {
    f32 result[4];

    if (Ex3d_RotTransPersAuto((void *)corners, (void *)SCRATCHPAD_ADDR, (void *)count, (void *)prim, result) != 0) {
        ((Color_00109050 *)((u8 *)prim + 0x18))->rgb = 0xFFFFFF;
        ((Color_00109050 *)((u8 *)prim + 0x28))->rgb = 0xFFFFFF;
        ExSortPrim(prim, ot, 0);
    }
    return 0;
}

#endif

typedef struct Vec4_00109100 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_00109100;

/* Transforms a matrix's four rows by the rotation of `axis`. */
#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("Os", "fp-contract=off")))
#endif
s32 MATRIX_XYZ_ININ_4(u8 *matrix, void *vec, s32 axis, s32 unit) {
    if ((u32)axis >= 3u)
        return 0;

    const s16 angle = dotr_paint_angle(vec, axis);
    /* A table inside the output span observes each previous row's writes. */
    const u32 row_address = (u32)matrix, table_address = (u32)unit;
    const int separate = row_address >= table_address
        ? row_address - table_address >= 91 * sizeof(f32)
        : table_address - row_address >= 4 * sizeof(struct DotrPaintVector);
    DotrPaintRotation rotation = dotr_paint_rotation(unit, angle);
    for (s32 i = 0; i < 4; ++i) {
        if (i && !separate)
            rotation = dotr_paint_rotation(unit, angle);
        dotr_paint_rotate_row((void *)(matrix + i * sizeof(struct DotrPaintVector)), axis, rotation);
    }
    return 0;
}
#else
s32 MATRIX_XYZ_ININ_4(u8 *matrix, void *vec, s32 axis, s32 unit) {
    Vec4_00109100 v = *(Vec4_00109100 *)vec;

    MATRIX_XYZ_ININ33(matrix, &v, axis, unit);
    MATRIX_XYZ_ININ33(matrix + 0x10, &v, axis, unit);
    MATRIX_XYZ_ININ33(matrix + 0x20, &v, axis, unit);
    MATRIX_XYZ_ININ33(matrix + 0x30, &v, axis, unit);
    return 0;
}

#endif

/* Sets up a two-colour line primitive from colours `c0` and `c1`. */
s32 PAINT__2G_SET_IN(void *prim, void *c0, void *c1) {
    *(s16 *)((u8 *)prim + 2) = 0x11;
    *(s16 *)prim = 4;
    *(s64 *)((u8 *)prim + 8) = 0x4141;
    *(s32 *)((u8 *)prim + 4) = 0;
    ExAssignAlpha(prim, 0x48 | ((s64)0x80 << 32));
    ((u8 *)prim)[0x10] = ((u8 *)c0)[0];
    ((u8 *)prim)[0x11] = ((u8 *)c0)[1];
    ((u8 *)prim)[0x12] = ((u8 *)c0)[2];
    ((u8 *)prim)[0x13] = ((u8 *)c0)[3];
    ((u8 *)prim)[0x20] = ((u8 *)c1)[0];
    ((u8 *)prim)[0x21] = ((u8 *)c1)[1];
    ((u8 *)prim)[0x22] = ((u8 *)c1)[2];
    ((u8 *)prim)[0x23] = ((u8 *)c1)[3];
    *(s32 *)((u8 *)prim + 0x24) = 0x3F800000;
    *(s32 *)((u8 *)prim + 0x14) = 0x3F800000;
    ((u8 *)prim)[0x1F] = 0;
    ((u8 *)prim)[0x2F] = 0;
    return 0;
}

typedef struct Packet_00109270 {
    s16 count;
    u16 flags;
    s32 reserved;
    s64 registers;
} Packet_00109270;

/* Sets up a textured quad primitive. */
s32 PAINT__GT4_SET_IN(void *prim) {
    Packet_00109270 *packet = prim;

    packet->flags = 0x34;
    packet->count = 0xC;
    packet->registers = 0x421421421421LL;
    packet->reserved = 0;
    packet->flags |= 0x800;
    ExAssignAlpha(prim, 0x8000000048LL);
    return 0;
}

/* Sets up a flat quad primitive, normal (`additive` 0) or additive blend. */
s32 PAINT__G4_SET_IN(void *prim, s32 additive) {
    *(s16 *)((u8 *)prim + 2) = 0x14;
    *(s16 *)prim = 8;
    *(s64 *)((u8 *)prim + 8) = 0x41414141;
    *(s32 *)((u8 *)prim + 4) = 0;
    if (additive == 0) {
        ExAssignAlpha(prim, 0x48 | ((s64)0x80 << 32));
    } else {
        ExAssignAlpha(prim, 0x42 | ((s64)0x80 << 32));
    }
    *(s32 *)((u8 *)prim + 0x44) = 0;
    *(s32 *)((u8 *)prim + 0x34) = 0;
    *(s32 *)((u8 *)prim + 0x24) = 0;
    *(s32 *)((u8 *)prim + 0x14) = 0;
    *(s8 *)((u8 *)prim + 0x1F) = 0;
    *(s8 *)((u8 *)prim + 0x2F) = 0;
    *(s8 *)((u8 *)prim + 0x3F) = 0;
    *(s8 *)((u8 *)prim + 0x4F) = 0;
    return 0;
}

typedef struct {
    u64 command : 32;
    u64 rgb : 24;
    u64 alpha : 8;
} Color_00109380;

typedef struct {
    Color_00109380 color;
    u64 texture;
    u64 position;
} TexturedVertex_00109380;

typedef struct {
    Color_00109380 color;
    u64 position;
} Vertex_00109380;

typedef struct {
    u8 header[0x20];
    TexturedVertex_00109380 vertices[4];
} TexturedPacket_00109380;

typedef struct {
    u8 header[0x18];
    Vertex_00109380 vertices[4];
} Packet_00109380;

/* Sets a quad's four corner colours to white (`flat` picks the untextured layout). */
s32 GT4_Xyz_ZIN(void *prim, s32 flat) {
    if (flat == 0) {
        TexturedPacket_00109380 *packet = (TexturedPacket_00109380 *)prim;

        packet->vertices[0].color.rgb =
            packet->vertices[1].color.rgb =
            packet->vertices[2].color.rgb =
            packet->vertices[3].color.rgb = 0xFFFFFF;
    } else {
        Packet_00109380 *packet = (Packet_00109380 *)prim;

        packet->vertices[0].color.rgb =
            packet->vertices[1].color.rgb =
            packet->vertices[2].color.rgb =
            packet->vertices[3].color.rgb = 0xFFFFFF;
    }
    return 0;
}

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyzf_001094F0;

typedef struct {
    u64 color;
    Xyzf_001094F0 xyzf;
} Vertex_001094F0;

typedef struct {
    u8 header[0x10];
    Vertex_001094F0 v[4];
} Packet_001094F0;

/* Sets up a box of flat quads. */
s32 G4_BOX_IN__(void *box) {
    s32 h;
    s32 w;
    Packet_001094F0 *p = box;

    w = 320;
    h = 240;
    *(s32 *)((u8 *)box + 0x44) = 0;
    *(s32 *)((u8 *)box + 0x34) = 0;
    *(s32 *)((u8 *)box + 0x24) = 0;
    *(s32 *)((u8 *)box + 0x14) = 0;
    p->v[0].xyzf.x = (0x800 - w) << 4;
    p->v[0].xyzf.y = (0x800 - h) << 4;
    p->v[0].xyzf.z = 0xFFFFFF;
    p->v[0].xyzf.fog = 0;
    p->v[1].xyzf.x = (0x800 + w) << 4;
    p->v[1].xyzf.y = (0x800 - h) << 4;
    p->v[1].xyzf.z = 0xFFFFFF;
    p->v[1].xyzf.fog = 0;
    p->v[2].xyzf.x = (0x800 - w) << 4;
    p->v[2].xyzf.y = (0x800 + h) << 4;
    p->v[2].xyzf.z = 0xFFFFFF;
    p->v[2].xyzf.fog = 0;
    p->v[3].xyzf.x = (0x800 + w) << 4;
    p->v[3].xyzf.y = (0x800 + h) << 4;
    p->v[3].xyzf.z = 0xFFFFFF;
    p->v[3].xyzf.fog = 0;
    return 0;
}

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_001095D0;

typedef struct {
    u64 color;
    u64 uv;
    Xyzf_001094F0 xyzf;
} Vertex_001095D0;

typedef struct {
    u8 header[0x10];
    Vertex_001095D0 v[4];
} Packet_001095D0;

/* Sets up a box of textured quads on the 2D map. */
s32 GT4_BOX_IN__2DMAP(void *box, void *rect, void *texture) {
    Vec4_001095D0 size;
    Vec4_001095D0 pos;
    s32 h;
    s32 w;
    u16 x0;
    u16 y0;
    u16 x1;
    u16 y1;
    Packet_001095D0 *p = box;

    size = *(Vec4_001095D0 *)rect;
    pos = *(Vec4_001095D0 *)texture;
    h = (s32)(size.y / 2.0f);
    w = (s32)(size.x / 2.0f);
    p->v[0].xyzf.x = x0 = ((0x800 - w) + (u16)(s32)pos.x) << 4;
    p->v[0].xyzf.y = y0 = ((0x800 - h) + (u16)(s32)pos.y) << 4;
    p->v[0].xyzf.z = 0xFFFFFF;
    p->v[0].xyzf.fog = 0;
    p->v[1].xyzf.x = x1 = ((0x800 + w) + (u16)(s32)pos.x) << 4;
    p->v[1].xyzf.y = y0;
    p->v[1].xyzf.z = 0xFFFFFF;
    p->v[1].xyzf.fog = 0;
    p->v[2].xyzf.x = x0;
    p->v[2].xyzf.y = y1 = ((0x800 + h) + (u16)(s32)pos.y) << 4;
    p->v[2].xyzf.z = 0xFFFFFF;
    p->v[2].xyzf.fog = 0;
    p->v[3].xyzf.x = x1;
    p->v[3].xyzf.y = y1;
    p->v[3].xyzf.z = 0xFFFFFF;
    p->v[3].xyzf.fog = 0;
    return 0;
}

/* out = a - b (3 floats). */
void R3D_RRR_XYZ(void *outVec, void *aIn, void *bIn) {
    Vec4_00109830 a;
    Vec4_00109830 b;

    a = *(Vec4_00109830 *)aIn;
    b = *(Vec4_00109830 *)bIn;
    a.x = a.x - b.x;
    ((Vec4_00109830 *)&a.y)->x = ((Vec4_00109830 *)&a.y)->x - b.y;
    ((Vec4_00109830 *)&a.z)->x = ((Vec4_00109830 *)&a.z)->x - b.z;
    *(Vec4_00109830 *)outVec = a;
}

typedef struct Vec4_001098E0 {
    f32 x, y, z, w;
} Vec4_001098E0;

/* Collision: where the point `point` + `offset` hits the line a..b, into `out`. (original: ATARI3) */
void HIT3(void *out, f32 *offset, f32 *point, f32 *a, f32 *b) {
    Vec4_001098E0 result;
    f32 zero;
    f32 dx, dy, dz;
    f32 lengthSquared;
    f32 startX, startY, startZ;
    f32 pointY;
    f32 t;

    result.x = 0.0f;
    startX = a[0] + offset[0];
    startY = a[1];
    startZ = a[2] + offset[2];
    pointY = point[1];
    dx = (b[0] + offset[0]) - startX;
    dy = b[1] - startY;
    dz = (b[2] + offset[2]) - startZ;
    lengthSquared = dx * dx + dy * dy + dz * dz;
    zero = 0.0f;
    if (lengthSquared == 0.0f) {
        *(Vec4_001098E0 *)out = result;
    } else {
        t = (dx * (zero - startX) + dy * (pointY - startY) +
             dz * (zero - startZ)) / lengthSquared;
        result.x = startX + dx * t;
        result.y = 0.0f;
        result.z = startZ + dz * t;
        *(Vec4_001098E0 *)out = result;
    }
}

typedef struct Vec4_001099E0 {
    f32 x, y, z, w;
} Vec4_001099E0;

/* The step that moves a card (position plus offset) to `target` in `frames` frames into `outVec`. */
void Card_V_IN(void *outVec, void *target, void *card, f32 frames) {
    Vec4_001099E0 delta;

    delta.x = (((f32 *)target)[0] - (((f32 *)card)[0] + ((f32 *)card)[4])) / frames;
    delta.z = (((f32 *)target)[2] - (((f32 *)card)[2] + ((f32 *)card)[6])) / frames;
    delta.y = (((f32 *)target)[1] - (((f32 *)card)[1] + ((f32 *)card)[5])) / frames;
    delta.w = 0.0f;
    *(Vec4_001099E0 *)outVec = delta;
}

/* Copies a vector. */
s32 VEC_POI_IN(void *dstVec, void *srcVec) {
    ((f32 *)dstVec)[0] = ((f32 *)srcVec)[0];
    ((f32 *)dstVec)[1] = ((f32 *)srcVec)[1];
    ((f32 *)dstVec)[2] = ((f32 *)srcVec)[2];
    return 0;
}
