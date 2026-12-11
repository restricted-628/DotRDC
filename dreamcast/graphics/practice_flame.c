#include "dreamcast/flame_emitter.h"
#include "dreamcast/c557_draw.h"
#include <stddef.h>
#include <stdint.h>

extern int func_0019A5C8(void);
extern int func_001A23B0(float value);
extern int Ex3d_RotTransPers(void *point, void *matrix, void *out, float *w);

typedef struct {
    float x, y, z;
    int16_t cell, timer;
} flame_point_t;

typedef struct {
    uint32_t texture, flags;
    uint8_t b, g, r, a;
    float size, x, y;
    uint8_t unused18[8];
    int16_t u, v, width, height, base_u, base_v, atlas_w, atlas_h;
    flame_point_t points[16];
    int16_t count, angle, current, random_x, random_y, step, delay, last, rewind;
} flame_state_t;

_Static_assert(offsetof(flame_state_t, points) == 0x30 &&
               offsetof(flame_state_t, count) == 0x130 &&
               offsetof(flame_state_t, rewind) == 0x140, "authored emitter work offsets");

/* Sample before the clock advances; the timer after
 * advancing determines visibility. Respawn X then Y on exactly the original
 * tick: these draws consume the same RNG as game logic. */
static unsigned step_cell(flame_state_t *s, flame_point_t *p) {
    const unsigned cell = (unsigned)p->cell;
    if(s->flags & 2) {
        /* Counts are established once per call; the 24px trail uses five
         * cells per row (not four), leaving eight unused source columns. */
        unsigned columns = s->width == 24 ? 5u : 4u;
        s->u = s->base_u + (int)(cell % columns) * s->width;
        s->v = s->base_v + (int)(cell / columns) * s->height;
    } else {
        s->u = s->base_u;
        s->v = s->base_v + (int)cell * 16;
    }
    if(++p->timer > s->delay) {
        p->timer = 0;
        if(++p->cell > s->last) {
            if(s->flags & 4) {
                p->x = s->x;
                p->y = s->y;
                if(s->random_x)
                    p->x += func_0019A5C8() % (2 * s->random_x) - s->random_x;
                if(s->random_y)
                    p->y += func_0019A5C8() % (2 * s->random_y) - s->random_y;
                if(s->random_y < 0)
                    p->y = s->y + func_0019A5C8() % s->random_y;
            }
            p->cell -= s->rewind;
        }
    }
    return cell;
}

void dotr_practice_flame_emit(void *emitter, void *view, const float velocity[3]) {
    flame_state_t *s = emitter;
    const int over = s && s->flags == 0x81083;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    const int trail = s && s->flags == 3, mote = s && s->flags == 0x87;
    const int sub = s && s->flags == 0x485;
#else
    const int trail = 0, mote = 0, sub = 0;
#endif
    const int crop = trail || mote;
    const int cells = trail ? 10 : mote ? 6 : 8;
    if(!s || !view || !velocity || (!crop && !sub && !over && s->flags != 0x81 && s->flags != 0x85) ||
       s->count < 0 || s->count > 16 || s->width != (trail ? 24 : mote || over ? 32 : 16) ||
       s->height != (crop || over ? 32 : 16) || s->base_u != (crop ? 0 : over ? 128 : 240) ||
       s->base_v != (over ? 192 : 0) || s->atlas_w != (crop || over ? 128 : 256) ||
       s->atlas_h != (crop ? 64 : 256) || s->last != cells-1 || s->rewind != cells) {
        dotr_practice_c557_draw(DOTR_C557_FLAME_ADD, NULL);
        return;
    }

    for(int i = 0; i < s->count; ++i) {
        flame_point_t *p = &s->points[i];
        if((unsigned)p->cell >= (unsigned)cells) {
            dotr_practice_c557_draw(DOTR_C557_FLAME_ADD, NULL);
            return;
        }
        if(trail) {
            p->x += velocity[0];
            p->y += velocity[1];
        } else {
            p->x *= velocity[0];
            p->y *= velocity[1];
            p->z *= velocity[2];
        }
        unsigned cell = step_cell(s, p);
        if(p->timer < 0)
            continue;

        dotr_c557_draw_t q = {.r=s->r, .g=s->g, .b=s->b, .gain=s->a, .cell=cell};
        unsigned visible = 0;
        float half_x = trail ? 0.75f * s->size : s->size;
        for(unsigned j = 0; j < 4; ++j) {
            _Alignas(16) float point[4] = {j & 1 ? p->x+half_x : p->x-half_x,
                                           j & 2 ? p->y-s->size : p->y+s->size, p->z, 1.0f};
            uint64_t xyz;
            if(Ex3d_RotTransPers(point, view, &xyz, &q.w[j])) {
                q.x[j] = (uint16_t)xyz;
                q.y[j] = (uint16_t)(xyz >> 16);
                visible |= 1u << j;
            }
        }
        if(visible == 15) {
            q.order = over ? 0 : func_001A23B0((q.w[0]+q.w[1]+q.w[2]+q.w[3]) / 4.0f);
            const unsigned kind = trail ? DOTR_C523_TRAIL0+cell : mote ? DOTR_C523_MOTE0+cell :
                sub ? DOTR_C557_FLAME_SUB : over ? DOTR_C557_FLAME_OVER : DOTR_C557_FLAME_ADD;
            dotr_practice_c557_draw(kind, &q);
        }
    }
    if(s->count)
        s->current = s->angle;
    if(trail) { s->x += velocity[0]; s->y += velocity[1]; }
}
