#ifndef DOTR_EFFECT_IMPORTS_H
#define DOTR_EFFECT_IMPORTS_H

/* Some MW overlay declarations describe the hidden destination as an
 * eight-byte struct return. The resident C exposes that destination instead. */
#ifdef DOTR_DREAMCAST_MODULE
/* Keep a recovered native pointer as a pointer where the EE source passed
 * its register through s32. Integer IDs are intentionally not converted. */
#define DOTR_EFFECT_PTR(p) (p)
/* SzView_SetPointLight interprets 0/1 as controls, otherwise reads the
 * caller's light matrix. Preserve the argument word in all three cases. */
#define dotr_monster_light(value) SzEffect_SetPointLightForMonster((s32)(value))
#define dotr_model_filter_color(id, color) SzEffect_SetModelFilter2((id), (s32)(color))
/* Recovered effect workspaces hold the sine table inline or as an address
 * word. Both resident helpers pass that word on to SIN_COS_INRAD. */
#define dotr_rotate_rows(rows, angles, axis, table) \
    MATRIX_XYZ_ININ_4((void *)(rows), (angles), (axis), (s32)(table))
#define dotr_rotate_row(row, angles, axis, table) \
    MATRIX_XYZ_ININ33((row), (angles), (axis), (s32)(table))
static inline void dotr_blackout_frame16(const void *keys, u16 frame) {
    ShFx_BlackBG(keys, frame);
}
/* The snapshot writes two distinct eight-byte packet fields. The overlay
 * passes their addresses; it does not consume the resident status word. */
static inline void dotr_model_texture_outputs(s32 unit, s32 mode, void *word, void *bits) {
    (void)SzEffect_ModelShotTexture2(unit, mode, (s32)word, (s32)bits);
}
static inline void dotr_model_filter(s32 unit, s32 mode, void *value) {
    (void)SzEffect_SetModelFilterX(unit, mode, (s32)value);
}
static inline s16 dotr_effect_ref16(s32 unit, s32 ref, s32 id) {
    return (s16)SzEffect_SetRefID2(unit, ref, id);
}
static inline void dotr_motion_blur_colors(s32 id, s32 duration, s32 mode,
                                            void *start, void *end, s32 enabled) {
    (void)SzEffect_ReqMotionBlur2(id, duration, mode, (s32)start, (s32)end, enabled);
}
#define DOTR_FILL_SINE_ARRAY(a) do { \
    _Static_assert(sizeof(a) >= 91 * sizeof(f32), "short overlay sine table"); \
    dotr_init_sine_storage(a); \
} while (0)
#define DOTR_FILL_SINE_OFFSET(obj, off) do { \
    _Static_assert((off) + 91 * sizeof(f32) <= sizeof(*(obj)), "sine table beyond overlay state"); \
    dotr_init_sine_storage((u8 *)(obj) + (off)); \
} while (0)
/* A few reconstructed views end with a short placeholder. Use the owning
 * workspace and its actual initialization size, not that subobject, there. */
#define DOTR_FILL_SINE_WORK_OFFSET(obj, off, bytes) do { \
    _Static_assert((off) + 91 * sizeof(f32) <= (bytes), "sine table beyond cleared workspace"); \
    dotr_init_sine_storage((u8 *)(obj) + (off)); \
} while (0)
#define DOTR_FILL_SINE_WORK_FIELD(obj, field, bytes) \
    DOTR_FILL_SINE_WORK_OFFSET(obj, __builtin_offsetof(__typeof__(*(obj)), field), bytes)
#define DOTR_WRITE_RGBAQ(dst, src) do { \
    _Static_assert(sizeof(dst) == 8, "expected retail RGBA + Q"); \
    u32 dotr_rgbaq_words[2]; \
    OBJ_GsRGB_RGB_IN2(dotr_rgbaq_words, (src)); \
    __builtin_memcpy(&(dst), dotr_rgbaq_words, sizeof(dotr_rgbaq_words)); \
} while (0)
/* Pass the native table address in the resident helper's 32-bit argument.
 * Keep the recovered caller's angle width before invoking it. */
static inline f32 dotr_table_angle16(const void *table, s16 degrees, s32 cosine) {
    return SIN_COS_INRAD((s32)table, degrees, cosine);
}
static inline f32 dotr_table_angle32(const void *table, s32 degrees, s32 cosine) {
    return SIN_COS_INRAD((s32)table, degrees, cosine);
}
/* RH2_DATA_IN2 does not read the incoming fourth EE register. The two
 * recovered call shapes still evaluate their last argument exactly once. */
static inline void dotr_rect2_extra_ptr(void *dst, s16 kind, s16 index, const void *extra) {
    (void)extra;
    RH2_DATA_IN2(dst, kind, index);
}
static inline void dotr_rect2_extra_word(void *dst, s16 kind, s16 index, s32 extra) {
    (void)extra;
    RH2_DATA_IN2(dst, kind, index);
}
#endif
#endif
