/* The generated include is the actual b066 gray sprite, not a test copy. */
#include "common.h"
#include "dreamcast/model_snapshot.h"
#include "b066_gray.inc"
#include "dreamcast/model_shot_view.h"
#include "b848_camera.inc"

static u32 stream[5];
static u64 tex0, tex1;
static unsigned step, registrations;
static volatile unsigned failures;
extern void *dotr_test_b705_backdrop(void *);
Cam_b848_01E02190 D_01E04480_b848;
s32 D_01E04510_b848 = 64;

s32 RhView_GetCurView(void *out) {
    failures += step++ != 0 || out != &D_01E04480_b848;
    dotr_model_shot_view_t *saved = out;
    saved->matrix[5] = 2.0f;
    saved->target[1] = 3.0f;
    saved->eye[2] = -17.0f;
    saved->controls[11] = 0x12345678;
    return 0;
}
s32 RhView_Modify(void *view) {
    Cam_b848_01E02190 *c = view;
    failures += c->matrix[5] != 2.0f || c->controls[11] != 0x12345678;
    failures += ((uintptr_t)c & 15u) != 0;
    if (step == 1) {
        failures += c == &D_01E04480_b848;
        failures += c->target[0] != 0 || c->target[1] != 50 || c->target[2] != 0 || c->target[3] != 1;
        failures += c->eye[0] != 0 || c->eye[1] != 0 || c->eye[3] != 1;
        union { float f; uint32_t bits; } z = { .f = c->eye[2] };
        uint32_t expected = 0xc2800000;
        if (D_01E04510_b848 == 0)
            expected = 0x80000000;
        if (D_01E04510_b848 == INT32_MIN)
            expected = 0x4f000000;
        failures += z.bits != expected;
        c->matrix[5] = -5.0f;
    } else {
        failures += step != 3 || c != &D_01E04480_b848 || c->target[1] != 3.0f || c->eye[2] != -17.0f;
    }
    ++step;
    return 0;
}
s32 RhView_SendViewParameters(s32 cursor) {
    failures += (step != 2 && step != 4) || cursor != (s32)&stream[step == 2 ? 0 : 1];
    ++step;
    return cursor + sizeof(stream[0]);
}

void *RhBase_MaskFBuffer(void *p, u32 mask) {
    failures += (step != 0 && step != 4) || p != &stream[step == 0 ? 0 : 2];
    failures += mask != (step == 0 ? 0xff000000u : 0);
    ++step;
    return (u32 *)p + 1;
}
s64 ExGetAlphaVal(s32 mode) {
    failures += step++ != 1 || mode != 3;
    return 0x1020304050607080LL;
}
s32 ExAssignAlpha(void *packet, s64 value) {
    failures += step++ != 2 || !packet || value != 0x1020304050607080LL;
    return 0;
}
s32 ExSortPrim_Pipe(s32 cursor, s32 packet, s32 ot, s32 depth) {
    Pkt_b066_01E03BE0 *p = (void *)packet;
    failures += step++ != 3 || (void *)cursor != &stream[1] || ot || depth;
    failures += p->h.tag != 3 || p->h.count != 6 || p->h.regs != 0x441;
    failures += p->r != 128 || p->g != 128 || p->b != 128 || p->a != 255;
    failures += p->x0 != 0x6bf8 || p->y0 != 0x71f8 || p->x1 != 0x93f8 || p->y1 != 0x8df8;
    return (s32)&stream[2];
}
void SzEffect_ModelShotTextureWithFunc(s32 size, s32 t0, s32 t1, s32 pre, s32 post) {
    failures += size != 1 || t0 != (s32)&tex0 || t1 != (s32)&tex1 || pre != 0;
    failures += (DotrModelPacketHook)post != func_01E03BE0_b066;
    step = 0;
    failures += ((DotrModelPacketHook)post)(stream) != &stream[3];
    failures += step != 5;
    ++registrations;
}
s32 SzEffect_ModelShotTextureWithFunc2(s32 unit, s32 size, s32 t0, s32 t1, s32 pre, s32 post) {
    failures += unit != 0x20a;
    if (pre) {
        failures += size != 1 || t0 != (s32)&tex0 || t1 != (s32)&tex1;
        step = 0;
        s32 next = ((s32 (*)(s32))pre)((s32)stream);
        failures += ((DotrModelPacketHook)post)((void *)next) != &stream[2] || step != 5;
        ++registrations;
        return 1;
    }
    SzEffect_ModelShotTextureWithFunc(size, t0, t1, pre, post);
    return 1;
}
__attribute__((noinline)) int dotr_model_post_result(void) { return failures != 0; }
int main(void) {
    dotr_model_post_shot(1, &tex0, &tex1, func_01E03BE0_b066);
    failures += dotr_unit_model_post_shot(0x20a, 1, &tex0, &tex1, func_01E03BE0_b066) != 1;
    failures += dotr_unit_model_hooks(0x20a, 1, &tex0, &tex1, func_01E02190_b848, func_01E02240_b848) != 1;
    failures += registrations != 3;
    const int32_t edge_distances[] = {0, INT32_MIN};
    for (unsigned i = 0; i < sizeof(edge_distances) / sizeof(edge_distances[0]); ++i) {
        D_01E04510_b848 = edge_distances[i];
        step = 0;
        s32 next = func_01E02190_b848((s32)stream);
        failures += func_01E02240_b848((void *)next) != &stream[2] || step != 5;
    }
    step = 0;
    failures += dotr_test_b705_backdrop(stream) != &stream[3];
    failures += step != 5;
    return dotr_model_post_result();
}
