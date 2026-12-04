/* SH-4 fixture: resident view accessor and the real eight-slot request scan. */
#include "common.h"
s32 views[1];
_Alignas(16) u8 test_camera_requests[8][0x30];
static volatile unsigned cases, failures;
static void check(int ok) { ++cases; failures += !ok; }
__attribute__((noinline)) int dotr_view_result(void) { return failures != 0; }
int main(void) {
    struct { Vec4f padding[2]; Vec4f position, cp; } camera = {0};
    check(SzView_GetSP(0) == NULL);
    check(DOTR_VIEW_CP(Vec4f,0) == NULL);
    views[0] = (s32)&camera;
    check(SzView_GetSP(-1) == NULL && SzView_GetSP(1) == NULL);
    check(SzView_GetSP(0) == &camera.position);
    check(DOTR_VIEW_CP(Vec4f,-1) == NULL && DOTR_VIEW_CP(f32,1) == NULL);
    check(DOTR_VIEW_CP(Vec4f,0) == &camera.cp);
    check(SzView_GetCP(0) == (s32)&camera.cp);
    camera.cp = (Vec4f){7,9,-11,1};
    Vec4f cp = *DOTR_VIEW_CP(Vec4f,0);
    check(cp.x==7 && cp.y==9 && cp.z==-11 && cp.w==1);
    DOTR_VIEW_CP(f32,0)[2] = 33;
    check(camera.cp.z==33 && camera.position.z==0);
    camera.position = (Vec4f){3, -4, 5, 1};
    Vec4f copy = *SzView_GetSP(0);
    check(copy.x == 3 && copy.y == -4 && copy.z == 5 && copy.w == 1);
    SzView_GetSP(0)->z = 17;
    check(camera.position.z == 17);
    for (int i = 0; i < 8; ++i) {
        u8 *p = test_camera_requests[i];
        p[0] = 0x55; p[1] = 0x80; p[2] = i; p[3] = i % 2;
        check(SzView_InqRequest(i, i % 2) == p);
        check(SzView_InqRequest(i, 1 - i % 2) == NULL);
        check(SzView_PauseRequest(i, -1, 1) == 1 && p[1] == 0x81);
    }
    check(SzView_InqRequest(-1, 1) == test_camera_requests[1]);
    check(SzView_PauseRequest(-1, 1, 0) == 1);
    check(SzView_FreeRequest(-1, 0) == 1);
    for (int i = 0; i < 8; ++i) {
        u8 *p = test_camera_requests[i];
        check(p[0] == (0x54 | (i % 2)) && p[1] == (0x81 - (i % 2)));
        check(SzView_InqRequest(i, -1) == ((i % 2) ? p : NULL));
    }
    check(SzView_FreeRequest(-1, -1) == 1 && SzView_FreeRequest(-1, -1) == 0);
    return dotr_view_result();
}
