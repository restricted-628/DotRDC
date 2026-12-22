/* Screen fades (SzFade_*). */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/native_scene.h"
#include "dreamcast/game_clock.h"
#include <stdbool.h>
static u32 mode_fade_start[2];
static bool mode_fade_started[2];
#endif

/* Clears the two fades. */
void SzFade_Init(void) {
    Entry_0031C050 *entry;
    s32 count;

    entry = fadeSlots;
    count = 2;
    while (count--) {
        entry->flag = 1;
        entry++;
    }
}

typedef struct {
    u8 r, g, b, a;
} Color_001FCC70;

typedef struct {
    u8 value : 6;
    u8 unused : 2;
} Value_001FCC70;

typedef struct {
    s8 flag : 1;
    s8 unused : 7;
} Flags_001FCC70;

/* Starts fade `fade` (0 or 1): towards `color` (or black) when `toColor` is 1 (a fade out), away from it when 0 (a fade in); `step` per frame from `start` to `length`. */
s32 SzFade_Entry(s32 fade, s32 toColor, u8 step, u8 start, u8 length, void *color) {
    Entry_0031C050 *entry;

    entry = &fadeSlots[fade];
    if (entry->flag == 0) {
        return 0;
    }
    ((Value_001FCC70 *)((u8 *)entry + 7))->value = toColor;
    entry->pad0[4] = step;
    entry->lo = start;
    entry->hi = length;
    entry->flag = 0;
    entry->pad7b = 0;
#ifdef DOTR_DREAMCAST
    mode_fade_started[fade] = false;
#endif
    ((Flags_001FCC70 *)entry->pad8)->flag = 0;
    if (color != 0) {
        *(Color_001FCC70 *)entry->pad0 = *(Color_001FCC70 *)color;
    } else {
        entry->pad0[2] = 0;
        entry->pad0[1] = 0;
        entry->pad0[0] = 0;
        entry->pad0[3] = 0x80;
    }
    return 1;
}

/* Stops fade `fade`. */
s32 SzFade_Destroy(s32 fade) {
    Entry_0031C050 *temp_a2;

    temp_a2 = &fadeSlots[fade];
    temp_a2->flag = 1;
    return 1;
}

/* Draws and advances both fades. */
void SzFade_DispAll(void) {
    s32 i;

    i = 0;
    do {
        SzFade_Disp(i);
        i += 1;
    } while (i < 2);
}

typedef struct {
    s8 paused : 1;
    s8 unused : 7;
} Flags_001FCDE0;

#ifdef DOTR_DREAMCAST
/* Mode changes use slot 0 going out and slot 1 coming in. In particular
 * ModeAct waits on slot 1 before running the next scene. Do not count
 * refreshes spent paused on the loading screen against the reveal. */
void dotr_mode_fade_sync(uint32_t refresh) {
    for(unsigned i = 0; i < 2; ++i) {
        Entry_0031C050 *e = &fadeSlots[i];
        if(e->flag || e->hi != 60 || e->pad0[4] != 1 ||
           (*(u8 *)((u8 *)e + 7) & 0x3f) != 1u - i ||
           e->pad0[0] || e->pad0[1] || e->pad0[2] || e->pad0[3] != 128 ||
           (e->pad8[0] & 1)) {
            mode_fade_started[i] = false;
            continue;
        }
        if(!mode_fade_started[i]) {
            mode_fade_start[i] = refresh - 2u * e->lo;
            mode_fade_started[i] = true;
        }
        const u32 elapsed = (refresh - mode_fade_start[i]) / 2u;
        if(elapsed > e->lo)
            e->lo = elapsed < e->hi ? elapsed : e->hi;
    }
}

static u8 fade_opacity(Entry_0031C050 *entry) {
    u8 amount = entry->lo;
    if (!(*(u8 *)((u8 *)entry + 7) & 0x3F))
        amount = entry->hi - amount;
    return (entry->pad0[3] * amount) / entry->hi;
}

int dotr_fade_covers_screen(void) {
    for (int i = 0; i < 2; ++i) {
        Entry_0031C050 *entry = &fadeSlots[i];
        if (!entry->flag && entry->hi && fade_opacity(entry) == 128)
            return 1;
    }
    return 0;
}
#endif

/* Draws fade `fade` at its current level and advances it. */
s32 SzFade_Disp(s32 fade) {
    u8 color[4];
    Entry_0031C050 *entry;
    s32 next;
#ifndef DOTR_DREAMCAST
    u8 amount;
#endif

    /* SzFade_DispAll visits exactly the two fade slots. */
    entry = &fadeSlots[fade];
    if (entry->flag != 0) {
        return 0;
    }
#ifndef DOTR_DREAMCAST
    amount = entry->lo;
    if (!(*(u8 *)((u8 *)entry + 7) & 0x3F)) {
        amount = entry->hi - amount;
    }
#endif
    color[2] = entry->pad0[2];
    color[1] = entry->pad0[1];
    color[0] = entry->pad0[0];
#ifdef DOTR_DREAMCAST
    color[3] = fade_opacity(entry);
#else
    color[3] = (entry->pad0[3] * (amount & 0xFF)) / entry->hi;
#endif
    SzFade_Draw(0, (s32)color, 0xFFFFFF);
    if (entry->lo >= entry->hi) {
        if (entry->pad7b != 0) {
            entry->flag = 1;
        }
    } else if (((Flags_001FCDE0 *)&entry->pad8[0])->paused == 0) {
        next = entry->lo + entry->pad0[4];
        if (entry->hi < next) {
            entry->lo = entry->hi;
        } else {
            entry->lo = next;
        }
    }
    return 1;
}

