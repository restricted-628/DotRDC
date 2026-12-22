#ifndef DOTR_MODEL_BLUR_LAYOUT_H
#define DOTR_MODEL_BLUR_LAYOUT_H

typedef struct Vec3_001EDFD0 {
    f32 x;
    f32 y;
    f32 z;
} Vec3_001EDFD0;

typedef struct Color_001EDFD0 {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} Color_001EDFD0;

typedef struct Slot_001EDFD0 {
    u8 pad00[0x40];
    Vec3_001EDFD0 pos[2];
    s8 level[2];
    Color_001EDFD0 color;
    Color_001EDFD0 target;
    u16 duration;
    u16 timer;
    u8 pad66[2];
    s32 index : 27;
    u32 style : 2;
    u32 : 2;
    s32 alternate : 1;
    u8 pad6C[4];
} Slot_001EDFD0;

typedef struct View_001EDFD0 {
    u8 pad000[0x12C];
    Color_001EDFD0 color;
    u8 pad130[0x68];
    Vec3_001EDFD0 pos[2];
    u8 pad1B0[0x30];
    s8 level[2];
    u8 pad1E2[0x11];
    s8 kind;
    u8 pad1F4[4];
    u8 style : 2;
    u8 : 6;
} View_001EDFD0;

#ifdef DOTR_DREAMCAST
_Static_assert(sizeof(Slot_001EDFD0) == 0x70, "motion trail stride");
_Static_assert(__builtin_offsetof(Slot_001EDFD0, color) == 0x5a &&
               __builtin_offsetof(Slot_001EDFD0, duration) == 0x62, "motion trail fields");
_Static_assert(__builtin_offsetof(View_001EDFD0, kind) == 0x1f3 &&
               __builtin_offsetof(View_001EDFD0, pos) == 0x198, "model view offsets");
#endif
#endif
