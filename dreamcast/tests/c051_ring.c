/* Actual C051 entries and resident packet helpers. Observe (do not render)
 * the quads passed to projection, alternating accepted and clipped results. */
#include "../../src/mod/c051.c"

static volatile unsigned failures, cases;
static int segment, projections, sorts, alphas, textures;
static void *packet, *matrix;
static f32 *depth_field;
static int tex_cookie, ot_cookie;

static int wave(int a) {
    a %= 360;
    if (a < 0) a += 360;
    if (a <= 90) return a;
    if (a <= 270) return 180 - a;
    return a - 360;
}

s32 ExAssignAlpha(void *p, s64 value) {
    ++alphas;
    failures += p != packet || value != ((s64)0x80 << 32 | 0x48);
    return 0;
}
s32 ExAssignTexture(void *p, void *texture, s32 mode) {
    ++textures;
    failures += p != packet || (s32)texture != tex_cookie || mode != 0;
    return 0;
}
s32 Ex3d_RotTransPersAuto(void *points, void *work, void *mat, void *p, f32 *depth) {
    Vec4f *v = points;
    failures += work != (void *)SCRATCHPAD_ADDR || mat != matrix || p != packet || depth != depth_field;
    for (int i = 0; i < 4; ++i) {
        int a = segment ? ((i & 1) ? 125 : -45) : -15 * projections + (i & 1) * 15;
        int radius = !segment && i < 2 ? 14 : 4;
        failures += v[i].x != radius * wave(a + 90) || v[i].z != radius * wave(a)
                    || v[i].y != (i < 2 ? 7 : 0);
    }
    *depth = (f32)(27 + projections);
    return (++projections & 1);
}
void ExSortPrim(void *p, s32 ot, s32 z) {
    failures += p != packet || ot != ot_cookie || z != 26 + projections || !(projections & 1);
    ++sorts;
}

#define EXERCISE(suffix, is_segment) do { \
    static Ctx_c051_##suffix g; static Fx_c051_##suffix o; static Pkt_c051_##suffix p; \
    segment = is_segment; projections = sorts = alphas = textures = 0; \
    packet = &p; matrix = g.mat; depth_field = &g.depth; \
    g.ot = ot_cookie = 9; g.tex = tex_cookie = 0x4488; \
    for (int i = 0; i <= 90; ++i) { f32 f = i; __builtin_memcpy(g.tab + i * 4, &f, 4); } \
    for (int i = 0; i < 4; ++i) { o.col[i] = 0x80 + i; o.col2[i] = 0xf1 - i; } \
    o.r = 4; o.h = 7; o.a0 = -45; o.a1 = 125; \
    func_##suffix##_c051(&g,&o,&p,0); \
    failures += alphas != 1 || textures != 1 || p.flags != 0x834 || p.size != 12 || \
                p.regs != (((u64)0x4214 << 32) | 0x21421421) || p.pad != 0; \
    for (int i = 0; i < 4; ++i) { \
        const u8 *c = i < 2 ? o.col : o.col2; \
        failures += p.v[i].c.r != c[0] || p.v[i].c.g != c[1] || p.v[i].c.b != c[2] || \
                    p.v[i].c.a != c[3] || p.v[i].c.q != 1; \
    } \
    func_##suffix##_c051(&g,&o,&p,1); \
    failures += projections != (segment ? 1 : 24) || sorts != (segment ? 1 : 12); \
    ++cases; \
} while (0)

__attribute__((noinline)) int dotr_ring_result(void) { return failures != 0; }
int main(void) {
    EXERCISE(01E00950, 0);
    EXERCISE(01E00C50, 1);
    return dotr_ring_result();
}
