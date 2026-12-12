/* Supply two controlled camera stack entries. No display or packet owner. */
#include "../../src/render/rhview.c"
#include "retained_model_draw.h"
#include "dreamcast/matrix_math.h"

static volatile unsigned checks, failures;
#define CHECK(condition) do { ++checks; if(!(condition)) ++failures; } while(0)

float RhBase_GetAspectY(s32 *unused) { return 0.5f; }

static int close_float(float a, float b) {
    return __builtin_fabsf(a - b) < 0.0001f;
}

static void check_camera(int i) {
    viewStackIndex = i;
    Entry_0020DDB0 *entry = &viewStack[i];
    *entry = (Entry_0020DDB0){
        .centerX = 320 + i * 12, .centerY = 224 - i * 8,
        .unk158 = 1, .unk15C = 1.5f, .unk160 = 320,
        .width = 640, .height = 448, .unk16C = 1, .farZ = 100,
        .range = 10, .unk178 = 90, .unk17C = -10, .nearZ = 20, .r = 12, .a = 128,
    };
    /* Rotated camera with translation. Poison the old screen matrix. */
    float camera[16] = {0,1,0,0, -1,0,0,0, 0,0,1,0, 2,-3,5,1};
    __builtin_memcpy(entry->pad0 + 64, camera, sizeof(camera));
    __builtin_memset(entry->pad0 + 128, 0xff, 64);
    dotr_model_view_t v;
    dotr_card_lens_t lens;
    CHECK(dotr_rhview_card_lens(&lens));
    CHECK(lens.fx == 320 && lens.fy == 240);
    CHECK(lens.x == entry->centerX && lens.y == entry->centerY + 16);
    CHECK(dotr_rhview_capture_model_view(&v));
    CHECK(v.base_fog.depth[0] == 10 && v.base_fog.depth[1] == 90);
    CHECK(v.base_fog.height[0] == -10 && v.base_fog.height[1] == 20);
    CHECK(v.base_fog_rgba[0] == 12 && v.base_fog_rgba[3] == 128);
    CHECK(dotr_rhview_capture_practice(&v) == !i);
    for(int y = -10; y <= 10; ++y) {
        const float world[] = {4, y, 15, 1};
        float view[4], projected[4], height = 0;
        float projection[16];
        __builtin_memcpy(projection, v.view_to_screen, sizeof(projection));
        dotr_transform(camera, world, view);
        dotr_transform(projection, view, projected);
        for(int c = 0; c < 4; ++c)
            height += v.screen_to_world_y[c] * projected[c];
        CHECK(close_float(height, y));
        CHECK(projected[0] / projected[3] == entry->centerX + (2-y) * 16);
        CHECK(projected[1] / projected[3] == entry->centerY + 12);
        CHECK(projected[2] == 1 && projected[3] == 20);
    }
    dotr_model_view_t before = v;
    __builtin_memset(entry->pad0 + 64, 0, 64);
    CHECK(!dotr_rhview_capture_model_view(&v));
    CHECK(!__builtin_memcmp(&v, &before, sizeof(v)));
}

static void check_alpha(void) {
    const dotr_model_view_t v = {.width=640, .height=448, .far_depth=100, .base_fog.depth={2, 90}};
    const dotr_model_material_t m = {.ambient={7,8,9}, .diffuse={32,20,10}, .alpha=64};
    const dotr_model_influence_t joints[] = {{.joint=0,.weight=1024}, {.joint=1,.weight=3072}};
    retained_sample_t sample = {joints, 2, true, &m};
    float positions[2][16] = {{0}};
    const int depths[] = {0, 1, 3, 11, 90, 99, 100};
    for(int f = 0; f <= 1; ++f) {
        const retained_alpha_view_t a = retained_alpha_view(&v, f);
        const dotr_model_alpha_view_t ref = dotr_model_alpha_view(100, 2, 90, f, 1728, 1824);
        for(unsigned d = 0; d < sizeof(depths)/sizeof(*depths); ++d) {
            const float w = depths[d];
            for(int x = -2048; x <= 2048; x += 64) {
                const float px = (320 + x) * w, py = 224 * w + 1;
                positions[0][12] = px - 3;
                positions[1][12] = px + 1;
                positions[0][13] = positions[1][13] = py;
                positions[0][14] = positions[1][14] = 1;
                positions[0][15] = positions[1][15] = w;
                dotr_model_vertex_t result = {.q = -1};
                float p[] = {px, py, 1, w};
                dotr_model_alpha_vertex_t legacy;
                int expected = w && dotr_model_alpha_finish(&legacy, &ref, p, 0, 0);
                int ok = retained_model_alpha(&a, positions, 2, &sample, &result);
                CHECK(ok == expected);
                if(!ok || !expected) {
                    CHECK(result.q == -1);
                    continue;
                }
                CHECK(result.q == legacy.q && result.fog == legacy.fog);
                CHECK(__builtin_fabsf(result.screen[0] - (legacy.xy[0]/16.0f-1728)) < 0.063f);
                CHECK(__builtin_fabsf(result.screen[1] - (legacy.xy[1]/16.0f-1824)) < 0.063f);
                CHECK(result.rgba[0] == 23 && result.rgba[1] == 18 &&
                      result.rgba[2] == 14 && result.rgba[3] == 128);
            }
        }
    }
    retained_alpha_view_t a = retained_alpha_view(&v, false);
    dotr_model_vertex_t untouched = {.q = -1};
    CHECK(!retained_model_alpha(&a, positions, 1, &sample, &untouched) && untouched.q == -1);
}

__attribute__((noinline)) int viewport_result(void) { return failures != 0; }
int main(void) {
    check_camera(0);
    check_camera(1);
    check_alpha();
    return viewport_result();
}
