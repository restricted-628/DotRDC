#ifndef DOTR_TEST_LEGACY_SCREEN_H
#define DOTR_TEST_LEGACY_SCREEN_H
/* Exercise the packet/scanout adapter deliberately in diagnostics.
 * The game's boot and presentation paths never select this adapter. */
#include "common.h"
#include "dreamcast/scanout.h"
static inline int dotr_test_init_display(void) {
    SzFile_Init();
    if (RhBase_Init(0, 0xA, 0x31, 0x600000, 0x780000, 0x180000, 0x4000000) == 0) {
        return 0;
    }
    RhBase_SetClearColorEx(0, 0, 0, 0);
    SzGame_ClearGsMem(0xA, 0, 0, 0, 0x400, 0x400);
    SzText_Init();
    SzPad_Init();
    return 1;
}
static inline void dotr_test_scanout(int dim) {
    int w,h,base,format;
    RhBase_GetScreenSize(&w,&h);
    RhBase_GetBufferFormatEx(0,&base,&format,NULL);
    dotr_set_scanout(w,h,base,format,dim ? 0x7f : 0xff);
}
#endif
