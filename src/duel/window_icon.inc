extern u16 D_00318118;
#ifdef DOTR_DREAMCAST
/* Short form disables both UV flips and draws at the original full alpha. */
s32 lSzDuel_DrawWindow_Icon_Pipe(s32 packet, const void *src, s32 x, s32 y,
                   s32 background, s32 image, s32 border, s32 shrink,
                   s32 bright, const u8 *rgb, s32 blend) {
    return lSzDuel_DrawWindow_ExIcon_Pipe(packet, src, x, y, background, image, border, shrink,
                                         0, 0, bright, rgb, blend, 0x80);
}
#else
/* Draws an icon: lSzDuel_DrawWindow_ExIcon_Pipe without flips, at full alpha. */
s32 lSzDuel_DrawWindow_Icon_Pipe(s32 packet, s32 src, s32 x, s32 y,
                   s32 background, s32 image, s32 border, s32 shrink,
                   s32 bright, s32 rgb, s32 blend) {
    extern s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32, s32, s32, s32, s32, s32, s32, s32,
                              s64, s64, s64, s64, s64, s64);

    return lSzDuel_DrawWindow_ExIcon_Pipe(packet, src, x, y, background, image, border, shrink,
                  0, 0, (s64) bright, (s64) rgb, (s64) blend, 0x80);
}
#endif

typedef struct Tag_001B3CC0 {
    u32 count : 16;
    u32 flags : 16;
    u32 reserved;
    u64 registers;
} Tag_001B3CC0;

typedef struct Color_001B3CC0 {
    u32 r : 8;
    u32 g : 8;
    u32 b : 8;
    u32 a : 8;
    f32 q;
} Color_001B3CC0;

typedef struct UV_001B3CC0 {
    u16 u : 14;
    u16 pad0 : 2;
    u16 v : 14;
    u16 pad1 : 2;
    u32 reserved;
} UV_001B3CC0;

typedef struct XYZ_001B3CC0 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} XYZ_001B3CC0;

typedef struct Sprite_001B3CC0 {
    u64 tag[2];
    Color_001B3CC0 color;
    u64 uv0;
    XYZ_001B3CC0 xyz0;
    u64 uv1;
    XYZ_001B3CC0 xyz1;
    u64 texture[4];
} Sprite_001B3CC0;

typedef struct Solid_001B3CC0 {
    u64 tag[2];
    Color_001B3CC0 color;
    XYZ_001B3CC0 xyz0;
    XYZ_001B3CC0 xyz1;
    u64 unused;
} Solid_001B3CC0;

typedef struct State_001B3CC0 {
    u8 pad000[0x6A0];
    void *textures[16];
    u8 pad6E0[0x578];
    s32 depth;
} State_001B3CC0;

extern u8 D_002909F4[];

/* Fills a GIF tag. */
static inline void tag_001B3CC0(Tag_001B3CC0 *tag, s32 count, s32 flags, u64 registers) {
    tag->flags = flags;
    tag->count = count;
    tag->registers = registers;
    tag->reserved = 0;
}

/* Clamps at 0x3FFF. */
static inline s32 upper_001B3CC0(s32 value) {
    if (value < 0x3FFF) {
        return value;
    }
    return 0x3FFF;
}

