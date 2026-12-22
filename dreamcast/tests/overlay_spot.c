/* Exercise the original B540 entry with observable endpoints. The reference
 * deliberately evaluates all three points separately for every triangle. */
#include "mod/b540.c"

static unsigned checks, errors, projected, cosines, sines, clip, used, expected;
static struct { u64 xyz[3]; unsigned key; } events[128];
#define CHECK(x) do { ++checks; if (!(x)) ++errors; } while (0)

/* Distinguish the sampled start from the explicitly closed seam. */
f32 RhMath_Cos(f32 a) { ++cosines; return 0.75f - a * 0.125f; }
f32 RhMath_Sin(f32 a) { ++sines; return a * 0.25f + 0.125f; }
s32 ExAssignAlpha(void *packet, s64 alpha) { (void)packet; (void)alpha; return 0; }

s32 Ex3d_RotTransPers(void *point, void *view, void *out, f32 *w) {
    Vec4f *p = point;
    u32 x = (u32)(1024 + p->x * 16), y = (u32)(1024 + p->y * 16);
    u32 z = (u32)(4096 + p->z + p->x);
    u64 xyz = x | ((u64)y << 16) | ((u64)z << 32);
    (void)view;
    ++projected;
    if ((clip == 1 && !p->x && !p->y) || (clip == 2 && x % 3 == 1))
        return 0;
    __builtin_memcpy(out, &xyz, 7);
    *w = 512.25f + p->x * 5.0f + p->y;
    return 1;
}

void ExSortPrim(void *raw, s32 list, s32 key) {
    Pkt_b540_01E00250 *p = raw;
    CHECK(list == 7 && used < expected);
    if (used >= expected) return;
    CHECK((u32)key == events[used].key);
    for (unsigned k = 0; k < 3; ++k) {
        CHECK(!__builtin_memcmp(&p->v[k].xyz, &events[used].xyz[k], 7));
        CHECK(p->v[k].r == 73 && p->v[k].g == 117 && p->v[k].b == 31);
        CHECK(p->v[k].a == (k ? 0 : 94) && p->v[k].q == 1.0f);
    }
    ++used;
}

static void reference(Disc_b540_01E00250 d) {
    expected = used = 0;
    for (int i = 0; i < d.count; ++i) {
        f32 step = 6.2831855f / d.count, a = step * i, b = step * (i+1);
        Vec4f pt[3] = {{0,0,0,1}, {d.radius * RhMath_Cos(a), d.radius * RhMath_Sin(a),0,1},
            {d.radius,0,0,1}};
        if (i+1 != d.count) {
            pt[2].x = d.radius * RhMath_Cos(b); pt[2].y = d.radius * RhMath_Sin(b);
        }
        unsigned visible = 0;
        u64 xyz[3] = {0}; f32 w[3];
        for (unsigned k=0;k<3;++k) {
            pt[k].z = 0.1f * d.height;
            visible |= Ex3d_RotTransPers(pt+k, NULL, xyz+k, w+k) << k;
        }
        if (visible != 7) continue;
        unsigned key;
        if (d.flags & 0x80000) {
            key = 0;
            for (unsigned k=0;k<3;++k) xyz[k] |= (u64)0xffffff << 32;
        } else if (d.flags & 0x40000) key = 0xffffff;
        else key = (u32)((w[0]+w[1]+w[2])/3.0f);
        for (int repeat=0;repeat<1+!!(d.flags & 0x10000000);++repeat) {
            __builtin_memcpy(events[expected].xyz, xyz, sizeof(xyz));
            events[expected++].key = key;
        }
    }
}

__attribute__((noinline)) void dotr_spot_result(void) { __asm__ volatile(""); }
int main(void) {
    const int counts[] = {-1,0,1,2,7,32};
    Cam_b540_01E00250 cam = {0};
    for (clip=0;clip<3;++clip) for (unsigned c=0;c<6;++c) for (unsigned f=0;f<8;++f) {
        unsigned flags = ((f&3)<<18) | ((f>>2)<<28) | 0x400;
        Disc_b540_01E00250 d = {.r=73,.g=117,.b=31,.a=94,.height=37,.radius=12,
                                 .count=counts[c],.flags=flags};
        reference(d);
        projected = cosines = sines = 0;
        CHECK(func_01E00250_b540(7,&d,&cam) == 0);
        CHECK(used == expected && (u32)d.flags == flags);
#ifndef DOTR_TEST_ORIGINAL_SPOT
        CHECK(projected == (d.count > 0 ? (unsigned)d.count+2 : 0));
        CHECK(cosines == (unsigned)(d.count > 0 ? d.count : 0) && sines == cosines);
#else
        CHECK(projected == (d.count > 0 ? 3u*d.count : 0));
        CHECK(cosines == (d.count > 0 ? 2u*d.count-1 : 0) && sines == cosines);
#endif
    }
    dotr_spot_result();
    return errors != 0;
}
