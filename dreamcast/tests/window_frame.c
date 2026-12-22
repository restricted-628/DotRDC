/* SH-4 guest: exercise the recovered frame entry and its unmodified sorter.
   The host checks the resulting register stream against the original NTSC-U ELF. */
#include "common.h"

static const struct {
    int color, icons, style, x, y, cols, rows;
    s64 bright;
} inputs[] = {
    {  0,   -1, 11,  20, 30, -110, -170, 1 }, /* map-editor outer frame */
    { 13,   -1,  5,  41, 35,  -84,  -16, 1 }, /* first map-editor row */
    {  1, 0x37,  0, -13, -9,   37,   13, 0 }, /* tiled frame; two icon nibbles */
    { -1,   -1,  4,  10, 15,    0,    0, 1 }, /* no fill or edge spans */
    { 14,   -1,  4,  10, 15,  -71,  -41, 1 }, /* odd gradient extent */
    { -1,    0,  4, -24, 17,  -71,    2, 0 }, /* mixed units, icon zero */
};

/* The register payloads are distinct per simulated texture binding. */
static _Alignas(16) u64 textures[16][12];
static unsigned unexpected_zbuf_queries;
void RhBase_GetZBufInfo(void *out) { (void)out; ++unexpected_zbuf_queries; }

struct Capture {
    u64 guard[2];
    u64 words[512];
    u32 bytes, unexpected_zbuf;
    u32 reserved[2];
};
static _Alignas(16) struct Capture captures[sizeof(inputs) / sizeof(inputs[0])];
_Static_assert(sizeof(struct Capture) == 4128, "host dump layout");

__attribute__((noinline)) int dotr_window_frame_result(void) { return 0; }
int main(void) {
    const u32 z = 0x12abcd;
    __builtin_memcpy(duelState.b + 0xc58, &z, 4);
    for (unsigned i = 0; i < 16; ++i) {
        void *ptr = textures[i];
        textures[i][6] = 0x60f00000u + i;
        textures[i][8] = 0x14000000u + i;
        __builtin_memcpy(duelState.b + 0x6a0 + 4*i, &ptr, 4);
    }
    for (unsigned i = 0; i < sizeof(inputs)/sizeof(inputs[0]); ++i) {
        struct Capture *c = &captures[i];
        __builtin_memset(c, 0x69, sizeof(*c));
        s32 start = (s32)c->words;
        s32 end = lSzDuel_DrawWindow_Frame_Pipe(start, inputs[i].color,
            inputs[i].icons, inputs[i].style, inputs[i].x, inputs[i].y,
            inputs[i].cols, inputs[i].rows, inputs[i].bright);
        c->bytes = end - start;
        c->unexpected_zbuf = unexpected_zbuf_queries;
    }
#ifdef DOTR_WINDOW_DISC
    extern const u8 frame_expected[], frame_mask[];
    extern int printf(const char *, ...);
    const u8 *bytes = (const u8 *)captures;
    unsigned failures = 0;
    for (unsigned i = 0; i < sizeof(captures); ++i)
        failures += ((bytes[i] ^ frame_expected[i]) & frame_mask[i]) != 0;
    printf("DOTR duel-windows %s frames=6 packets=56 failures=%u\n",
           failures ? "FAIL" : "PASS", failures);
    return failures != 0;
#else
    return dotr_window_frame_result();
#endif
}
