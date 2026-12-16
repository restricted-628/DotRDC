#ifndef DOTR_BATTLE_ORBIT_H
#define DOTR_BATTLE_ORBIT_H
#include <stdint.h>

/* Borrow the four XYZ rows and transform only for the duration of the call.
 * Geometry, UVs and color are values, never references to a texture registry. */
enum { DOTR_ORBIT_GRADIENT = 3 };
typedef struct {
    int16_t rect[4];
    uint8_t rgba[2][4];
    uint8_t sheet, turn, additive, order;
} dotr_orbit_style_t;

void dotr_battle_orbit_quad(const void *rows, const void *matrix,
                            const dotr_orbit_style_t *style);

/* The three jitter layouts rotate XY before adding Z, rotate all three
 * coordinates, or rotate about Z. Keep the angle table in the owning slot. */
typedef struct {
    dotr_orbit_style_t style;
    const void *origin, *scale, *sine, *rotation;
    const int8_t *samples;
    const int16_t *turns;
    float half;
    int16_t count, base, spread, spin, tilt;
    uint8_t axis, rotate_before_z;
} dotr_orbit_cloud_t;
void dotr_battle_orbit_cloud(const dotr_orbit_cloud_t *cloud);

static inline dotr_orbit_style_t dotr_orbit_style(unsigned flags, unsigned sheet,
        const void *rect, unsigned turn, const void *top, const void *bottom) {
    dotr_orbit_style_t s = {.sheet=sheet, .turn=turn,
                            .additive=(flags>>4)==2, .order=flags&15};
    if(rect) __builtin_memcpy(s.rect,rect,8);
    __builtin_memcpy(s.rgba[0],top,4);
    __builtin_memcpy(s.rgba[1],bottom ? bottom : top,4);
    return s;
}

static inline void dotr_orbit_cell(void *dest, int frame) {
    const int16_t rect[4]={(frame%4)*32,(frame/4)*32+1,31,31};
    __builtin_memcpy(dest,rect,sizeof(rect));
}

/* Four 0x9b rectangles relative to the 128,64 crop. */
static inline void dotr_orbit_inset(void *dest, int frame) {
    const int16_t rect[4]={49+(frame%2)*32,1+(frame/2)*32,30,30};
    __builtin_memcpy(dest,rect,sizeof(rect));
}

static inline void dotr_orbit_plane(void *dest, float w, float h) {
    const float plane[4][4]={{-w,h,0,1},{w,h,0,1},{-w,-h,0,1},{w,-h,0,1}};
    __builtin_memcpy(dest,plane,sizeof(plane));
}
#endif
