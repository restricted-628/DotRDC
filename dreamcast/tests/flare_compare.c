/* Run the three actual Afx04 bodies against the shared Dreamcast path.
 * Projection, model capture and the old packet list are controlled here. */
#include "common.h"
#include "dreamcast/battle_flare.h"
#include <errno.h>

extern int reference10(void *, int), reference59(void *, int), reference172(void *, int);
static volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if(!(x)) ++failures; } while(0)

static dotr_flare_capture_t frame;
static dotr_flare_fan_t fans[4];
static int shots, anchors, reject;
static unsigned np;
static struct { uint32_t rgba, q, uv, pad, xy, z; } packets[128][4];
static Vec4f eye = {1, 2, 3, 1};

Vec4f *SzView_GetSP(s32 view) { return &eye; }
void RhView_GetWorldScreenMatrix(void *m) { (void)m; }
void __wrap_ShFx_Vec2Mat(const void *d, void *r) { (void)d; (void)r; }
void RhGeom_MulMatrixVector(void *dst, void *m, void *v) {
    __builtin_memcpy(dst, v, 12);
    ((float *)dst)[3] = 1;
}
s32 Ex3d_RotTransPers(void *v, void *m, void *out, float *w) {
    const float *p = v;
    if(p[2] < 0 || p[1] < -10) return 0;
    uint32_t result[] = {(uint32_t)(27648 + 16*p[0]) | ((uint32_t)(29184 + 16*p[1]) << 16),
                          (uint32_t)(1000 + p[1])};
    __builtin_memcpy(out, result, 8);
    if(w) *w = 42;
    return 1;
}
int __wrap_SzEffect_GetFrom(void) { return 1; }
int __wrap_SzEffect_GetTarget(void) { return 2; }
int __wrap_SzEffect_GetRef2(int unit, int ref, void *v) {
    float p[] = {100 * unit, ref, 1, 1};
    __builtin_memcpy(v, p, sizeof(p));
    return 1;
}
int SzDuel_GetUnitModelID(int side, int unit) { return side == 2 && unit == 10 ? 30 : -1; }
static int shot(void *arg, const dotr_model_shot_key_t *key) {
    CHECK(key->slot == 30 && !key->filter);
    if(arg) CHECK(dotr_flare_finish(arg, 1) == -EBUSY);
    ++shots;
    return reject ? -EIO : 0;
}
int ExSetAnchor(void) { return 12; }
void ExSortAnchor(int list, int ot, int z) {
    CHECK(list == 12 && ot == 32 && !z);
    ++anchors;
}
void ExFlushTexture(void) {}
s32 ExAssignAlpha(void *prim, s64 alpha) { CHECK(alpha == 72); return 1; }
void ExSortPrim(void *prim, s32 ot, s32 z) {
    CHECK(!ot && np < 128);
    if(np < 128) __builtin_memcpy(packets[np++], (u8 *)prim + 16, sizeof(packets[0]));
}

static void compare(void) {
    unsigned index = 0;
    for(unsigned i = 0; i < frame.count; ++i) {
        const dotr_flare_fan_t *f = &fans[i];
        CHECK(f->blend == 2);
        for(unsigned k = 0; k < f->rings; ++k) {
            dotr_flare_point_t rim[8];
            dotr_flare_ring(f, k, rim);
            for(unsigned j = 0; j < 8; ++j) {
                if(!(f->mask & (1u << j))) continue;
                CHECK(index < np);
                if(index >= np) return;
                for(unsigned n = 0; n < 4; ++n) {
                    const dotr_flare_point_t p = n < 2 ? rim[(j+n)&7] :
                        (dotr_flare_point_t){f->x,f->y,f->x,f->y};
                    const __typeof__(packets[0][0]) *v = &packets[index][n];
                    CHECK(v->xy == ((uint32_t)(p.x + 27648) | ((uint32_t)(p.y + 29184) << 16)));
                    CHECK((v->uv & 0x3fff3fff) == (p.u | ((uint32_t)p.v << 16)));
                    CHECK(v->z == f->depth && v->q == 0x3f800000);
                    CHECK(!__builtin_memcmp(&v->rgba, n < 2 ? f->rim : f->center, 4));
                }
                ++index;
            }
        }
    }
    CHECK(index == np);
}

__attribute__((noinline)) int flare_result(void) { return failures != 0; }
int main(void) {
    int (*refs[])(void *, int) = {reference10, reference59, reference172};
    dotr_model_shot_sink_t old = {NULL, shot}, sink = {&frame, shot};
    _Alignas(16) u8 a[4][56], b[4][56];
    CHECK(dotr_battle_flare_draw(a, 1) == -ENOTSUP);
    for(unsigned form = 0; form < 3; ++form) {
        for(int t = 0; t < 32; ++t) {
            __builtin_memset(a, 0, sizeof(a));
            for(int i = 0; i < 4; ++i) {
                u8 init[] = {t % 14, i == 0, 14, 0, (t & 1) | ((t & 2) << 6),
                    i == 3 ? 1 + (t & 1) : 0, 100, 0, 19, 2,
                    i == 1 ? 0 : (t & 4 ? 255 : 1 << (t % 8)), 5,
                    10, 2, 0, 0, 1, 2, 3, 67, 4, 5, 6, 49};
                float pos[] = {i == 1 && t % 2 ? 700 : 330, 20, t == 4 ? -1 : 5,
                               1, 1.5f, -0.5f, 0, 0};
                __builtin_memcpy(a[i], init, 24);
                __builtin_memcpy(a[i]+24, pos, 32);
            }
            __builtin_memcpy(b, a, sizeof(a));
            anchors = shots = np = 0;
            CHECK(!dotr_model_shots_begin(&old));
            CHECK(refs[form](a, 4) == 1);
            CHECK(!dotr_model_shots_end(&old));
            CHECK(shots == anchors && shots <= 1);
            shots = 0;
            CHECK(!dotr_flare_begin(&frame, fans, 4, &sink));
            CHECK(dotr_flare_begin(&frame, fans, 4, &sink) == -EBUSY);
            CHECK(!dotr_flare_finish(&frame, dotr_battle_flare_draw(b, 4)));
            CHECK(!__builtin_memcmp(a, b, sizeof(a)) && shots == anchors);
            compare();
        }
    }
    b[3][0] = 11;
    CHECK(!dotr_flare_begin(&frame, NULL, 0, &sink));
    CHECK(dotr_flare_finish(&frame, dotr_battle_flare_draw(b[3], 1)) == -ENOSPC && !frame.count);
    reject = 1;
    CHECK(!dotr_flare_begin(&frame, fans, 4, &sink));
    CHECK(dotr_flare_finish(&frame, dotr_battle_flare_draw(b[3], 1)) == -EIO && !frame.count);
    CHECK(!dotr_flare_begin(&frame, fans, 4, &sink));
    CHECK(dotr_battle_flare_draw(NULL, 0) == 1);
    CHECK(dotr_battle_flare_draw(NULL, 0) == -EALREADY);
    CHECK(dotr_flare_finish(&frame, 1) == -EALREADY);
    return flare_result();
}