/* Draws icon `src` at (x, y) with optional background, border, flips, brightness, colour and blending. */
#ifdef DOTR_DREAMCAST
s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32 packet, const void *record, s32 x, s32 y,
                  s32 background, s32 image, s32 border, s32 shrink,
                  s32 flipX, s32 flipY, s32 bright, const u8 *rgb,
                  s32 blend, u8 alpha) {
    u16 src[5];
    __builtin_memcpy(src, record, sizeof(src));
#else
s32 lSzDuel_DrawWindow_ExIcon_Pipe(s32 packet, u16 *src, s32 x, s32 y,
                  s32 background, s32 image, s32 border, s32 shrink,
                  s32 flipX, s32 flipY, s32 bright, u8 *rgb,
                  s32 blend, u8 alpha) {
#endif
    Sprite_001B3CC0 sprite __attribute__((aligned(8)));
    Solid_001B3CC0 solid __attribute__((aligned(8)));
    State_001B3CC0 *graphics;
    s32 width;
    s32 height;

    graphics = (State_001B3CC0 *)duelState.b;
    width = Abs(src[3] - src[1]);
    height = Abs(src[4] - src[2]);
    if (shrink != 0) {
        width = (width * 3) >> 2;
        height = (height * 3) >> 2;
    }
    tag_001B3CC0((Tag_001B3CC0 *)sprite.tag, 5, 0x26, 0x42421);
    ((Tag_001B3CC0 *)sprite.tag)->flags |= 0x800;
    ExAssignAlpha(&sprite, 0x8000000044LL);
    sprite.color.r = sprite.color.g = sprite.color.b = SzDuel_WindowIntensity(bright);
    sprite.color.a = alpha;
    sprite.color.q = 1.0f;
    sprite.xyz0.z = graphics->depth;
    sprite.xyz0.fog = 0;
    sprite.xyz1.z = graphics->depth;
    sprite.xyz1.fog = 0;
    tag_001B3CC0((Tag_001B3CC0 *)solid.tag, 3, 6, 0x441);
    solid.color.r = 0x80;
    solid.color.g = 0x80;
    solid.color.b = 0x80;
    solid.color.a = 0x80;
    solid.color.q = 1.0f;
    solid.xyz0.z = graphics->depth;
    solid.xyz0.fog = 0;
    solid.xyz1.z = graphics->depth;
    solid.xyz1.fog = 0;
    if (background != 0) {
        solid.color.r = solid.color.g = solid.color.b = 0;
        solid.xyz0.x = x * 16;
        solid.xyz0.y = y * 16;
        solid.xyz1.x = (x + width) * 16;
        solid.xyz1.y = (y + height) * 16;
        packet = ExSortPrim_Pipe(packet, (s32)&solid, 0, 0);
    }
    if (image != 0) {
        ExAssignTexture(&sprite, graphics->textures[((u8 *)src)[0]], 0);
        if (flipX != 0 && flipY != 0) {
            ((UV_001B3CC0 *)&sprite.uv0)->u = AtLeast0(src[3] * 16 - 8);
            ((UV_001B3CC0 *)&sprite.uv0)->v = AtLeast0(src[4] * 16 - 8);
            ((UV_001B3CC0 *)&sprite.uv1)->u = AtLeast0(src[1] * 16 - 8);
            ((UV_001B3CC0 *)&sprite.uv1)->v = AtLeast0(src[2] * 16 - 8);
        } else if (flipX != 0 && flipY == 0) {
            ((UV_001B3CC0 *)&sprite.uv0)->u = AtLeast0(src[3] * 16 - 8);
            ((UV_001B3CC0 *)&sprite.uv0)->v = upper_001B3CC0(src[2] * 16 + 8);
            ((UV_001B3CC0 *)&sprite.uv1)->u = AtLeast0(src[1] * 16 - 8);
            ((UV_001B3CC0 *)&sprite.uv1)->v = upper_001B3CC0(src[4] * 16 + 8);
        } else if (flipX == 0 && flipY != 0) {
            ((UV_001B3CC0 *)&sprite.uv0)->u = upper_001B3CC0(src[1] * 16 + 8);
            ((UV_001B3CC0 *)&sprite.uv0)->v = AtLeast0(src[4] * 16 - 8);
            ((UV_001B3CC0 *)&sprite.uv1)->u = upper_001B3CC0(src[3] * 16 + 8);
            ((UV_001B3CC0 *)&sprite.uv1)->v = AtLeast0(src[2] * 16 - 8);
        } else {
            ((UV_001B3CC0 *)&sprite.uv0)->u = upper_001B3CC0(src[1] * 16 + 8);
            ((UV_001B3CC0 *)&sprite.uv0)->v = upper_001B3CC0(src[2] * 16 + 8);
            ((UV_001B3CC0 *)&sprite.uv1)->u = upper_001B3CC0(src[3] * 16 + 8);
            ((UV_001B3CC0 *)&sprite.uv1)->v = upper_001B3CC0(src[4] * 16 + 8);
        }
        sprite.xyz0.x = x * 16;
        sprite.xyz0.y = y * 16;
        sprite.xyz1.x = (x + width) * 16;
        sprite.xyz1.y = (y + height) * 16;
        packet = ExSortPrim_Pipe(packet, (s32)&sprite, 0, 0);
    }
    if (border != 0) {
        packet = lSzDuel_DrawWindow_ExIcon_Pipe(packet, (u16 *)D_002909F4, x, y, 0, 1, 0, shrink,
                              0, 0, bright, NULL, -1, 0x80);
    }
    if (blend >= 0) {
        ExAssignAlpha(&solid, ExGetAlphaVal(blend));
        if (rgb != NULL) {
            solid.color.r = rgb[2];
            solid.color.g = rgb[1];
            solid.color.b = rgb[0];
        } else {
            solid.color.r = solid.color.g = solid.color.b = 0x80;
        }
        solid.color.a = D_00318118 >> 8;
        solid.xyz0.x = x * 16;
        solid.xyz0.y = y * 16;
        solid.xyz1.x = (x + width) * 16;
        solid.xyz1.y = (y + height) * 16;
        packet = ExSortPrim_Pipe(packet, (s32)&solid, 0, 0);
    }
    return packet;
}
