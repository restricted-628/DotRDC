#include "common.h"

static volatile unsigned cases, failures;
static u8 visits[7][7], players[2];

u8 SzDuel_GetPlayer(s32 side) { return players[side]; }

void SzDuel_SetMapColor(s32 x, s32 z, s32 value, s32 color, s32 blink) {
    const u8 *rgba = (const u8 *)color;
    if ((u32)x >= 7 || (u32)z >= 7) { ++failures; return; }
    ++visits[x][z];
    failures += value != 0 || blink != 1 || rgba[0] != 192 ||
                rgba[1] != 0 || rgba[2] != 192 || rgba[3] != 128;
}

__attribute__((noinline)) int dotr_practice_result(void) { return failures != 0; }
int main(void) {
    struct { u8 pad[0x162]; u16 timer; } ctl = {{0},0};
    const u8 ids[] = {0,31,32,99,100,255};
    for (int x=0; x<7; ++x) for (int z=0; z<7; ++z) {
        for (int tick=0; tick<3; ++tick) {
            __builtin_memset(visits, 0, sizeof(visits));
            TaTuto_DrawTrapArea(&ctl, 2, x, z);
            for (int i=0; i<7; ++i) for (int j=0; j<7; ++j) {
                int near = (i==x && (j==z || j==z-1 || j==z+1)) ||
                           (j==z && (i==x-1 || i==x+1));
                failures += visits[i][j] != (near && tick!=1);
            }
            failures += ctl.timer != (tick+1)%3;
            ++cases;
        }
    }
    for (unsigned i=0; i<sizeof(ids); ++i) {
        players[i%2] = ids[i];
        failures += TaTuto_IsTuto(i%2) != (ids[i]>=32 && ids[i]<100);
        ++cases;
    }
    return dotr_practice_result();
}
