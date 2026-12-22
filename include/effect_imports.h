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
/* An overlay can keep the full result of SzText_LoadRequest in a word in
 * its fixed-layout state. Recover the address only at the texture consumer. */
static inline s32 dotr_assign_texture_word(void *prim, s32 address, s32 mode) {
    _Static_assert(sizeof(void *)==sizeof(address), "overlay texture address width");
    return ExAssignTexture(prim,(void *)(u32)address,mode);
}
static inline void dotr_flat_texture_word(void *prim, void *rect, s32 address) {
    ShFx_SetTexFT4(prim,rect,(void *)(u32)address);
}
static inline void dotr_gouraud_texture_word(void *prim, void *rect, s32 address) {
    ShFx_SetTexGT4(prim,rect,(void *)(u32)address);
}
static inline s32 dotr_init_textured_quad(void *prim) { return PAINT__GT4_SET_IN(prim); }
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
#else
#define DOTR_EFFECT_PTR(p) ((s32)(p))
#define dotr_monster_light func_001F6C10
#define dotr_model_filter_color func_001F6580
#define dotr_rotate_rows func_00109100
#define dotr_rotate_row func_00108950
#define dotr_assign_texture_word func_00208700
#define dotr_flat_texture_word func_00101D20
#define dotr_gouraud_texture_word func_00101EE0
#define dotr_init_textured_quad(p) func_00109270(p,0,0)
#define dotr_effect_ref16 func_001F5560
#define dotr_blackout_frame16 func_001031C0
#define dotr_model_texture_outputs func_001F7060
#define dotr_model_filter func_001F6590
#define dotr_motion_blur_colors func_001F71A0
#define DOTR_FILL_SINE_ARRAY(a) func_00107C10(a)
#define DOTR_FILL_SINE_OFFSET(obj, off) func_00107C10((u8 *)(obj) + (off))
#define DOTR_FILL_SINE_WORK_OFFSET(obj, off, bytes) DOTR_FILL_SINE_OFFSET(obj, off)
#define DOTR_FILL_SINE_WORK_FIELD(obj, field, bytes) func_00107C10((obj)->field)
#define DOTR_WRITE_RGBAQ(dst, src) ((dst) = func_00107740(src))
#define dotr_table_angle16 func_00108030
#define dotr_table_angle32 func_00108030
#define dotr_rect2_extra_ptr func_00106080
#define dotr_rect2_extra_word func_00106080
#endif
#endif