/* Draws a full-screen rectangle in colour `color` with alpha mode `alpha` at depth `z`. */
void SzFade_Draw(s32 alpha, s32 color, s32 z) {
#ifdef DOTR_DREAMCAST
    const u8 *source=(const u8 *)color;
    /* SzFade_Disp supplies its local RGBA and the fixed full-screen mode. */
    (void)alpha;
    (void)z;
    dotr_fade_color_t fade={.red=source[2],.green=source[1],.blue=source[0],.opacity=source[3]};
    if(dotr_native_fade(&fade)<0)
        dotr_native_unsupported("fade material or layer order");
#else
    RhBase_SetVifPacketArea(SzFade_Draw_Pipe(RhBase_GetVifPacketArea(), alpha, color, z));
#endif
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_FADE_REFERENCE)
typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 reserved : 8;
} Vertex_001FCF90;

typedef struct {
    u16 count;
    u16 flags;
    u32 reserved;
    u64 registers;
} Header_001FCF90;

typedef struct {
    u64 tag[2];
    u8 color[4];
    f32 q;
    Vertex_001FCF90 vertices[2];
#ifdef DOTR_DREAMCAST
    /* ExAssignAlpha writes data[count] at +0x28 after the two vertices. */
    u64 alpha_register;
#endif
} Packet_001FCF90;
#ifdef DOTR_DREAMCAST
_Static_assert(sizeof(Packet_001FCF90)==0x30 &&
               __builtin_offsetof(Packet_001FCF90, alpha_register)==0x28,
               "fade source packet including alpha register");
#endif

/* Fills a GIF tag. */
static inline void init_001FCF90(void *tag) {
    ((Header_001FCF90 *)tag)->flags = 6;
    ((Header_001FCF90 *)tag)->count = 3;
    ((Header_001FCF90 *)tag)->registers = 0x441;
    ((Header_001FCF90 *)tag)->reserved = 0;
}

/* Draws a full-screen rectangle in colour `color` with alpha mode `alpha` at depth `z`. */
s32 SzFade_Draw_Pipe(s32 cursor, s32 alpha, s32 color, s32 z) {
    Packet_001FCF90 packet;

    init_001FCF90((Header_001FCF90 *)packet.tag);
    ExAssignAlpha(&packet, ExGetAlphaVal(alpha));
    packet.color[0] = ((u8 *)color)[2];
    packet.color[1] = ((u8 *)color)[1];
    packet.color[2] = ((u8 *)color)[0];
    packet.color[3] = ((u8 *)color)[3];
    packet.q = 1.0f;
    packet.vertices[0].x = 0x6C00;
    packet.vertices[0].y = 0x7200;
    packet.vertices[0].z = (u32)z;
    packet.vertices[0].reserved = 0;
    packet.vertices[1].x = 0x9400;
    packet.vertices[1].y = 0x8E00;
    packet.vertices[1].z = (u32)z;
    packet.vertices[1].reserved = 0;
    return ExSortPrim_Pipe(cursor, (s32)&packet, 0, 0);
}
#endif

/* Makes fade `fade` stop by itself when it is done. */
s32 SzFade_SetKillFlag(s32 fade) {
    Entry_0031C050 *entry;

    if (fade < 0 || fade >= 2) {
        return 0;
    }
    entry = &fadeSlots[fade];
    if (entry->flag) {
        return 0;
    }
    entry->pad7b = -1;
    return 1;
}

typedef struct {
    s8 enabled : 1;
    s8 pad : 7;
} Flags_001FD130;

/* Pauses (`on`) or resumes fade `fade`. */
s32 SzFade_SetPauseFlag(s32 fade, s64 on) {
    Entry_0031C050 *temp_a2;

    if (fade < 0 || fade >= 2) {
        return 0;
    }
    temp_a2 = &fadeSlots[fade];
    if (temp_a2->flag != 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    if(on) mode_fade_started[fade] = false;
#endif
    ((Flags_001FD130 *) temp_a2->pad8)->enabled = (s8) on;
    return 1;
}

/* How many steps fade `fade` has left, or 0. */
s32 SzFade_GetRestCount(s32 fade) {
    Entry_0031C050 *e;

    if (fade < 0 || fade >= 2) {
        return -1;
    }
    e = &fadeSlots[fade];
    if (e->flag != 0) {
        return -1;
    }
    return e->hi - e->lo;
}

/* The steps a fade has left. */
static inline s32 calc_001FD220(s32 idx) {
    Entry_0031C050 *e;

    if (idx < 0 || idx >= 2) {
        return -1;
    }
    e = &fadeSlots[idx];
    if (e->flag) {
        return -1;
    }
    return e->hi - e->lo;
}

/* Whether fade `fade` is running. */
s32 SzFade_IsDoing(s32 fade) {
    s32 i;
    s32 want = fade ? 1 : 0;

    for (i = 0; i < 2; i++) {
        if (calc_001FD220(i) >= want) {
            return 1;
        }
    }
    return 0;
}
