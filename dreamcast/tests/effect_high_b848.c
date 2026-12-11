/* Runs the actual b848 sprite shot and both original camera callbacks.
   Observe the synchronous model/camera and projection/OT boundaries. */
#include "mod/b848.c"

static volatile unsigned failures, shots, step;
static s32 want, packet[3];
static u8 ot_byte, *saved;
_Alignas(16) dotr_overlay_projection_work_t dotr_overlay_projection_work;
#define CHECK(x) do { if (!(x)) ++failures; } while (0)

s32 RhView_GetCurView(void *dst) {
    CHECK(step++ == 0 && dst == (void *)&D_01E04480_b848);
    saved = dst;
    for (unsigned i = 0; i < sizeof(Cam_b848_01E02190); ++i)
        saved[i] = (u8)(i + shots);
    return 1;
}
s32 RhView_Modify(void *view) {
    Cam_b848_01E02190 *cam = view;
    if (step == 1) {
        CHECK((void *)cam != saved && cam->target[1] == 50.0f && cam->eye[2] == (want ? -want : 1));
        CHECK(((u8 *)cam->controls)[47] == (u8)(143 + shots));
    } else {
        CHECK(step == 3 && (void *)cam == saved);
        for (unsigned i = 0; i < sizeof(*cam); ++i) CHECK(saved[i] == (u8)(i + shots));
    }
    ++step;
    return 1;
}
s32 RhView_SendViewParameters(s32 p) {
    CHECK((step == 2 && p == (s32)packet) || (step == 4 && p == (s32)(packet + 1)));
    ++step;
    return p + sizeof(*packet);
}
s32 SzEffect_ModelShotTextureWithFunc2(s32 image, s32 size, s32 t0, s32 t1, s32 pre, s32 post) {
    CHECK(image == want && size == 1 && t0 != t1 && t0 && t1);
    CHECK(D_01E04510_b848 == (want ? want : -1));
    CHECK((s32)func_01E02190_b848 == pre && (s32)func_01E02240_b848 == post);
    s32 next = ((s32 (*)(s32))pre)((s32)packet);
    CHECK(((void *(*)(void *))post)((void *)next) == packet + 2);
    CHECK(step == 5);
    return 1;
}
s32 LkCheckFlag(s32 flags, s32 bit) { return (flags >> bit) & 1; }
s32 ExAssignAlpha(void *p, s64 alpha) { (void)p; (void)alpha; return 1; }
s32 ExAssignClamp(void *p, s64 clamp) { (void)p; (void)clamp; return 1; }
void ExFlushTexture(void) {}
u8 *ExGetMyOT(void) { return &ot_byte; }
s32 ExSetAnchor(void) { return 7; }
void ExSortAnchor(s32 a, s32 o, s32 z) { (void)a; (void)o; (void)z; }
void ExSortPrim(void *p, s32 o, s32 z) { (void)p; (void)o; (void)z; CHECK(0); }
s32 Ex3d_RotTransPersAutoCalcQ(void *points, void *scratch, void *matrix, void *prim, f32 *z) {
    Quad_b848_01E01DD0 *q = points;
    (void)matrix; (void)prim; (void)z;
    CHECK(scratch == dotr_overlay_projection_work);
    for (unsigned i = 0; i < 4; ++i) {
        CHECK(q->v[i].x == (i & 1 ? 0.64f : -0.64f) && q->v[i].y == 3.0f);
        CHECK(q->v[i].z == (i & 2 ? 0.48f : -0.48f) && q->v[i].w == 0.0f);
    }
    return 0; /* sprite clipped: no downstream rasterization in this fixture */
}

__attribute__((noinline)) int b848_result(void) { return failures != 0; }
int main(void) {
    Spr_b848_01E01DD0 s = {0};
    Cam_b848_01E01DD0 cam = {0};
    CHECK(sizeof(D_01E04480_b848) == 0x90 && !((u32)&D_01E04480_b848 & 15));
    CHECK(sizeof(D_01E04510_b848) == 4 && D_01E04510_b848 == 0);
    for (s32 i = 0; i < 3; ++i) {
        s.w = 2; s.h = 3; want = s.image = i == 1 ? 0 : 64 + i;
        step = 0;
        CHECK(func_01E01DD0_b848(0, &s, &cam) == 0);
        CHECK(step == 5);
        ++shots;
    }
    return b848_result();
}
