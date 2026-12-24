/* Game modes (the state machine above everything), the title screen, the debug menu, memory-card jobs (SzGame_*). */

#include "common.h"
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
#include "dreamcast/campaign_opening_mode.h"
#include "dreamcast/campaign_opening_after.h"
#include "dreamcast/campaign_continue_prompt.h"
#endif
#ifdef DOTR_DREAMCAST
#include <errno.h>
#include "dreamcast/scanout.h"
#include "dreamcast/model_frame.h"
#include "dreamcast/card_popup.h"
#include "dreamcast/title.h"
#include "dreamcast/loading.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/practice_mode.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "dreamcast/campaign_map_mode.h"
#endif
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
#include "dreamcast/practice_entry.h"
#include "dreamcast/game_clock.h"
#include "dreamcast/gallery_legacy.h"
#include "dreamcast/viewer_entry.h"
#include "dreamcast/viewer_models.h"
#ifdef DOTR_DREAMCAST_DECK_EDIT
#include "dreamcast/deck_entry.h"
#endif
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING) && defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
#include "../../dreamcast/graphics/campaign_opening_world.h"
#endif
extern void thd_pass(void);
#endif
#include "dreamcast/duel_player_panels.h"
#include "dreamcast/file_disc.h"
#include "dreamcast/movie.h"
#include "dreamcast/sound_transition.h"
#include "dreamcast/save_presentation.h"
#include "dreamcast/vmu_save_menu.h"
#include "dreamcast/vmu_load_menu.h"
#include "../../dreamcast/graphics/vmu_picker_layout.h"

extern int printf(const char *, ...);

static s32 lSzGame_PlayMovie(enum dotr_movie_id id, s32 arg1, s32 arg2, bool use_indexed_decoder);
static s32 lSzGame_PlayMovieNo(s32 movie, s32 arg1, s32 arg2, bool use_indexed_decoder);
#ifdef DOTR_DC_VMU_FILE_PICKER
static bool load_pending;
#endif
#endif

typedef struct Flags2C_001A6C80 {
    u8 low : 2;
    s8 mode : 2;
    u8 value : 2;
    u8 high : 2;
} Flags2C_001A6C80;

typedef struct Flags2D_001A6C80 {
    u8 first : 3;
    u8 second : 3;
    u8 high : 2;
} Flags2D_001A6C80;

typedef struct Flags2E_001A6C80 {
    u8 value : 3;
    u8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Flags2E_001A6C80;

/* Resets the game state (gameState) to its start values: frame speed, debug-menu items and their limits, options. */
void SzGame_Init(void) {
    s8 *data = (s8 *)&gameState;
    s32 i;
    s32 *p;

    RhMem_FillMemory((s8 *) &gameState, 0, 0x230);
    gameState = 0;
    D_00317254 = 0;
    FrameSpeed = 1;
    i = 0;
    p = (s32 *)data;
    do {
        p[0x138 / 4] = 0;
        p[0xA4 / 4] = 0;
        p[0x10 / 4] = 0;
        data[0x1CC + i] = 10;
        i++;
        p++;
    } while (i < 0x25);
    *(s32 *)(data + 0x14) = 2;
    *(s32 *)(data + 0xA8) = 0x38;
    *(s32 *)(data + 0x18) = 1;
    *(s32 *)(data + 0xAC) = 2;
    *(s32 *)(data + 0x1C) = 4;
    *(s32 *)(data + 0xB0) = 0x66;
    *(s32 *)(data + 0x144) = 0x64;
    *(s32 *)(data + 0x20) = 4;
    *(s32 *)(data + 0xB4) = 0x66;
    *(s32 *)(data + 0x148) = 0x64;
    *(s32 *)(data + 0x24) = 2;
    *(s32 *)(data + 0xB8) = 0xA;
    *(s32 *)(data + 0x28) = 1;
    *(s32 *)(data + 0xBC) = 2;
    *(s32 *)(data + 0x2C) = 3;
    *(s32 *)(data + 0xC0) = 0x2AB;
    *(s32 *)(data + 0x34) = 1;
    *(s32 *)(data + 0xC8) = 5;
    *(s32 *)(data + 0x38) = 1;
    *(s32 *)(data + 0xCC) = 3;
    *(s32 *)(data + 0x3C) = 2;
    *(s32 *)(data + 0xD0) = 0x64;
    *(s32 *)(data + 0x40) = 1;
    *(s32 *)(data + 0xD4) = 5;
    *(s32 *)(data + 0x54) = 4;
    *(s32 *)(data + 0xE8) = 0x2710;
    *(s32 *)(data + 0x5C) = 4;
    *(s32 *)(data + 0xF0) = 0x2710;
    *(s32 *)(data + 0x60) = 1;
    *(s32 *)(data + 0xF4) = 7;
    *(s32 *)(data + 0x64) = 1;
    *(s32 *)(data + 0xF8) = 2;
    *(s32 *)(data + 0x18C) = 1;
    *(s32 *)(data + 0x68) = 4;
    *(s32 *)(data + 0xFC) = 0x2710;
    *(s32 *)(data + 0x190) = 0x63;
    *(s32 *)(data + 0x6C) = 5;
    *(s32 *)(data + 0x100) = 0x186A0;
    *(s32 *)(data + 0x70) = 4;
    *(s32 *)(data + 0x104) = 0x10000;
    *(s8 *)(data + 0x1E4) = 0x10;
    *(s32 *)(data + 0x74) = 1;
    *(s32 *)(data + 0x108) = 2;
    *(s32 *)(data + 0x19C) = 1;
    *(s32 *)(data + 0x78) = 2;
    *(s32 *)(data + 0x10C) = 0x81;
    *(s32 *)(data + 0x1A0) = 0x80;
    *(s8 *)(data + 0x1E6) = 0x10;
    *(s32 *)(data + 0x7C) = 2;
    *(s32 *)(data + 0x110) = 0xD;
    *(s32 *)(data + 0x1A4) = 1;
    *(s32 *)(data + 0x80) = 1;
    *(s32 *)(data + 0x114) = 4;
    *(s32 *)(data + 0x1A8) = 3;
    *(s32 *)(data + 0x84) = 1;
    *(s32 *)(data + 0x118) = 4;
    *(s32 *)(data + 0x1AC) = 3;
    *(s32 *)(data + 0x88) = 1;
    *(s32 *)(data + 0x11C) = 2;
    *(s32 *)(data + 0x1B0) = 1;
    *(s32 *)(data + 0x8C) = 1;
    *(s32 *)(data + 0x120) = 2;
    *(s32 *)(data + 0x90) = 1;
    *(s32 *)(data + 0x124) = 2;
    *(s32 *)(data + 0x50) = 1;
    *(s32 *)(data + 0xE4) = 4;
    *(s32 *)(data + 0x94) = 2;
    *(s32 *)(data + 0x128) = 0x12;
    *(s8 *)(data + 0x21E) = -3;
    *(s8 *)(data + 0x21F) = -3;
    *(s8 *)(data + 0x220) = -3;
    *(s8 *)(data + 0x221) = 0;
    *(s8 *)(data + 0x1F1) = -3;
    *(s8 *)(data + 0x1F9) = 0;
    *(s8 *)(data + 0x222) = 0;
    *(s8 *)(data + 0x223) = 0;
    *(s8 *)(data + 0x22B) = *(s8 *)(data + 0x188);
    ((Flags2D_001A6C80 *)(data + 0x22D))->first = 0;
    *(s16 *)(data + 0x21C) = 0;
    ((Flags2D_001A6C80 *)(data + 0x22D))->second = 0;
    ((Flags2E_001A6C80 *)(data + 0x22E))->value = 0;
    ((Flags2E_001A6C80 *)(data + 0x22E))->bit3 = 0;
    ((Flags2E_001A6C80 *)(data + 0x22E))->bit5 = *(s8 *)(data + 0x18C);
    SzData_SetOption(0, 0, *(s32 *)(data + 0x1B8));
    SzData_SetOption(0, 1, *(s32 *)(data + 0x1B4));
    SzData_SetOption(0, 2, *(s32 *)(data + 0x19C));
    ((Flags2E_001A6C80 *)(data + 0x22E))->bit6 = 1;
    ((Flags2E_001A6C80 *)(data + 0x22E))->bit7 = 0;
    ((Flags2C_001A6C80 *)(data + 0x22C))->value = 0;
    ((Flags2E_001A6C80 *)(data + 0x22E))->bit4 = 0;
    *(s32 *)(data + 0xC) = 0;
    *(s8 *)(data + 0x229) = 0;
    *(s8 *)(data + 0x228) = 0;
    ((Flags2C_001A6C80 *)(data + 0x22C))->mode = 1;
    *(s32 *)(data + 0x204) = 0;
    *(s32 *)(data + 0x208) = 0;
    *(s8 *)(data + 0x20E) = 0;
    *(s8 *)(data + 0x20D) = 0;
    *(s8 *)(data + 0x20C) = 0;
    *(u8 *)(data + 0x20F) = 0x80;
    *(s32 *)(data + 0x214) = 0;
    *(s32 *)(data + 0x218) = 0;
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct DotrDigitEntry {
    int unknown_00;
    int words[4];
};
#ifdef DOTR_DREAMCAST
#define func_001FEAB0_b SzMsg_GetInfo
#define func_001FE880_b(x,y,words,flags) SzMsg_DrawGlass(x,y,(s32)(words),flags)
#define func_001FE750_b(slot,x,y,flags,draw) SzMsg_DrawX(slot,x,y,flags,(s32)(draw))
#define func_001FDFE0_b SzMsg_DrawRect_Pipe
#else
extern struct DotrDigitEntry *func_001FEAB0_b(int index);
extern void func_001FE880_b(int a0, int a1, int *words, int a3);
extern void func_001FE750_b(int a0, int a1, int a2, int a3, void (*draw)(void));
extern void func_001FDFE0_b(void);
#endif
struct DotrDigitView {
    unsigned char unknown_000[0x10];
    unsigned int count[37];
    int flag[37];
    unsigned int value[37];
    unsigned char radix[37];
    unsigned char unknown_1f1[0x32];
    unsigned char cursor;
    unsigned char unknown_224[9];
    unsigned char page : 3;
};
extern struct DotrDigitView D_00317250_1a6ff0;
extern unsigned char D_002BE660_1a6ff0[];
struct DotrDigitWords {
    float x, y, z, w;
};

/* Draws the debug menu: 20 items per page, each with its current value as digits. */
void SzGame_DrawMenu(void)
{
    struct DotrDigitView *view = &D_00317250_1a6ff0;
    int first;
    unsigned char *label;
    int words[4];
    int source[4];
    int slot;
    int digit;
    struct DotrDigitEntry *low;
    struct DotrDigitEntry *high;
    int i;
    unsigned int j;
    int label_id;
    int row;
    struct DotrDigitEntry *entry;
    int x;
    int scale;
    int y;
    unsigned char *walk;

    SzMsg_GetDefRect(source);
    *(struct DotrDigitWords *)words = *(struct DotrDigitWords *)source;
    low = func_001FEAB0_b(20);
    high = func_001FEAB0_b(21);
    first = D_00317250_1a6ff0.page * 20;
    SzMsg_Init(0, RhBase_GetUserGsAddress());
    label = &D_002BE660_1a6ff0[first];
    for (i = 0, walk = label; i < 20; i++, walk++) {
        if ((unsigned int)(first + i) < 29) {
            SzMsg_LoadFont(i, *walk + 284, i < 10 ? 0 : 320, (i % 10 + 2) * 22);
        }
    }
    SzMsg_LoadFont(i, 21, 0, 0);
    SzMsg_LoadFont(i + 1, 24, 0, 22);
    low->words[2] = 22;
    high->words[2] = 22;
    ExFlushTexture();
    for (row = 0, y = 0; row < 20; row++, label++, y += 22) {
        entry = func_001FEAB0_b(row);
        if ((unsigned int)(first + row) < 29) {
            label_id = *label;
            if (view->cursor == row) {
                words[2] = entry->words[2];
                if (view->flag[label_id] != 0) {
                    words[2] = (view->count[label_id] + 10) * 22;
                }
                func_001FE880_b(0, y, words, 0);
            }
            func_001FE750_b(row, 0, y, 0, func_001FDFE0_b);
            if (view->flag[label_id] != 0) {
                scale = 1;
                x = 220;
                for (j = 1; j < view->count[label_id]; j++) {
                    scale *= view->radix[label_id];
                }
                for (j = 0; j < view->count[label_id]; j++) {
                    digit = view->value[label_id] / scale % view->radix[label_id];
                    slot = 20;
                    if (digit < 10) {
                        low->words[0] = digit * 22;
                    } else {
                        slot++;
                        high->words[0] = (digit - 10) * 22;
                    }
                    func_001FE750_b(slot, x, y, 0, func_001FDFE0_b);
                    x += 22;
                    scale /= view->radix[label_id];
                }
            }
        }
        SzMsg_Free(row);
    }
}
#endif

typedef struct Flags_001A7380 {
    s8 reserved0 : 5;
    s8 enabled : 1;
    s8 reserved1 : 2;
} Flags_001A7380;

typedef struct Menu_001A7380 {
    u8 pad000[0xA4];
    u32 limits[37];
    u32 values[37];
    u8 pad1CC[0x38];
    s32 firstAddress;
    s32 secondAddress;
    u8 pad20C[0x14];
    s8 x;
    s8 y;
    u8 pad222;
    u8 selected;
    u8 pad224[7];
    s8 mode;
    u8 pad22C;
    u8 page;
    Flags_001A7380 flags;
} Menu_001A7380;

typedef struct File_001A7380 {
    u8 pad000[8];
    s32 size : 31;
    u32 flag : 1;
} File_001A7380;

extern u8 debugMenuItems[]; /* original: gSzGame_abMenu */
extern char D_002BE7D0[];
extern char D_002BE7D5[];
extern u8 debugMenuIndex;
extern u8 debugMenupage;

/* Runs the debug menu: moves the cursor and page, changes the selected item's value, and starts what it names. (original: SzGame_ActMenu) */
void SzGame_DEBUGMENU(void) {
#ifndef DOTR_DREAMCAST
    extern void func_0019B648();
#endif
    extern s32 SzGame_ActMemCardProc();
    Menu_001A7380 *menu;
    u32 selectionIndex;
    s32 high;
    s32 low;
    u32 limit;
    u32 offset;
    u32 *value;
    s32 item;
    u32 previous;
    char filename[128];

    menu = (Menu_001A7380 *) &gameState;
    selectionIndex = debugMenuIndex + (debugMenupage & 7) * 20;
    if (SzGame_ActMemCardProc() >= 0) {
        return;
    }
        if (selectionIndex >= 29) {
            selectionIndex = (menu->page & 7) * 20;
            menu->selected = 0;
        }
        item = debugMenuItems[selectionIndex];
        if (SzFade_GetRestCount(0) == 0) {
            SzGame_SetMode(menu->x, menu->y);
            SzFade_SetKillFlag(0);
            SzFade_Destroy(1);
            SzFade_Entry(1, 0, 1, 0, 60, 0);
            SzFade_SetKillFlag(1);
            SzFade_SetPauseFlag(1, 1);
            return;
        }
        if (SzPad_Check(0, 2, 0x5000) != 0) {
            s32 high;
            s32 low;
            low = menu->selected;
            high = 9;
            if ((u32) ((menu->page & 7) + 1) < 2) {
                high = 20;
            }
            if (SzPad_Check(0, 2, 0x1000) != 0) {
                menu->selected = (menu->selected + high - 1) % high;
            } else {
                menu->selected = (menu->selected + high + 1) % high;
            }
            if (menu->selected != low) {
                SzSound_PlaySE(0, 3);
            }
            return;
        }
        if (SzPad_Check(0, 2, 0xA000) != 0) {
            s32 high;
            high = menu->page & 7;
            if (SzPad_Check(0, 2, 0x8000) != 0) {
                menu->page = (menu->page & ~7) | (((menu->page & 7) + 1) & 1);
            } else {
                menu->page = (menu->page & ~7) | (((menu->page & 7) + 3) & 1);
            }
            if ((menu->page & 7) != high) {
                SzSound_PlaySE(0, 3);
            }
            return;
        }
        {
            offset = item * 4;
            limit = menu->limits[item];
            if (limit != 0) {
                previous = menu->values[item];
                value = &menu->values[item];
                switch (item) {
                case 3:
                case 4:
                    high = *value / 1000U;
                    low = *value % 1000U;
                    if (SzPad_Check(0, 2, 4) != 0) {
                        low = (low + limit - 1) % limit;
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        low = (low + limit + 1) % limit;
                    }
                    if (SzPad_Check(0, 2, 1) != 0) {
                        high = (high + 1) % 2;
                    }
                    if (SzPad_Check(0, 2, 2) != 0) {
                        high = (high + 3) % 2;
                    }
                    *value = low + high * 1000;
                    break;
                case 17:
                case 19:
                case 22:
                    high = *value / 100U;
                    low = *value % 100U;
                    if (SzPad_Check(0, 2, 4) != 0) {
                        low = (low + 99) % 100;
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        low = (low + 101) % 100;
                    }
                    if (SzPad_Check(0, 2, 1) != 0) {
                        high = (high + 99) % 100;
                    }
                    if (SzPad_Check(0, 2, 2) != 0) {
                        high = (high + 101) % 100;
                    }
                    *value = low + high * 100;
                    break;
                case 23:
                    high = *value / 1000U;
                    low = *value % 1000U;
                    if (SzPad_Check(0, 2, 4) != 0) {
                        low = (low + 999) % 1000;
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        low = (low + 1001) % 1000;
                    }
                    if (SzPad_Check(0, 2, 1) != 0) {
                        high = (high + 99) % 100;
                    }
                    if (SzPad_Check(0, 2, 2) != 0) {
                        high = (high + 101) % 100;
                    }
                    *value = low + high * 1000;
                    break;
                case 24: {
                    u32 packed;
                    packed = *value;
                    high = packed >> 8;
                    low = packed & 0xFF;
                    if (SzPad_Check(0, 2, 4) != 0) {
                        low = (low + 255) % 256;
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        low = (low + 257) % 256;
                    }
                    if (SzPad_Check(0, 2, 1) != 0) {
                        high = (high + 255) % 256;
                    }
                    if (SzPad_Check(0, 2, 2) != 0) {
                        high = (high + 257) % 256;
                    }
                    *value = low + (high << 8);
                    break;
                }
                case 26:
                    if (SzPad_Check(0, 2, 4) != 0) {
                        *value = (*value + limit - 1) % limit;
                        if (*value == 0) {
                            *value = limit - 1;
                        }
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        *value = (*value + limit + 1) % limit;
                        if (*value == 0) {
                            *value = 1;
                        }
                    }
                    break;
                case 27:
                    if (SzPad_Check(0, 2, 4) != 0) {
                        *value = (*value + limit - 1) % limit;
                        if (*value == 0) {
                            *value = 12;
                        }
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        *value = (*value + limit + 1) % limit;
                        if (*value == 0) {
                            *value = 1;
                        }
                    }
                    break;
                default:
                    if (SzPad_Check(0, 2, 4) != 0) {
                        *value = (*value + limit - 1) % limit;
                    }
                    if (SzPad_Check(0, 2, 8) != 0) {
                        *value = (*value + limit + 1) % limit;
                    }
                    break;
                }
                if (*value != previous) {
                    SzSound_PlaySE(0, 3);
                }
            }
            switch (item) {
            case 2:
            case 3:
            case 4:
            case 29:
            case 30:
                return;
            case 6:
                if (SzPad_Check(0, 0, 0x10) != 0) {
                    if ((s32) menu->values[1] < 22) {
                        high = menu->values[1] + 26;
                        if (menu->values[1] == 0) {
                            high = 17;
                        }
                        SzSound_PlaySE(0, 4);
                        SzData_SetupFromConstDeck(*(u32 *) (offset + (u32) menu + 0x138), high);
                        return;
                    } else {
                        SzSound_PlaySE(0, 6);
                        return;
                    }
                } else if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    SzGame_Push(item, 0);
                }
                return;
            case 10:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    SzGame_Push(item, 0);
                }
                return;
            case 13:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    *(u32 *) (offset + (u32) menu + 0x138) = 1;
                    SzGame_Push(item, 0);
                }
                return;
            case 15:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    *(u32 *) (offset + (u32) menu + 0x138) = 1;
                    SzGame_Push(item, 0);
                }
                return;
            case 17:
#ifdef DOTR_DREAMCAST
                /* The EE debug texture viewer loads into a fixed scratch
                 * address and binds GS textures there. No native viewer owns
                 * this mode. Reuse its normal refusal cue, without a read. */
                if (SzPad_Check(0, 0, 0xC0) != 0)
                    SzSound_PlaySE(0, 6);
#else
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    u8 *address;
                    u8 *directory;
                    File_001A7380 *loaded;
                    address = (u8 *) 0x04000000;
                    directory = SzFile_GetEnv((s32) D_002BE7D0);
                    low = menu->values[17] % 100U;
                    high = menu->values[17] / 100U;
                    menu->secondAddress = 0;
                    menu->firstAddress = 0;
                    func_0019B648(filename, D_002BE7D5, (s32) directory, low);
                    if ((loaded = (File_001A7380 *) SzFile_Read((s32) filename, (s32) address, -1)) != NULL) {
                        menu->firstAddress = 0x04000000;
                        RhText_BindAddress(menu->firstAddress);
                        address = (u8 *) 0x04000000 + ((loaded->size + 63) & ~63);
                    }
                    if (high != 0) {
                        func_0019B648(filename, D_002BE7D5, directory, high);
                        if (SzFile_Read((s32) filename, (s32) address, -1) != 0) {
                            menu->secondAddress = (s32) address;
                            RhText_BindAddress(menu->secondAddress);
                        }
                    }
                    if (menu->firstAddress != 0 || menu->secondAddress != 0) {
                        SzSound_PlaySE(0, 4);
                        SzGame_Push(item, 0);
                        return;
                    } else {
                        SzSound_PlaySE(0, 6);
                        return;
                    }
                }
#endif
                return;
            case 20:
                menu->mode = *(s8 *) &menu->values[20];
                return;
            case 21:
                menu->flags.enabled = *(s8 *) &menu->values[21];
                return;
            case 22:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlayBGM(menu->values[22], 1);
                    return;
                } else if (SzPad_Check(0, 0, 0x20) != 0) {
                    SzSound_StopBGM(0x100);
                    return;
                }
                return;
            case 23: {
                s32 channel;
                s32 sound;
                channel = menu->values[23] / 1000U;
                sound = menu->values[23] % 1000U;
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_TransferSEGrp(channel, sound, 1);
                }
                return;
            }
            case 24: {
                s32 channel;
                channel = menu->values[23] / 1000U;
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(channel, menu->values[24]);
                    return;
                } else if (SzPad_Check(0, 0, 0x20) != 0) {
                    SzSound_StopSE(channel, menu->values[24]);
                    return;
                }
                return;
            }
            case 25:
                if (SzPad_Check(0, 0, 0x10) != 0) {
                    if (menu->values[25] != 0) {
                        SD_SuspendSoundSystem(0);
                        SzSound_Init();
                    } else {
                        SD_StopAll();
                        SD_SuspendSoundSystem(1);
                        SzSound_Term();
                    }
                }
                SzData_SetOption(0, 2, menu->values[25]);
                return;
            case 26:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SD_BGMSetSourceLevel(menu->values[26], 0x80);
                    SzSound_PlaySE(0, 4);
                }
                return;
            case 27:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    s32 count;
                    s32 i;
                    count = menu->values[27];
                    i = 0;
                    do {
                        SzData_SetRankDirect(0, i, count);
                        SzData_SetRankDirect(1, i, count);
                        i++;
                    } while (i < 854);
                    SzSound_PlaySE(0, 4);
                }
                return;
            case 31:
                SzData_SetOption(0, 1, menu->values[31]);
                return;
            case 32:
                SzData_SetOption(0, 0, menu->values[32]);
                return;
            case 16:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
#ifdef DOTR_DREAMCAST
                    if (lSzGame_PlayMovieNo(*(u32 *) (offset + (u32) menu + 0x138), 1, 1, false) < 0)
                        printf("DotR: movie preview unavailable (%d)\n", errno);
#else
                    SzGame_PlayMovieNo(*(u32 *) (offset + (u32) menu + 0x138), 1, 1);
#endif
                }
                return;
            case 33:
#ifndef DOTR_NATIVE_TEXTURES
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    if (SzFile_InqRequestEx() == 0) {
                        SzText_LoadMerge(menu->values[33], 1);
                        SzSound_PlaySE(0, 4);
                        return;
                    } else {
                        SzSound_PlaySE(0, 6);
                        return;
                    }
                }
#endif
                return;
            case 34:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    SzGame_InitMemCardProc(0);
                }
                return;
            case 35:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    SzGame_InitMemCardProc(1);
                }
                return;
            default:
                if (SzPad_Check(0, 0, 0xC0) != 0) {
                    SzSound_PlaySE(0, 4);
                    SzGame_Push(item, 0);
                }
                return;
            }
        }
}

typedef struct {
    u8 padding[0x138];
    s32 entries[0x25];
} Table_001A82E0;

/* The value of debug-menu item `item` (0..36), or -1 for a bad item. */
s32 SzGame_GetMenuNum(s32 item) {
    Table_001A82E0 *table = (Table_001A82E0 *)&gameState;
    s32 result;

    if ((item < 0) || (item >= 0x25)) {
        result = -1;
    } else {
        result = table->entries[item];
    }
    return result;
}

typedef struct State_001A8320 {
    u8 padding[0x138];
    s32 values[0x25];
} State_001A8320;

/* Sets debug-menu item `item` to `value`. Returns 0 for a bad item. */
s32 SzGame_SetMenuNum(s32 item, s32 value) {
    State_001A8320 *state = (State_001A8320 *)&gameState;

    if ((item < 0) || (item >= 0x25)) {
        return 0;
    }
    state->values[item] = value;
    return 1;
}

#ifdef DOTR_DREAMCAST
void SzGame_PlayMovieNo(s32 movie, s32 arg1, s32 arg2) {
    if (lSzGame_PlayMovieNo(movie, arg1, arg2, true) < 0)
        printf("DotR: movie %d unavailable (%d)\n", movie, errno);
}

static s32 lSzGame_PlayMovieNo(s32 movie, s32 arg1, s32 arg2, bool use_indexed_decoder) {
    switch (movie) {
    case 0:
    case 1: return lSzGame_PlayMovie(DOTR_MOVIE_OPENING, arg1, arg2, use_indexed_decoder);
    case 2: return lSzGame_PlayMovie(DOTR_MOVIE_ENDING_A, arg1, arg2, use_indexed_decoder);
    case 3: return lSzGame_PlayMovie(DOTR_MOVIE_ENDING_C, arg1, arg2, use_indexed_decoder);
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Compatibility for callers of the original path API. Neither normal
 * mode selection nor the native player needs a Sony pathname. */
s32 SzGame_PlayMovie(u8 *path, s32 arg1, s32 arg2) {
    if (path) {
        const char *name = (const char *)path, *slash = __builtin_strrchr(name, '/');
        if (slash) name = slash + 1;
        for (int id = DOTR_MOVIE_OPENING; id <= DOTR_MOVIE_ENDING_C; ++id) {
            const char *file = dotr_movie_path(id);
            if (!__builtin_strcmp(name, __builtin_strrchr(file, '/') + 1))
                return lSzGame_PlayMovie(id, arg1, arg2, true);
        }
    }
    errno = EINVAL;
    return -1;
}

static s32 lSzGame_PlayMovie(enum dotr_movie_id id, s32 arg1, s32 arg2, bool use_indexed_decoder) {
    const int admission = dotr_file_movie_enter();
    if (admission < 0) {
        errno = -admission;
        return -1;
    }
    s32 result = -1;
    if (dotr_sound_movie_enter() == 0) {
        result = dotr_movie_play_id(id, arg1, arg2, use_indexed_decoder);
        const int movie_error = errno;
        dotr_sound_movie_leave();
        errno = movie_error;
    }
    dotr_file_movie_leave();
    return result;
}
#else
void SzGame_PlayMovieNo(s32 movie, s32 arg1, s32 arg2) {
    u8 *SzFile_GetEnv(u8 *);
    void func_0019B648(void *, void *, ...);
    u8 buf[128];

    func_0019B648(buf, D_002BE809, SzFile_GetEnv(D_002BE80F), movieFileNames[movie]);
    SzGame_PlayMovie(buf, arg1, arg2);
}

/* PS2 movie handoff. */
s32 SzGame_PlayMovie(u8 *path, s32 arg1, s32 arg2) {
    extern s32 movie_play();
    extern s32 SzModel_GetModelNo(s32);
    s32 i;
    s32 result;
    s32 flag = SzSound_IsStandby();

    while (SzFile_InqRequestEx() != 0) {
        SzFile_DoRequestS();
    }
    if (flag != 0) {
        SD_StopAll();
        SD_SuspendSoundSystem(1);
        SzSound_Term();
    }
    for (i = 0; i < 10; i++) {
        SzModel_Preset(i + 0x14, -1, SzModel_GetModelNo(i + 0x14));
    }
    RhBase_FlipBuffer();
    RhBase_ResetGsEnv(1);
    result = movie_play((s32)path, arg1, arg2);
    sceGsSyncV(0);
    RhBase_ResetGsEnv(0);
    SzGame_ClearGsMem(10, 0, 0, 0, 0x400, 0x400);
    if (flag != 0) {
        SD_SuspendSoundSystem(0);
        SzSound_Init();
    }
    return result;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
typedef union {
    u32 words[4];
    u64 halves[2];
    __int128 quad;
} Packet_001A8520;

/* Clears the GS frame buffer to colour (red, green, blue) through a DMA packet. */
void SzGame_ClearGsMem(s64 psm, s32 red, s32 green, s64 blue, s64 width, s64 height) {
#ifndef DOTR_DREAMCAST
    s32 sceGsSetDefDrawEnv(void *, s64, s64, s64, s64, s64);
    s32 sceGsSetDefClear(void *, s64, s64, s64, s64, s64, s32, s32, s64, s64, s64);
    void sceDmaSend(s32, void *);
#endif
    Packet_001A8520 packet[20]
#ifdef DOTR_DREAMCAST
        = {0} /* Register constructors set individual bits in these words. */
#endif
        ;
    s32 channel;
    u8 *cursor;

#ifndef DOTR_DREAMCAST
    channel = sceDmaGetChan(2);
#endif
    cursor = (u8 *)packet;
    *(u32 *)(cursor + 0) = 0x10000010;
    *(u32 *)(cursor + 4) = 0;
    *(u32 *)(cursor + 8) = 0;
    *(u32 *)(cursor + 12) = 0;
    *(u64 *)(cursor + 16) = 0x1000000000000008ULL;
    *(u64 *)(cursor + 24) = 0xE;
    cursor += 32;
    cursor += sceGsSetDefDrawEnv(cursor, (s16)psm, (s16)width, (s16)height, 0, 0) * 16;
    *(u64 *)(cursor + 0) = 0x1000000000008006ULL;
    *(u64 *)(cursor + 8) = 0xE;
    cursor += 16;
    cursor += sceGsSetDefClear(cursor, 2, 0, 0, 0xFFF, 0xFFF, red, green, blue, 0, 0) * 16;
    *(u32 *)(cursor + 0) = 0x70000000;
    *(u32 *)(cursor + 4) = 0;
    *(u32 *)(cursor + 8) = 0;
    *(u32 *)(cursor + 12) = 0;
#ifdef DOTR_DREAMCAST
    dotr_submit_clear_packet(packet, (unsigned)(cursor + 16 - (u8 *)packet));
#else
    FlushCache(0);
    sceGsSyncPath(0, 0);
    sceDmaSend(channel, packet);
    sceGsSyncPath(0, 0);
#endif
}
#endif

/* The auto-blur level. */
s8 SzGame_InqAutoBlur(void) {
    return AutoBlur;
}

typedef struct {
    u8 pad00[0xF4];
    u32 count;
    u8 padF8[0x133];
    s8 selected;
} State_001A86A0;

/* Sets the auto-blur level if it is in range. */
void SzGame_SetAutoBlur(s32 level) {
    State_001A86A0 *state = (State_001A86A0 *)&gameState;

    if ((level >= 0) && ((u32)level < state->count)) {
        state->selected = level;
    }
}

typedef struct Flags_001A86D0 {
    s8 reserved0 : 5;
    s8 enabled : 1;
    s8 flag6 : 1;
    s8 reserved1 : 1;
} Flags_001A86D0;

extern Flags_001A86D0 displayControlFlags;

/* Whether soft focus is on. */
s32 SzGame_InqSoftFocus(void) {
    return displayControlFlags.enabled != 0 ? 1 : 0;
}

/* Counts one vertical blank. */
s32 SzGame_VSync(void) {
    gameState += 1;
    return 1;
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
/* The GS horizontal-sync counter (hardware register 0x10000800). */
s32 SzGame_GetHSyncCount(void) {
#ifdef DOTR_DREAMCAST
    return dotr_hsync_count();
#else
    return *(s32 *)T1_COUNT_ADDR;
#endif
}
#endif

/* Frames drawn so far. */
s32 SzGame_GetFrameCount(void) {
    return D_00317254;
}

/* Counts one frame and returns the new count. */
s32 SzGame_AddFrameCount(void) {
    return ++D_00317254;
}

/* Sets how many vertical blanks one game frame lasts. */
void SzGame_SetFrameSpeed(s32 speed) {
    FrameSpeed = (s8) speed;
}

/* How many vertical blanks one game frame lasts. */
u8 SzGame_GetFrameSpeed(void) {
    return FrameSpeed;
}

/* Turns the frame-rate stabilizer on or off. */
void SzGame_SetStabilizer(s64 on) {
    displayControlFlags.flag6 = on;
}

/* Whether the frame-rate stabilizer is on. */
s32 SzGame_GetStabilizer(void) {
    return displayControlFlags.flag6 != 0 ? 1 : 0;
}

typedef struct {
    s8 padding[0x1F9];
    s8 values[0x28];
    s8 index;
    u8 base;
} State_001A87C0;

typedef struct {
    s8 a;
    s8 b;
    s8 c;
} Tail_001A87C0;

extern Tail_001A87C0 CurrentInputMenu;

#ifdef DOTR_DREAMCAST
static int native_board_requested;
static int native_board_init;
static bool native_practice_return_loading;
static bool native_direct_stone_loading;
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING) && !defined(DOTR_NATIVE_TEXTURES)
static bool opening_pictures_pending;

static bool opening_pictures_ready(void) {
    const int status = dotr_text_retire_opening_pictures();
    if (status == -EAGAIN)
        return false;
    if (status)
        dotr_native_unsupported("opening picture retirement");
    return true;
}
#endif
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
static struct dotr_viewer_host *viewer_request, *viewer_parent;
static unsigned viewer_xax;
static bool viewer_loading;
#endif
#endif

/* Fades out and switches to game mode `mode`, replacing the current one; `param` is passed to the new mode. */
void SzGame_Goto(s32 mode, s32 param) {
    State_001A87C0 *state = (State_001A87C0 *)&gameState;

#ifdef DOTR_DREAMCAST
    native_board_requested = 0;
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
    viewer_request = NULL;
#endif
#endif
    SzFade_Entry(0, 1, 1, 0, 60, 0);
    CurrentInputMenu.a = -2;
    CurrentInputMenu.b = mode;
    CurrentInputMenu.c = 0;
    if (param >= 0) {
        *((s8 *)(state->index + (state->base + (s32)state)) + 0x1F9) = param;
    }
    if (param < 2) {
        SzGame_ReqBGM(-2, 1);
    }
}

extern u8 modeIndex;

typedef struct State_001A8870 {
    u8 pad_000[0x1F9];
    s8 entries[0x26];
    s8 field_21F;
    s8 field_220;
    s8 field_221;
    u8 field_222;
} State_001A8870;

/* Fades out and enters game mode `mode` on top of the current one (Pop returns); `param` is passed to it. */
void SzGame_Push(s32 mode, s32 param) {
    State_001A8870 *state = (State_001A8870 *)&gameState;
    s8 *entry;

    if ((modeIndex + 1) < 8) {
#ifdef DOTR_DREAMCAST
        native_board_requested = 0;
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
        viewer_request = NULL;
#endif
#endif
        SzFade_Entry(0, 1, 1, 0, 60, 0);
        state->field_21F = -2;
        state->field_220 = mode;
        state->field_221 = 1;
        entry = (s8 *)(state->field_222 + (u32)state);
        entry[state->field_221 + 0x1F9] = param;
        if (param < 2) {
            SzGame_ReqBGM(-2, 1);
        }
    }
}

typedef struct {
    u8 padding[0x1F0];
    s8 entries[0x2F];
    s8 state;
    s8 selected;
    s8 previous;
    u8 index;
} State_001A8920;

/* Fades out and returns to the game mode below the current one. */
void SzGame_Pop(void) {
    State_001A8920 *state = (State_001A8920 *)&gameState;

    if ((modeIndex - 1) >= 0) {
#ifdef DOTR_DREAMCAST
        native_board_requested = 0;
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
        viewer_request = NULL;
#endif
#endif
        SzFade_Entry(0, 1, 1, 0, 60, 0);
        state->state = -2;
        state->selected = state->entries[state->index];
        state->previous = -1;
        if (state->entries[state->index + 1] < 2) {
            SzGame_ReqBGM(-2, 1);
        }
    }
}

#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
/* Keep the authored pre-fade sound request. Do not touch the model slots
 * until the outgoing deck's render and replay banks have drained. */
int dotr_game_push_viewer(int card) {
    if(modeIndex + 1 >= 8)
        return 0;
    struct dotr_viewer_host *host = SzGame_GetMode(1) == 6 ? dotr_viewer_deck_host() : NULL;
    if(host && (unsigned)card < 0x2ab) {
        const unsigned xax = SzDuel_New2Xax(card);
        if(dotr_szmodel_viewer_supported(xax)) {
            SzSound_TransferSEGrp(2, xax, 0);
            SzGame_Push(7, 2);
            viewer_xax = xax;
            viewer_request = host;
            return 1;
        }
    }
#ifdef DOTR_DREAMCAST_DECK_EDIT
    /* No packed RH0 fallback while Deck Edit owns the display. */
    return 0;
#else
    SzDuel_Init3DView(card);
    SzGame_Push(7, 2);
    return 1;
#endif
}

static void viewer_wait(int (*step)(void), const char *operation) {
    int rc;
    while((rc = step()) == -EAGAIN) {
        SzFile_DoRequestS();
        thd_pass();
    }
    if(rc)
        dotr_native_unsupported(operation);
}

#ifdef DOTR_DREAMCAST_DECK_EDIT
static int enter_viewer(void) { return dotr_deck_open_viewer(viewer_parent, viewer_xax); }
#else
static int enter_viewer(void) { return dotr_viewer_enter(viewer_parent, viewer_xax); }
#endif
static int restore_deck(void) { return dotr_viewer_restore(viewer_parent); }
#endif

#ifdef DOTR_DREAMCAST
void dotr_game_practice_transition(int replace_mode) {
    if (replace_mode)
        SzGame_Goto(1, 0);
    else if (modeIndex + 1 < 8)
        SzGame_Push(1, 0);
    else
        return;
    native_board_requested = DOTR_SETUP_FIRST_PRACTICE;
}
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
void dotr_game_push_duel(int keep_parent) {
    if (modeIndex + 1 >= 8)
        return;
    SzGame_Push(1, keep_parent);
    native_board_requested = DOTR_SETUP_DUEL;
}
#endif
#endif

struct DotrMovieOperationsStatePrefix {
    unsigned char unknown_000[8];
    unsigned int field_008; 
    int field_00c;
    unsigned char unknown_010[0x14c];
    int field_15c; 
    int field_160; 
    int field_164; 
    unsigned char unknown_168[0x28];
    int field_190; 
    unsigned char unknown_194[0x5d];
    signed char bytes_1f1[8];
    unsigned char bytes_1f9[8];
    unsigned char unknown_201[0xb];
    unsigned char bytes_20c[4]; 
    unsigned char unknown_210[4];
    int field_214; 
    int field_218;
    unsigned short field_21c;
    signed char field_21e;
    signed char field_21f;
    signed char field_220;
    signed char field_221;
    unsigned char field_222;
    unsigned char unknown_223;
    unsigned char field_224; 
    unsigned char field_225; 
    unsigned char field_226; 
    unsigned char field_227;
    signed char field_228;
    signed char field_229;
    unsigned char unknown_22a[2];
    struct {
        signed char unknown_0 : 2;
        signed char field_2 : 2;
        unsigned char field_4 : 2;
        signed char unknown_6 : 2;
    } field_22c;
    unsigned char unknown_22d;
    struct {
        signed char unknown_0 : 4;
        signed char field_4 : 1;
        signed char field_5 : 1;
        signed char unknown_6 : 2;
    } field_22e;
    struct {
        signed char field_0 : 1;
        signed char field_1 : 1;
    } field_22f;
};
extern struct DotrMovieOperationsStatePrefix D_00317250_b;
#ifdef DOTR_DREAMCAST
static bool loading_clock_active;
#endif

/* Makes `mode` the current game mode, moving `depthChange` levels on the mode stack: ends the old mode, starts the
   new one. */
void SzGame_SetMode(int mode, int depthChange)
{
    struct DotrMovieOperationsStatePrefix *state = &D_00317250_b;
    int flag = 1;
    unsigned int prior = state->bytes_1f9[state->field_222];
#ifdef DOTR_DREAMCAST
    const int practice_from = SzGame_GetMode(1);
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
#if defined(DOTR_DREAMCAST_DECK_EDIT) && defined(DOTR_SCENE_BANKS)
    dotr_menu_windows_begin_switch(practice_from,mode);
#endif
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    if(practice_from==11 && dotr_map_route_active())
        viewer_wait(dotr_map_route_leave,"campaign map retirement");
#endif
    const bool return_to_deck = viewer_parent && practice_from == 7 &&
        mode == 6 && depthChange == -1 && prior == 2;
    if(viewer_parent) {
        viewer_wait(dotr_viewer_leave, "viewer retirement");
        viewer_loading = false;
        if(!return_to_deck)
            viewer_parent = NULL;
    }
    if(viewer_request && practice_from == 6 && mode == 7 && depthChange == 1 &&
       state->field_222 < 7 && state->bytes_1f9[state->field_222 + 1] == 2) {
        if(viewer_request != dotr_viewer_deck_host())
            dotr_native_unsupported("viewer parent changed");
        viewer_parent = viewer_request;
        viewer_wait(enter_viewer, "viewer display switch");
        viewer_loading = true;
    }
#ifdef DOTR_DREAMCAST_DECK_EDIT
    if((practice_from==6 && !viewer_parent) || practice_from==8 || practice_from==9 ||
       practice_from==13 || practice_from==15)
        viewer_wait(dotr_deck_leave, "deck renderer retirement");
#endif
    viewer_request = NULL;
#endif
    int board_request = 0;
    if (native_board_requested == DOTR_SETUP_FIRST_PRACTICE && mode == 1 &&
        (practice_from == 11 || (practice_from == 1 && dotr_practice_mode_active())))
        board_request = DOTR_SETUP_FIRST_PRACTICE;
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    /* Campaign battles and Help both release the map. Custom Duel
     * keeps its parent. Only accept an explicitly requested board. */
    if (native_board_requested == DOTR_SETUP_DUEL && mode == 1 && depthChange == 1 &&
        state->field_222 < 7) {
        const int keep = state->bytes_1f9[state->field_222 + 1];
        if ((practice_from == 11 && keep == 0) || (practice_from == 9 && keep == 1))
            board_request = DOTR_SETUP_DUEL;
    }
#endif
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING) && defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
    const int practice_return = practice_from == 1 && mode == 11 && depthChange == -1 &&
        prior == 0 && practiceDuelEnd && dotr_practice_mode_active();
#endif
    if(dotr_practice_mode_active()) {
        int ready;
        while((ready = dotr_first_practice_leave()) == -EAGAIN) {
            SzFile_DoRequestS();
            thd_pass();
        }
        if(ready < 0)
            dotr_native_unsupported("practice transition custody");
    }
    if(board_request) {
        int ready;
        while((ready = dotr_first_practice_enter()) == -EAGAIN) {
            SzFile_DoRequestS();
            thd_pass();
        }
        if(ready < 0)
            dotr_native_unsupported("practice scene selection");
    }
#endif
    if (dotr_practice_mode_active())
        dotr_native_unsupported("practice slots still owned");
#endif
    state->field_21e = state->bytes_1f1[state->field_222];
#ifdef DOTR_DREAMCAST
    native_board_requested = 0;
    native_practice_return_loading = false;
    native_direct_stone_loading = false;
#endif
    state->field_222 += depthChange;
    state->bytes_1f1[state->field_222] = mode;
    state->field_21f = mode;
    if (state->bytes_1f9[state->field_222] == 0 || depthChange <= 0)
        SzGame_ModeTerm(state->field_21e);
    else
        flag = 0;
    SzGame_ComInit();
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
    if(return_to_deck) {
        viewer_wait(restore_deck, "deck return");
        viewer_parent = NULL;
    }
#ifdef DOTR_DREAMCAST_DECK_EDIT
    else if(mode==6)
        viewer_wait(dotr_deck_enter, "deck renderer entry");
    else if(mode==9)
        viewer_wait(dotr_custom_enter, "custom duel renderer entry");
    else if(mode==8)
        viewer_wait(dotr_trade_enter, "trade renderer entry");
    else if(mode==15)
        viewer_wait(dotr_slot_enter, "slot renderer entry");
#endif
#endif
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE) && \
    defined(DOTR_DREAMCAST_CAMPAIGN_OPENING) && defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
    if (practice_return) {
        int ready;
        while ((ready = dotr_campaign_opening_world_resume()) == -EAGAIN) {
            SzFile_DoRequestS();
            thd_pass();
        }
        if (ready < 0)
            dotr_native_unsupported("practice return scene");
        native_practice_return_loading = true;
    }
#endif
#ifdef DOTR_DREAMCAST
    native_board_init = board_request;
#endif
    if (prior == 0 || depthChange >= 0)
        SzGame_ModeInit(state->field_21f);
    else
        flag = 0;
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_DECK_EDIT) && defined(DOTR_SCENE_BANKS)
    dotr_menu_windows_end_switch();
#endif
#ifdef DOTR_DREAMCAST
    native_board_init = 0;
#endif
    switch (mode) {
    case -3:
    case -2:
    case -1:
    case 10:
    case 36:
        flag = 0;
        break;
    case 15:
        if (state->field_21e == 1)
            flag = 0;
        break;
    }
    state->field_221 = 0;
    state->field_22c.field_4 = 3;
    state->field_22e.field_4 = (signed char)flag;
    state->field_00c = 0;
#ifdef DOTR_DREAMCAST
    loading_clock_active = false;
#endif
    state->field_229 = 0;
    state->field_228 = 0;
    state->field_22c.field_2 = 1;
}

/* Resets what every game mode shares: models, camera, lights, fog, and the duel colours. */
void SzGame_ComInit(void) {
    extern s32 SzModel_SetAnimSpeed(s32, f32);
    s32 i;

    SzDuel_InitMapColor(0, 0, 1);
    SzDuel_InitFieldRate();
    SzView_SetRoll(0, 0);
    SzView_SetScreenDistance(0, 800.0f);
    SzView_SetCamera(0, 0, 0);
    SzView_RollCamera(0, 0, 1, 3.0434179f, 0.19634955f, 0.0f);

    for (i = 0; i < 10; i++) {
        SzView_SetFogParamZ(0, i, 0);
        SzView_SetFogParamY(0, i, 0);
        SzView_SetStraightLight(0, i, 0);
        SzView_SetPointLight(0, i, 0);
    }
    for (i = 0; i < 10; i++) {
        SzModel_SetDeform(i + 20, 0);
        SzModel_SetDeformRatio(i + 20, 0);
    }
    for (i = 0; i < 2; i++) {
        SzModel_SetDeform(i + 30, 0);
        SzModel_SetDeformRatio(i + 30, 0);
    }
    for (i = 0; i < 84; i++) {
        SzModel_SetDrawFlag(i, 0);
        SzModel_SetScale(i, NULL);
        SzModel_SetRotC(i, NULL);
        SzModel_SetDeform(i, 0);
        SzModel_SetDeformRatio(i, 0);
        SzModel_SetAnimDirect(i, 0);
        SzModel_SetAnimDir(i, 1);
        SzModel_SetAnimSpeed(i, 1.0f);
        SzModel_SetRgba(i, 0, NULL);
        SzModel_SetFilter(i, 1, NULL);
        SzModel_SetIntensity(i, NULL);
    }
    SzEffect_SetBlackOutForMonster(0x80);
    SzEffect_SetBlackOutForDuel(0x80);
    SzEffect_SetBlackOutForBattle(0x80);
}

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct MovieUpdateBits {
    signed char unknown_0_6 : 7;
    signed char bit_7 : 1;
};
struct MovieUpdatePrefix {
    unsigned char unknown_000[0x138];
    unsigned int menu_nums[37];
    unsigned char unknown_1cc[0x52];
    signed char byte_21e;
    unsigned char unknown_21f[0x0f];
    struct MovieUpdateBits bits_22e;
    unsigned char unknown_22f;
    unsigned char byte_230;
};
extern struct MovieUpdatePrefix D_00317250_1a8db0;
extern char D_002BE80F_b[];
extern char D_002BE809_b[];
extern const char *D_0028FF10_b[];
#ifdef DOTR_DREAMCAST
#define func_002051C0_b SzDebug_SetHideFlag
#define func_001E3850_b SzDuel_SetBusyFlag
#define func_001FC9B0_b SzView_InitCamera
#define func_002009E0_b SzText_LoadMerge
#define func_001E1E70_b SzDuel_SetUnitStatus
#define func_001E1D70_b SzDuel_SetUnitOpenRate
#define func_001E1C10_b SzDuel_SetUnitCtlRateM
#define func_00217590_b SzSound_TransferSEGrp
#define func_001C5D70_1a8db0 SzDuel_InitCustomDuel
#define func_001F30B0_b SzModel_SetDrawFlag
/* 1a8f40 sets only a0/a1. SetupDuel ignores a2 and passes its a3 to
 * LoadModule, whose fourth parameter is unused. */
#define func_001DDD80_b(mode,map) SzDuel_SetupDuel(mode,map,0,NULL)
#else
extern char *func_00197548_1a8db0(const char *);
extern char *func_001FFF90_b(const char *);
extern void func_002051C0_b(int);
extern void func_001E3850_b(int, int, int);
extern void func_001FC9B0_b(int);
extern void func_002009E0_b(int, int);
extern void func_001E1E70_b(int, int, int, int);
extern void func_001E1D70_b(int, int, int, int);
extern void func_001E1C10_b(int, int, int, int);
extern void func_00217590_b(int, int, int);
extern void func_001C5D70_1a8db0(int);
extern void func_001F30B0_b(int, int);
extern void func_001DDD80_b(int, int);
#endif

#ifdef DOTR_DREAMCAST
static void setup_duel(int stage, int request) {
#ifdef DOTR_NATIVE_TEXTURES
    /* The board owner binds the HUD, backs and effect materials. */
    SzDuel_SetupDuel(1, stage, request, NULL);
    if (request == DOTR_SETUP_DUEL && !dotr_practice_mode_active())
        dotr_native_unsupported("native duel board not claimed");
#else
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
    /* The full renderer cannot fall back to legacy pictures after the
     * parent has retired. A partial lesson build may decline as before. */
    if (request) {
        SzDuel_SetupDuel(1, stage, request, NULL);
        if (!dotr_practice_mode_active()) {
            if (request == DOTR_SETUP_DUEL)
                dotr_native_unsupported("native duel board not claimed");
            SzText_LoadMerge(11, 0);
            SzText_LoadMerge(12, 0);
        }
#ifndef DOTR_DREAMCAST_PRACTICE_CLASH
        else
            SzText_LoadMerge(12, 0);
#endif
        return;
    }
#endif
    SzText_LoadMerge(11, 0);
    SzText_LoadMerge(12, 0);
    SzDuel_SetupDuel(1, stage, request, NULL);
#endif
}
#endif

/* Starts game mode `index` (title, duel, build deck, trade, campaign...). */
void SzGame_ModeInit(int index)
{
    struct MovieUpdatePrefix *state = &D_00317250_1a8db0;
    int value_0, value_1, result_0, result_1;
    int i, is_one;
    switch (index) {
    case -1:
        for (i = 0; i < 84; ++i)
            func_001F30B0_b(i, 0);
        state->bits_22e.bit_7 = -1;
        func_00217590_b(0, 0, 0);
        break;
    case 0:
#ifndef DOTR_NATIVE_TEXTURES
        func_002009E0_b(1, 0);
#endif
        
    case 1:
        if (index == 1)
            is_one = 1;
        else
            is_one = 0;
        SzData_SetRoseFlag(state->menu_nums[2]);
#ifdef DOTR_DREAMCAST
        setup_duel(state->menu_nums[1], index == 1 ? native_board_init : 0);
#else
        func_002009E0_b(11, 0);
        func_002009E0_b(12, 0);
        func_001DDD80_b(1, state->menu_nums[1]);
#endif
        SzDuel_SetPlayer(0, state->menu_nums[3] % 1000);
        SzDuel_SetPlayer(1, state->menu_nums[4] % 1000);
        SzDuel_Init(state->menu_nums[1], state->menu_nums[2], is_one);
        break;

    case 5: {
#ifndef DOTR_NATIVE_TEXTURES
        func_002009E0_b(12, 0);
#endif
        SzModel_LoadMerge(1, 0, 0);
        SzModel_LoadMerge(2, state->menu_nums[index], 0);
        value_0 = SzData_GetCurrentDeck(0);
        value_1 = SzData_GetCurrentDeck(1);
        result_0 = SzData_GetLeader(0, value_0);
        result_1 = SzData_GetLeader(1, value_1);
        if (result_0 == 999)
            result_0 = 0;
        if (result_1 == 999)
            result_1 = 0;
        SzDuel_Initialize();
        SzDuel_AddUnit(0, 3, 6, result_0, 1);
        SzDuel_AddUnit(1, 3, 0, result_1, 1);
        SzBattle_Init(state->menu_nums[index]);
        SzBattle_Entry(0, 0);
        func_001E3850_b(0, 0, 0);
        SzBattle_Entry(1, 256);
        func_001E3850_b(1, 0, 0);
        break;
    }
    case 6: {
        SzData_SetRoseFlag(0);
#ifndef DOTR_DREAMCAST_DECK_EDIT
        func_002009E0_b(11, 0);
        func_002009E0_b(4, 1);
#endif
        SzDuel_InitBuildDeck(state->menu_nums[index]);
        break;
    }
    case 7: {
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
        if(viewer_parent)
            break;
#endif
        SzModel_LoadMerge(4, 1, 0);
        if (state->byte_21e == -1)
            SzDuel_Init3DView(state->menu_nums[index]);
        SzDuel_Init3DView(-1);
        break;
    }
    case 8: {
        SzData_SetRoseFlag(0);
#ifndef DOTR_DREAMCAST_DECK_EDIT
        func_002009E0_b(11, 0);
#endif
        SzDuel_InitTrade();
        break;
    }
    case 9: {
        SzData_SetRoseFlag(0);
#ifndef DOTR_DREAMCAST_DECK_EDIT
        func_002009E0_b(11, 0);
#endif
        func_001C5D70_1a8db0(state->menu_nums[index]);
        break;
    }
    case 36: {
#ifndef DOTR_NATIVE_TEXTURES
#ifdef DOTR_DREAMCAST
        if (!dotr_native_display_active())
            SzText_LoadMerge(11, 0);
#else
        func_002009E0_b(11, 0);
#endif
#endif
        lSzGame_InitMemCheck();
        break;
    }
    case 10: {
#ifdef DOTR_DREAMCAST
        if (state->menu_nums[index] == 0)
            SzGame_PlayMovieNo(0, 1, 1);
        /* The native title and boot dialogs own their own UI textures. */
        if(dotr_native_display_active()) {
            if(dotr_native_title_release_legacy()<0) dotr_native_unsupported("title texture retirement");
        }
#ifndef DOTR_NATIVE_TEXTURES
        else {
            func_002009E0_b(11, 0);
            func_002009E0_b(15, 0);
        }
#endif
#else
        func_002009E0_b(11, 0);
        func_002009E0_b(15, 0);
        if (func_00197548_1a8db0(D_002BE80F_b) != 0 && state->menu_nums[index] == 0) {
            char path[128];
            int selected = D_00317250_1a8db0.byte_230;
            char *directory = func_001FFF90_b(D_002BE80F_b);
            func_0019B648(path, D_002BE809_b, directory, D_0028FF10_b[selected]);
            SzGame_PlayMovie(path, 1, 1);
            D_00317250_1a8db0.byte_230 =
                (D_00317250_1a8db0.byte_230 + 1) % 2;
        }
#endif
        lSzGame_InitTitle(state->menu_nums[index]);
        SzModel_LoadMerge(5, 3, 1);
        func_00217590_b(0, 0, 0);
        break;
    }
    case 11: {
        SzData_SetRoseFlag(0);
        D_00317250_1a8db0.menu_nums[28] = 3;
        D_00317250_1a8db0.menu_nums[29] = 3;
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
#ifndef DOTR_NATIVE_TEXTURES
        const int previous = SzGame_GetMode(-1);
#endif
        /* TkCamp_Init changes the menu number to 1; latch the actual
         * incoming entry for the duration of the loading screen. */
        native_direct_stone_loading = dotr_campaign_direct_stones(state->menu_nums[index]);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
        const bool entering_map=dotr_map_entry_selected(state->menu_nums[index]);
        if(entering_map) viewer_wait(dotr_map_route_enter,"campaign map entry");
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
        else {
            /* Classify the destination before querying the old renderer.
             * A map/deck round trip may already have detached Stonehenge. */
            const int menu = state->menu_nums[index];
            if((menu >= 0 && menu <= 7) || dotr_campaign_stone_entry(menu)) {
                if(!dotr_campaign_opening_mode_selected())
                    viewer_wait(dotr_campaign_opening_world_resume,"campaign stone return");
                native_direct_stone_loading = true;
            }
        }
#endif
#endif
#endif
#ifdef DOTR_NATIVE_TEXTURES
        /* Preserve the set-14 model reset before TkCamp_Init. No legacy
         * picture callback can hold up the native scene. */
        dotr_text_prepare_native_opening();
#else
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
        const bool native_opening = native_direct_stone_loading ||
            (((previous == 10 && state->menu_nums[index] == 0) ||
              (previous == 1 && native_practice_return_loading)) && dotr_campaign_opening_mode_selected());
        opening_pictures_pending = false;
        if (native_opening
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
            || entering_map
#endif
        ) {
            /* Stone, face, card and window media are supplied by the
             * retained scene. Reset models before TkCamp_Init books them. */
            dotr_text_prepare_native_opening();
            opening_pictures_pending = !opening_pictures_ready();
        } else {
#endif
        func_002009E0_b(11, 0);
        func_002009E0_b(16, 0);
        func_002009E0_b(13, 0);
            func_002009E0_b(14, 0);
        func_002009E0_b(5, 1);
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
        }
#endif
#endif
        SzDuel_Initialize();
        SzDuel_AddUnit(0, 3, 6, 0, 1);
        func_001E1E70_b(0, 0, 4, 1);
        func_001E1D70_b(0, 0, 0, 255);
        func_001E1C10_b(0, 0, 1, 0);
        SzEvent_Init(2);
        TkCamp_Init(state->menu_nums[index]);
        ShFace_Init(0);
        break;
    }
    case 12: {
        SzModel_LoadMerge(3, state->menu_nums[index], 0);
        SzEvent_Init(state->menu_nums[index]);
        break;
    }
    case 13: {
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_DECK_EDIT)
        viewer_wait(dotr_editor_enter, "map editor entry");
#else
        SzModel_LoadMerge(6, 0, 0);
        SzModel_LoadMerge(0, 0, 0);
#endif
        SzDuel_InitMapEdit(state->menu_nums[index]);
        break;
    }
    case 14: {
#ifndef DOTR_NATIVE_TEXTURES
        func_002009E0_b(13, 0);
#endif
        ShFace_Init(1);
        break;
    }
    case 15: {
#ifndef DOTR_DREAMCAST_DECK_EDIT
        func_002009E0_b(11, 0);
        func_002009E0_b(12, 0);
        func_002009E0_b(17, 0);
        if (state->menu_nums[index] != 0)
            func_002009E0_b(0, 0);
#endif
        ShSlot_Init(state->menu_nums[index]);
        state->menu_nums[index] = 0;
        break;
    }
    case 18: {
#ifndef DOTR_NATIVE_TEXTURES
        func_002009E0_b(11, 0);
        func_002009E0_b(0, 0);
#endif
        break;
    }
    case 19: {
        SzModel_LoadMerge(1, 0, 0);
        SzModel_LoadMerge(2, state->menu_nums[5], 0);
        func_002051C0_b(0);
        value_0 = SzData_GetCurrentDeck(0);
        value_1 = SzData_GetCurrentDeck(1);
        result_0 = SzData_GetLeader(0, value_0);
        result_1 = SzData_GetLeader(1, value_1);
        if (result_0 == 999)
            result_0 = 0;
        if (result_1 == 999)
            result_1 = 0;
        SzDuel_Initialize();
        SzDuel_AddUnit(0, 3, 6, result_0, 1);
        SzDuel_AddUnit(1, 3, 0, result_1, 1);
        SzBattle_Init(state->menu_nums[5]);
        SzBattle_Entry(0, 0);
        func_001E3850_b(0, 0, 0);
        SzBattle_Entry(1, 256);
        func_001E3850_b(1, 0, 0);
        func_001FC9B0_b(state->menu_nums[index]);
        break;
    }
    default:
        break;
    }
}

typedef struct Flags_001A9800 {
    u8 unused:4;
    u8 state:2;
    u8 unused2:2;
} Flags_001A9800;

extern Flags_001A9800 CurrentMode;



#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
typedef struct Xyzf_001A9590 {
    u64 x:16;
    u64 y:16;
    u64 z:24;
    u64 f:8;
} Xyzf_001A9590;

typedef struct Sprite_001A9590 {
    s16 kind;
    s16 count;
    s32 unk4;
    s64 prim;
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    Xyzf_001A9590 v[2];
} Sprite_001A9590;
#pragma conditional_move off
#pragma opt_propagation off
#endif

#ifdef DOTR_DREAMCAST
bool dotr_duel_player_panels_mode_draw(void) {
    const u8 *state = (const u8 *)&gameState;
    return CurrentMode.state < 3 && state[0x228] == 0 && SzGame_GetMode(1) == 1;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
/* Draws the current game mode. */
void SzGame_ModeDraw(void) {
    u8 *data = (u8 *)&gameState;
    s64 mode;
    Sprite_001A9590 sprite;
    Sprite_001A9590 *s;

    mode = SzGame_GetMode(1);
    if (CurrentMode.state < 3) {
        switch (data[0x228]) {
        case 0:
        switch (mode) {
        case -1:
            SzGame_DrawMenu();
            break;
        case 1:
            SzDuel_DrawWindow();
            break;
        case 6:
            SzDuel_DrawBuildDeck();
            break;
        case 7:
            SzDuel_Draw3DView();
            break;
        case 8:
            SzDuel_DrawTrade();
            break;
        case 9:
            SzDuel_DrawCustomDuel();
            break;
        case 10:
            lSzGame_DrawTitle();
            break;
        case 11:
            ExDitherMatrixEz(1);
            TkCamp_Draw();
            break;
        case 12:
            ExDitherMatrixEz(1);
            SzEvent_Draw();
            break;
        case 13:
            SzDuel_DrawMapEdit();
            break;
        case 18:
            SzDuel_DrawCardTest();
            break;
        case 14:
            ShFace_Draw();
            break;
        case 15:
            ShSlot_Draw();
            break;
        case 17:
            (s = &sprite)->count = 6;
            s->kind = 3;
            s->prim = 0x441;
            s->unk4 = 0;
            sprite.r = data[0x20E];
            sprite.g = data[0x20D];
            sprite.b = data[0x20C];
            sprite.a = data[0x20F];
            sprite.q = 1.0f;
            sprite.v[0].x = 0x6BF8;
            sprite.v[0].y = 0x71F8;
            sprite.v[0].z = 0xFFFFF8;
            sprite.v[0].f = 0;
            sprite.v[1].x = 0x93F8;
            sprite.v[1].y = 0x8DF8;
            sprite.v[1].z = 0xFFFFF8;
            sprite.v[1].f = 0;
            ExSortPrim(s, 0, 0);
            if (*(void **)(data + 0x208) != NULL) {
                lSzGame_TEXTURE_TEST(*(void **)(data + 0x208), 0, 0, 0);
            }
            if (*(void **)(data + 0x204) != NULL) {
                lSzGame_TEXTURE_TEST(*(void **)(data + 0x204), *(s32 *)(data + 0x214), *(s32 *)(data + 0x218),
                              ((struct { s8 b0:1; s8 rest:7; } *)(data + 0x22F))->b0);
            }
            break;
        }
            break;
        }
    }
}
#pragma opt_propagation reset
#pragma conditional_move reset

/* Draws what the current game mode puts over the 3D scene (dialogs, card join effects, campaign overlays). */
void SzGame_ModeDrawAfter(void) {
    u8 *data = (u8 *) &gameState;
    s64 mode;

    mode = SzGame_GetMode(1);
    if (CurrentMode.state < 3) {
        switch (data[0x228]) {
        default:
            return;
        case 0:
            switch (mode) {
            case 1:
                SzDuel_DrawJoinFade();
                SzDuel_DrawJoinCard();
                break;
            case 11:
                ExDitherMatrixEz(2);
                TkCamp_Draw_After();
                ShFace_Draw();
                break;
            }
            SzDuel_DrawDialog();
            break;
        }
    }
}
#endif

#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
int dotr_game_opening_after(dotr_campaign_opening_after_t *out) {
    u8 *data = (u8 *)&gameState;
    if(!out || SzGame_GetMode(1) != 11)
        return -EINVAL;
    *out = (dotr_campaign_opening_after_t){0};
    if(CurrentMode.state >= 3 || data[0x228])
        return 0;
    out->draw_faces = true;
    int status = dotr_campaign_opening_windows(out);
    if(status < 0 || !out->active)
        return status;
    dotr_campaign_narration_capture(&out->narration);
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    dotr_campaign_departure_panels_capture(out);
#endif
    dotr_campaign_cinema_capture(out->bars);
    status = dotr_campaign_dialogue_capture(&out->dialogue);
    if(status == 0)
        status = dotr_campaign_speaker_capture(out->speakers);
    if(status == 0)
        status = dotr_campaign_continue_capture(&out->continue_icon);
    if(status == 0)
        dotr_campaign_opening_windows_finish();
    return status;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
typedef int DotrDrawWord;
#ifdef DOTR_DREAMCAST
/* EE long is a GS doubleword; SH-4 long is not. */
typedef s64 DotrGsWord;
typedef u64 DotrGsBits;
#else
typedef long DotrGsWord;
typedef unsigned long DotrGsBits;
#endif
struct DotrCursorPacketHeader {
    unsigned short unknown_00;
    unsigned short unknown_02;
    int unknown_04;
    DotrGsWord unknown_08;
};
#ifdef DOTR_DREAMCAST
#define func_00208D00_b ExGetAlphaVal
#define func_002086D0_b ExAssignAlpha
#define func_00207650_b(cur,p,ot,z) ExSortPrim_Pipe(cur,(s32)(p),ot,z)
#else
long func_00208D00_b(int index);
int func_002086D0_b(struct DotrCursorPacketHeader *packet, long value);
DotrDrawWord func_00207650_b(DotrDrawWord cursor, void *packet, int a1, int a2);
#endif
struct DotrCursorTex {
    DotrGsWord word;
};
struct DotrCursorSlotUv {
    unsigned short u : 14;
    unsigned short v : 14;
};
struct DotrCursorSlotXyz {
    DotrGsBits x : 16;
    DotrGsBits y : 16;
    DotrGsBits z : 24;
    DotrGsBits f : 8;
};
struct DotrCursorSlotRectVertex {
    DotrGsWord uv;
    struct DotrCursorSlotXyz xyz;
};
#endif
struct DotrModeLastView {
    unsigned char unknown_000[12];
    unsigned int counter;
    unsigned char unknown_010[0x218];
    unsigned char busy;
    unsigned char alpha;
    unsigned char unknown_22a[2];
    signed char unknown_bits_0_1 : 2;
    signed char step : 2;
    unsigned char mode : 2;
    unsigned char unknown_22d;
    signed char unknown_22e_bits : 4;
    signed char enabled : 1;
};
#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
struct DotrModeLastPacket {
    DotrGsWord header[2];
    unsigned char colour[4];
    float unknown_14;
    struct DotrCursorSlotRectVertex vertex[2];
    DotrGsWord unknown_38;
    struct DotrCursorTex tex0;
    struct DotrCursorTex tex1;
    DotrGsWord unknown_50;
};
#ifdef DOTR_DREAMCAST
_Static_assert(sizeof(struct DotrCursorPacketHeader)==16 &&
               __builtin_offsetof(struct DotrModeLastPacket, vertex)==0x18 &&
               sizeof(struct DotrCursorSlotRectVertex)==0x10 &&
               __builtin_offsetof(struct DotrModeLastPacket, unknown_38)==0x38 &&
               __builtin_offsetof(struct DotrModeLastPacket, tex1)==0x48 &&
               sizeof(struct DotrModeLastPacket)==0x58, "mode last GS packet");
#endif
#endif
struct DotrModeLastColour {
    unsigned char b[4];
};
extern struct DotrModeLastView D_00317250_1a98b0;
#ifdef DOTR_DREAMCAST
int dotr_game_boot_dialogs(dotr_card_popups_t *popups) {
#ifdef DOTR_DREAMCAST_DECK_EDIT
    /* No loading art on a viewer Pop. Do not tick the paused deck while
     * its new window generation is still being read. */
    if(popups && (SzGame_GetMode(1)==6 || SzGame_GetMode(1)==8 || SzGame_GetMode(1)==9) && CurrentMode.state==3) {
        *popups=(dotr_card_popups_t){0};
        return 0;
    }
#endif
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
    /* Push(7,2) keeps the screen black during phase 3; no loading atlas. */
    if(popups && viewer_loading && SzGame_GetMode(1) == 7 && CurrentMode.state == 3) {
        *popups = (dotr_card_popups_t){0};
        return 0;
    }
#endif
    if(!popups || SzGame_GetMode(1) != 36 || D_00317250_1a98b0.enabled || D_00317250_1a98b0.busy)
        return -1;
    if(CurrentMode.state < 3) return dotr_game_card_popups(popups);
    *popups = (dotr_card_popups_t){0};
    return 0;
}
#endif
extern struct DotrModeLastColour D_0028FF20;
#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
extern char D_002BE815[];
#ifdef DOTR_DREAMCAST
#define func_001AAF60_b SzGame_GetMode
#define func_001AF140_b(index) ((int *)SzDuel_GetWindowTexture(index))
#else
extern int func_001AAF60_b(int a);
extern int *func_001AF140_b(int index);
#endif
#endif
#ifdef DOTR_DREAMCAST
static int loading_snapshot(dotr_loading_layer_t *layer) {
    const struct DotrModeLastView *view=&D_00317250_1a98b0;
    if(!layer) return -1;
    *layer=(dotr_loading_layer_t){0};
    if(!view->enabled || (view->mode<3 && !view->busy)) return 0;
    uint32_t count=view->counter;
    layer->draw_atlas=true;
    layer->page=(count/560)%5;
    layer->prefix_cells=count%560;
    layer->draw_previous=count>layer->prefix_cells;
    layer->previous_page=(layer->page+4)%5;
    layer->tile_alpha=view->busy ? view->busy : count<128 ? count : 128;
    __builtin_memcpy(layer->label_rgba,D_0028FF20.b,4);
    unsigned pulse=view->alpha+64u;
    layer->label_rgba[3]=(layer->tile_alpha*(pulse<128 ? pulse : 128))>>7;
    return 1;
}

int dotr_game_cold_loading(dotr_loading_layer_t *layer) {
    const int current = SzGame_GetMode(1), previous = SzGame_GetMode(-1);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    if(current==11 && (dotr_map_departing() || dotr_map_route_active())) {
        int rc=loading_snapshot(layer);
        if(!rc && (dotr_map_departing() || CurrentMode.state==3)) return 1;
        return rc;
    }
#endif
    const bool opening = current == 11 && (previous == 10 || native_direct_stone_loading ||
                         (previous == 1 && native_practice_return_loading));
    const bool practice =
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
        current == 1 && (previous == 11 || previous == 1 || previous == 9) && dotr_practice_mode_active();
#else
        false;
#endif
    const bool deck =
#ifdef DOTR_DREAMCAST_DECK_EDIT
        current==6 || current==8 || current==9 || current==13 || current==15;
#else
        false;
#endif
    if (!opening && !practice && !deck)
        return 0;
    /* This describes demand, not residency. Main_LoopProc holds the draw
     * until LOADING.PVR is verified, without ticking the mode again. */
    int status = loading_snapshot(layer);
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
    /* The lesson's turn reveal owns the first visible board. Keep the
     * loading bank (without its atlas) until the C620/file barriers pass.
     * No board projection, media loans or replay snapshot behind black. */
    if(!status && practice && dotr_lesson_pair(DUEL_PLAYER(0)->duelistId, DUEL_PLAYER(1)->duelistId)) {
        const unsigned phase = duelState.b[0xD57];
        if(phase <= 2 || (phase == 0x15 && duelState.b[0xD3A] == 128))
            return 1;
    }
#endif
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP) && defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
    /* Direct starts may have no loading atlas. Do not present the world
     * until the previous pictures retire and the stone owner is ready. */
    if(!status && opening && native_direct_stone_loading && CurrentMode.state == 3)
        return 1;
#endif
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    /* Custom Duel keeps the parent menu (Push parameter 1), so the
     * loading atlas is off. Keep presentation black through the file,
     * model, BGM and picture barriers, not owned by an unarmed board. */
    if (!status && practice && previous == 9 && CurrentMode.state >= 2)
        return 1;
#endif
#ifdef DOTR_DREAMCAST_DECK_EDIT
    /* Push(13,2) can leave the atlas disabled. The incoming board flags
     * are already set, but phase 3 still owns a black frame in that case. */
    if(!status && deck && current!=6 && CurrentMode.state==3) return 1;
#endif
    return status;
}

/* Only presentation follows elapsed fields. A delayed read may skip cells
 * and pulse steps, never mode updates or a frame of the outgoing cover. */
void dotr_game_loading_sync(uint32_t refresh) {
    static uint32_t start;
    struct DotrModeLastView *view=&D_00317250_1a98b0;
    if(!view->enabled || (view->mode<3 && !view->busy)) {
        loading_clock_active=false;
        return;
    }
    if(!loading_clock_active) {
        start=refresh;
        loading_clock_active=true;
    }
    view->counter=(refresh-start)/2u;
    unsigned pulse=view->counter & 63u;
    view->alpha=(pulse<=32 ? pulse : 64-pulse)*4;
    view->step=pulse<32 ? 1 : -1;
}

void dotr_game_loading_advance(void) {
    struct DotrModeLastView *view=&D_00317250_1a98b0;
    if(view->mode<3 && view->busy) view->busy-=4;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
/* Adds the packet words first..end to the draw packet (a helper of SzGame_ModeDrawLast). */
static inline DotrDrawWord Cells(DotrDrawWord cursor, struct DotrModeLastPacket *packet, int *first, int end)
{
    int i;
    for (i = *first; i < end; i++) {
        int cy;
        int row;
        int cx;
        cx = i % 35 * 18 + 5;
        row = i / 35;
        cy = row * 24 + 4;
        if (row >= 8) {
            cy += 48;
        }
        packet->vertex[0].xyz.x = (cx + 1728) << 4;
        packet->vertex[0].xyz.y = (cy + 1824) << 4;
        packet->vertex[1].xyz.x = (cx + 1746) << 4;
        packet->vertex[1].xyz.y = (cy + 1848) << 4;
        cursor = func_00207650_b(cursor, packet, 0, 0);
    }
    *first = i;
    return cursor;
}

/* Draws the last layer of the frame: soft focus and the window fonts. */
void SzGame_ModeDrawLast(void)
{
    struct DotrModeLastView *view = &D_00317250_1a98b0;
    struct DotrModeLastColour colour;
    int page;
    unsigned int count;
    struct DotrModeLastPacket packet;
    int n;
    int *texture;
    int x;
    int a;
    int y;
    int i;
    DotrDrawWord cursor;
    char *text;
    unsigned char alpha;

    func_001AAF60_b(1);
    if (D_00317250_1a98b0.mode < 3 && view->busy == 0) {
        return;
    }
    if (view->enabled) {
        cursor = SzDuel_StartWindowSessionWithPalette_Pipe(RhBase_GetVifPacketArea(), 0);
        SzDuel_SetWindowDefPrioZ(0xffffff);
        texture = func_001AF140_b(6);
        if (texture) {
            count = view->counter;
            page = count / 560 % 5;
            n = count % 560;
            x = (page < 3 ? 200 : 80) + page % 3 * 18;
            y = page < 3 ? 136 : 128;
            text = D_002BE815;
            alpha = view->busy ? view->busy : (count < 128 ? count : 128);
            colour = D_0028FF20;
            a = view->alpha + 64;
            a = a < 128 ? a : 128;
            colour.b[3] = (alpha * a) >> 7;
            ((struct DotrCursorPacketHeader *)packet.header)->unknown_02 = 38;
            ((struct DotrCursorPacketHeader *)packet.header)->unknown_00 = 5;
            ((struct DotrCursorPacketHeader *)packet.header)->unknown_08 = 0x42421;
            ((struct DotrCursorPacketHeader *)packet.header)->unknown_04 = 0;
            ((struct DotrCursorPacketHeader *)packet.header)->unknown_02 |= 0x800;
            ExAssignTexture((struct DotrCursorPacketHeader *)packet.header, texture, 0);
            func_002086D0_b((struct DotrCursorPacketHeader *)packet.header, func_00208D00_b(0));
            ((struct DotrCursorSlotUv *)&packet.vertex[0].uv)->u = (x << 4) + 8;
            ((struct DotrCursorSlotUv *)&packet.vertex[0].uv)->v = (y << 4) + 8;
            ((struct DotrCursorSlotUv *)&packet.vertex[1].uv)->u = ((x + 18) << 4) + 8;
            ((struct DotrCursorSlotUv *)&packet.vertex[1].uv)->v = ((y + 24) << 4) + 8;
            packet.colour[0] = 128;
            packet.colour[1] = 128;
            packet.colour[2] = 128;
            packet.colour[3] = alpha;
            packet.unknown_14 = 1.0f;
            packet.vertex[0].xyz.z = 0xffffff;
            packet.vertex[0].xyz.f = 0;
            packet.vertex[1].xyz.z = 0xffffff;
            packet.vertex[1].xyz.f = 0;
            i = 0;
            cursor = Cells(cursor, &packet, &i, n);
            if ((unsigned int)n < view->counter) {
                page = (page + 4) % 5;
                x = (page < 3 ? 200 : 80) + page % 3 * 18;
                y = page < 3 ? 136 : 128;
                ((struct DotrCursorSlotUv *)&packet.vertex[0].uv)->u = (x << 4) + 8;
                ((struct DotrCursorSlotUv *)&packet.vertex[0].uv)->v = (y << 4) + 8;
                ((struct DotrCursorSlotUv *)&packet.vertex[1].uv)->u = ((x + 18) << 4) + 8;
                ((struct DotrCursorSlotUv *)&packet.vertex[1].uv)->v = ((y + 24) << 4) + 8;
                cursor = Cells(cursor, &packet, &i, 560);
            }
            cursor = SzDuel_DrawWindow_Font_Pipe(cursor, 320, 212, 2, 3, func_0019BEF0(text), text, colour.b);
            view->alpha += view->step * 4;
            if (view->alpha <= 0 || view->alpha >= 128) {
                view->step = -view->step;
            }
            if (view->busy) {
                view->busy -= 4;
            }
            view->counter++;
        }
        RhBase_SetVifPacketArea(ExSortSoftFocus_Pipe(SzDuel_FinishWindowSession_Pipe(cursor), 0, 0, 0, 0, 12, 0));
        

        return;
    }
}

typedef struct {
    u16 loops;
    u16 primitive;
    u32 flags;
    u64 registers;
} Tag_001A9F50;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001A9F50;

typedef struct {
    Tag_001A9F50 tag;
    u8 r, g, b, a;
    f32 q;
    f32 s0, t0;
    Vertex_001A9F50 xyz0;
    f32 s1, t1;
    Vertex_001A9F50 xyz1;
    u64 extra[4];
} Sprite_001A9F50;

/* Debug: loads TIM2 picture `tex` into GS memory and draws it centred at (posX, posY), at twice its size if `doubleSize`. */
void lSzGame_TEXTURE_TEST(void *tex, s32 posX, s32 posY, s32 doubleSize) {
    Sprite_001A9F50 sprite __attribute__((aligned(8)));
    s32 centerX;
    s32 centerY;
    s32 halfWidth;
    s32 halfHeight;
    u16 width;
    u16 height;
    s32 gsAddress;
    u16 textureWidth;
    u16 textureHeight;
#ifndef DOTR_DREAMCAST
    extern s32 SzText_InitClutManage();
#endif

    width = *(u16 *)((u8 *)tex + 0x54);
    height = *(u16 *)((u8 *)tex + 0x56);
    centerX = posX + 0x800;
    centerY = posY + 0x800;
    halfWidth = width >> 1;
    halfHeight = height >> 1;
    if (doubleSize != 0) {
        halfWidth *= 2;
        halfHeight *= 2;
    }
    ExFlushTexture();
    gsAddress = RhBase_GetUserGsAddress();
    gsAddress += SzText_InitClutManage(gsAddress, 1);
    SzText_Load((s32)tex, gsAddress, 0);
    ExFlushTexture();
    ((Tag_001A9F50 *)&sprite.tag)->primitive = 0x26;
    ((Tag_001A9F50 *)&sprite.tag)->loops = 5;
    ((Tag_001A9F50 *)&sprite.tag)->registers = 0x42421;
    ((Tag_001A9F50 *)&sprite.tag)->flags = 0;
    ExAssignAlpha(&sprite, ExGetAlphaVal(0));
    ExAssignTexture(&sprite, tex, 0);
    sprite.r = 0x80;
    sprite.g = 0x80;
    sprite.b = 0x80;
    sprite.a = 0x80;
    sprite.q = 1.0f;
    textureWidth = 0x10;
    textureHeight = 0x10;
    while (width > textureWidth) {
        textureWidth <<= 1;
    }
    while (height > textureHeight) {
        textureHeight <<= 1;
    }
    sprite.s0 = 0.0f;
    sprite.t0 = 0.0f;
    sprite.s1 = (f32)width / (f32)textureWidth;
    sprite.t1 = (f32)height / (f32)textureHeight;
    sprite.xyz0.x = ((centerX - halfWidth) << 4) - 8;
    sprite.xyz0.y = ((centerY - halfHeight) << 4) - 8;
    sprite.xyz0.z = 0xFFFFF8;
    sprite.xyz0.fog = 0;
    sprite.xyz1.x = ((centerX + halfWidth) << 4) - 8;
    sprite.xyz1.y = ((centerY + halfHeight) << 4) - 8;
    sprite.xyz1.z = 0xFFFFF8;
    sprite.xyz1.fog = 0;
    ExSortPrim(&sprite, 0, 0);
}
#endif

typedef struct {
    u8 unused0 : 4;
    u8 mode : 2;
    u8 unused6 : 2;
} Mode_001AA260;

typedef struct {
    s8 unused0 : 4;
    s8 pending : 1;
    s8 busy : 1;
    s8 unused6 : 2;
} Flags_001AA260;

typedef struct {
    s8 enabled : 1;
    s8 unused1 : 7;
} Toggle_001AA260;

typedef struct {
    u8 pad000[0xC];
    s32 field00C;
    u8 pad010[0x180];
    s32 field190;
    u8 pad194[0x5C];
    s8 entries[0x1C];
    u8 red;
    u8 green;
    u8 blue;
    u8 alpha;
    u8 pad210[4];
    s32 x;
    s32 y;
    u8 pad21C[3];
    s8 selection;
    s8 entry;
    s8 field221;
    u8 index;
    u8 pad223[5];
    u8 wait;
    u8 pad229[3];
    Mode_001AA260 mode;
    u8 pad22D;
    Flags_001AA260 flags;
    Toggle_001AA260 toggle;
} State_001AA260;

#ifdef DOTR_DREAMCAST
#define func_00237730 TkCamp_Act
#else
void func_00237730(void);
#endif

#ifdef DOTR_DREAMCAST
/* Only the asset owners are repeatable. Never re-enter ModeAct, advance
 * the loading animation or tick the sound sequencer within this slice. */
static int poll_scene_assets(int (*poll)(void)) {
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
    const uint64_t start = dotr_game_elapsed_us();
    /* Spend part of the first field's unused wait on the visible loading
     * screen. Leave time for capture and submission, and do not grant
     * another full slice to each owner when several finish in one tick. */
    const int loading = CurrentMode.state == 3 && D_00317250_1a98b0.enabled;
    const uint64_t deadline = loading ? 12000u : start + 4000u;
    const unsigned attempts = loading ? 24 : 8;
    for (unsigned i = 0; i < attempts; ++i) {
        if (i) {
            if (dotr_game_elapsed_us() >= deadline)
                break;
            SzFile_DoRequestS();
            thd_pass();
            if (dotr_game_elapsed_us() >= deadline)
                break;
            if (SzFile_InqRequestEx() != 0)
                continue;
        }
        const int status = poll();
        if (status != -EAGAIN)
            return status;
    }
    return -EAGAIN;
#else
    return poll();
#endif
}
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
int dotr_game_campaign_step(void) {
    /* Keep the last scanout while the map streams. Only the asset poll
     * is repeatable; the departure script and slot 30 booking are not.
     * Before entry completes the script itself must retry world switch. */
    if (dotr_map_departing() && dotr_map_route_active())
        return poll_scene_assets(dotr_campaign_map_poll);
    return dotr_campaign_map_step();
}
#endif
#endif

/* Runs one frame of the current game mode, then the models, camera, effects and fades they share. */
void SzGame_ModeAct(void) {
    extern void SzGame_ReqBGM();
    State_001AA260 *state;
    s64 event;
    s32 i;
    s32 position;
    s32 j0;
    s32 j5;
    s32 j12;
    s32 step;

    state = (State_001AA260 *)&gameState;
    event = SzGame_GetMode(0);
    switch (CurrentMode.state) {
    case 3:
        if (SzFile_InqRequestEx() != 0) {
            return;
        }
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_FIRST_PRACTICE)
#ifdef DOTR_DREAMCAST_DECK_EDIT
        if(event == 6 || event == 8 || event == 9 || event == 13 || event == 15) {
            const int status = poll_scene_assets(dotr_deck_poll);
            if(status == -EAGAIN) return;
            if(status) dotr_native_unsupported("deck window readiness");
        }
#endif
        if(event == 7 && viewer_loading) {
            const int status = poll_scene_assets(dotr_viewer_poll);
            if(status == -EAGAIN)
                return;
            if(status) {
                viewer_wait(dotr_viewer_leave, "viewer load retirement");
                dotr_native_unsupported("viewer model readiness");
            }
            SzDuel_Init3DView(-1);
            viewer_loading = false;
        }
#endif
#ifdef DOTR_DREAMCAST
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
        if (event == 11) {
            const int status = poll_scene_assets(dotr_campaign_map_poll);
            if (status == -EAGAIN)
                return;
            if (status < 0)
                dotr_native_unsupported("campaign map readiness");
        }
#endif
        if (event == 1) {
            const int status = poll_scene_assets(dotr_practice_mode_poll);
            if (status == -EAGAIN)
                return;
            if (status < 0)
                dotr_native_unsupported("practice model readiness");
        }
#endif
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
        if (event == 11) {
#ifndef DOTR_NATIVE_TEXTURES
            if (opening_pictures_pending) {
                if (!opening_pictures_ready())
                    return;
                opening_pictures_pending = false;
            }
#endif
            const int stone_status = poll_scene_assets(dotr_campaign_opening_mode_poll);
            if (stone_status == -EAGAIN)
                return;
            if (stone_status < 0)
                dotr_native_unsupported("opening stone readiness");
        }
#endif
        if (state->field190 != 0) {
            SzGame_ReqBGM(event, 1);
        }
        if (state->flags.pending != 0) {
            state->wait = 0x80;
        }
        state->mode.mode--;
        return;
    case 2:
        if (((displayControlFlags.enabled != 0 ? 1 : 0) != 0) && (SzSound_IsLoadingBGM() != 0)) {
            return;
        }
        switch (event) {
        case 1:
#ifndef DOTR_NATIVE_TEXTURES
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
            /* Phase 3 has published both HUD portraits and the VQ gallery. */
            if (dotr_practice_mode_active()) {
                const int status = dotr_text_prepare_native_practice();
                if (status == -EAGAIN) return;
                if (status) dotr_native_unsupported("practice picture retirement");
                break;
            }
#endif
            SzText_LoadMerge(4, 1);
            SzText_LoadMerge(1, 0);
            SzText_LoadMerge(2, 0);
            SzText_LoadMerge(3, 0);
#endif
            break;
        case 6:
        case 8:
#ifdef DOTR_DREAMCAST_DECK_EDIT
        {
            const int status = dotr_text_prepare_native_gallery();
            if(status == -EAGAIN) return;
            if(status) dotr_native_unsupported("deck picture retirement");
            break;
        }
#else
            SzText_LoadMerge(0, 0);
            break;
#endif
        }
        state->mode.mode--;
        return;
    case 1:
        if (state->wait != 0) {
            return;
        }
#ifdef DOTR_DREAMCAST_FIRST_PRACTICE
        /* Do not reveal the setup camera and then cover it a second time.
         * Only the three lessons have their own first-turn fade. */
        if(event == 1 && duelState.s.step == 0 && dotr_practice_mode_active() &&
           dotr_lesson_pair(DUEL_PLAYER(0)->duelistId, DUEL_PLAYER(1)->duelistId))
            SzFade_Destroy(1);
        else
#endif
            SzFade_SetPauseFlag(1, 0);
        state->field00C = 0;
        break;
    }

    if (SzSound_IsStandby() != 0) {
        for (i = 0; i < 2; i++) {
            position = SzBattle_InqEntry(i);
            if (position < 0) {
                continue;
            }
            SzModel_ReqSE(i + 2, SzDuel_GetUnitModelID(position >> 8, position & 0xFF));
        }
        SzEffect_ReqSE();
    }
#ifdef DOTR_DREAMCAST
    dotr_szmodel_advance_all();
#else
    i = 0;
    do {
        SzModel_Motion(i);
        i++;
    } while (i < 0x54);
#endif
    SzEffect_TrimModule();
    if (SzFade_IsDoing(1) != 0) {
        return;
    }
    switch (event) {
    case -3:
        break;
    case -2:
    case -1:
        SzGame_DEBUGMENU();
        break;
    case 0:
        SzDebug_Act();
        if (SzDebug_IsEffect() == 0) {
            j0 = 0;
            do {
                SzModel_Act(j0);
                j0++;
            } while (j0 < 0x54);
        }
        SzView_Act(0);
        break;
    case 1:
        do {
        } while (SzDuel_Act() != 0);
        break;
    case 5:
        SzDebug_Act();
        if (SzDebug_IsEffect() == 0) {
            j5 = 0;
            do {
                SzModel_Act(j5);
                j5++;
            } while (j5 < 0x54);
        }
        SzView_Act(0);
        break;
    case 6:
        SzDuel_ActBuildDeck();
        break;
    case 7:
        SzDuel_Act3DView();
        break;
    case 8:
        SzDuel_ActTrade();
        break;
    case 9:
        SzDuel_ActCustomDuel();
        break;
    case 36:
        lSzGame_ActMemCheck();
        break;
    case 10:
        lSzGame_ActTitle();
        break;
    case 11:
        func_00237730();
        ShFace_Act();
        break;
    case 12:
        SzDebug_Act();
        if (SzDebug_IsEffect() == 0) {
            j12 = 0;
            do {
                SzModel_Act(j12);
                j12++;
            } while (j12 < 0x54);
        }
        SzView_Act(0);
        break;
    case 13:
        SzDuel_ActMapEdit();
        break;
    case 18:
        SzDuel_ActCardTest();
        break;
    case 19:
        SzView_ActCamera();
        SzView_Act(0);
        break;
    case 14:
        ShFace_Act();
        break;
    case 15:
        ShSlot_Act();
        break;
    case 17:
        step = 1;
        if (SzPad_Check(0, 0, 0x10) != 0) {
            state->toggle.enabled = (s8)(state->toggle.enabled != 0 ? 0 : 1);
        }
        if (SzPad_Check(0, 1, 0x20) != 0) {
            step = 2;
        }
        if (SzPad_Check(0, 1, 0x80) != 0) {
            step = 2;
        }
        if (SzPad_Check(0, 1, 0xF000) != 0) {
            if (SzPad_Check(0, 1, 0x8000) != 0) {
                state->x -= step;
            }
            if (SzPad_Check(0, 1, 0x2000) != 0) {
                state->x += step;
            }
            if (SzPad_Check(0, 1, 0x1000) != 0) {
                state->y -= step;
            }
            if (SzPad_Check(0, 1, 0x4000) != 0) {
                state->y += step;
            }
        }
        if (SzPad_Check(1, 1, 0x1000) != 0) {
            if (SzPad_Check(1, 2, 0x80) != 0) {
                if (state->alpha > 0) {
                    state->alpha--;
                }
            }
            if (SzPad_Check(1, 2, 0x20) != 0) {
                if (state->alpha < 0xFF) {
                    state->alpha++;
                }
            }
        } else {
            if (SzPad_Check(1, 2, 0x81) != 0) {
                if (state->blue > 0) {
                    state->blue--;
                }
            }
            if (SzPad_Check(1, 2, 0x22) != 0) {
                if (state->blue < 0xFF) {
                    state->blue++;
                }
            }
            if (SzPad_Check(1, 2, 0x41) != 0) {
                if (state->green > 0) {
                    state->green--;
                }
            }
            if (SzPad_Check(1, 2, 0x12) != 0) {
                if (state->green < 0xFF) {
                    state->green++;
                }
            }
            if (SzPad_Check(1, 2, 5) != 0) {
                if (state->red > 0) {
                    state->red--;
                }
            }
            if (SzPad_Check(1, 2, 10) != 0) {
                if (state->red < 0xFF) {
                    state->red++;
                }
            }
        }
        if (SzPad_Check(0, 0, 0x20) != 0) {
            state = (State_001AA260 *)&gameState;
            if ((modeIndex - 1) >= 0) {
                SzFade_Entry(0, 1, 1, 0, 0x3C, 0);
                state->selection = -2;
                state->entry = state->entries[state->index];
                state->field221 = -1;
                if (state->entries[state->index + 1] < 2) {
                    SzGame_ReqBGM(-2, 1);
                }
            }
        }
        break;
    }
}

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct DotrBgmGame {
    unsigned char unknown_000[316];
    int stage;
    int flag;
    unsigned char unknown_144[8];
    int place;
};
#ifdef DOTR_DREAMCAST
#define D_00317250_1aaaf0 (*(struct DotrBgmGame *)(void *)&gameState)
#define func_00217A10_b SzSound_StopBGM
#else
extern struct DotrBgmGame D_00317250_1aaaf0;
extern int func_00217A10_b(int n);
#endif

/* Asks for background music `n` (-2: the current mode's own music). */
void SzGame_ReqBGM(int n, int b)
{
    int stage;
    int flag;
    int bgm;
    struct DotrBgmGame *g;

    g = &D_00317250_1aaaf0;
    switch (n % 1000) {
    case -2:
    case -1:
        func_00217A10_b(256);
        return;
    case 0:
        SzSound_PlayBGM(7, b);
        break;
    case 1:
        stage = g->stage;
        flag = g->flag;
        switch (stage) {
        case 0:
            stage = 7;
            break;
        case 1:
            stage = 10;
            break;
        case 19:
            stage = 11;
            break;
        case 20:
            stage = 12;
            break;
        case 21:
            stage = 44;
            break;
        default:
            if (stage < 22) {
                if (flag) {
                    stage = 9;
                } else {
                    stage = 8;
                }
            } else {
                stage = 40;
            }
            break;
        }
        if (stage >= 0) {
            stage = n / 1000 * 1000 + stage;
            SzSound_PlayBGM(stage, b);
        }
        break;
    case 2:
    case 3:
    case 4:
        break;
    case 5:
        bgm = -1;
        switch (g->place) {
        case 7:
            bgm = 13;
            break;
        case 3:
            bgm = 14;
            break;
        case 2:
            bgm = 15;
            break;
        case 4:
            bgm = 16;
            break;
        case 0:
            bgm = 17;
            break;
        case 1:
            bgm = 18;
            break;
        case 9:
            bgm = 19;
            break;
        case 5:
            bgm = 20;
            break;
        case 6:
            bgm = 21;
            break;
        case 8:
            bgm = 22;
            break;
        }
        if (bgm >= 0) {
            SzSound_PlayBGM(bgm, b);
        }
        break;
    case 6:
        SzSound_PlayBGM(5, b);
        break;
    case 7:
        SzSound_PlayBGM(5, b);
        break;
    case 8:
        SzSound_PlayBGM(41, b);
        break;
    case 9:
        SzSound_PlayBGM(3, b);
        break;
    case 10:
        SzSound_PlayBGM(2, b);
        break;
    case 11:
    case 12:
    case 13:
    case 14:
        break;
    case 15:
        SzSound_PlayBGM(21, b);
        break;
    }
}

/* Ends game mode `mode`. */
void SzGame_ModeTerm(s32 mode) {
    extern void SzDuel_InitCustomDuel(s32);
    s8 *data = (s8 *)&gameState;

    switch (mode) {
    case 1:
        SzDuel_Term();
        if (data[0x21F] == 9) {
            SzDuel_InitCustomDuel(-1);
        }
        break;
    case 5:
        SzBattle_Term();
        break;
    case 6:
        SzDuel_TermBuildDeck();
        if (data[0x21F] == 9) {
            SzDuel_InitCustomDuel(-1);
        }
        break;
    case 7:
        SzDuel_Term3DView();
        break;
    case 8:
        SzDuel_TermTrade();
        break;
    case 9:
        SzDuel_TermCustomDuel();
        break;
    case 0x24:
        lSzGame_TermMemCheck();
        break;
    case 0xA:
        lSzGame_TermTitle();
        break;
    case 0xB:
        TkCamp_Term();
        ShFace_Term();
        break;
    case 0xC:
        SzEvent_Term();
        break;
    case 0xD:
        SzDuel_TermMapEdit();
        break;
    case 0xE:
        ShFace_Term();
        break;
    case 0xF:
        ShSlot_Term();
        if (data[0x21F] == 9) {
            SzDuel_InitCustomDuel(-1);
        }
        break;
    case 0x13:
        SzBattle_Term();
        SzView_TermCamera();
        break;
    }
}

typedef struct {
    u8 pad[0x1F1];
    s8 values[0x2D];
    s8 negative;
    s8 zero;
    u8 pad220[2];
    u8 selected;
} State_001AAF60;

/* The current game mode when `which` > 0; other values read the state's two other mode bytes. */
s64 SzGame_GetMode(s32 which) {
    s8 value;
    State_001AAF60 *state = (State_001AAF60 *)&gameState;

    if (which > 0) {
        value = state->values[state->selected];
    } else if (which < 0) {
        value = state->negative;
    } else {
        value = state->zero;
    }
    return value;
}

typedef struct Flags2D_001AAFA0 {
    u8 first : 3;
    u8 second : 3;
    u8 high : 2;
} Flags2D_001AAFA0;

typedef struct Flags2E_001AAFA0 {
    u8 value : 3;
    u8 bit3 : 1;
    u8 high : 4;
} Flags2E_001AAFA0;

/* Starts memory-card job `job` (load, save, check, custom, trade). */
void SzGame_InitMemCardProc(s32 job) {
    extern char D_002BE7D0[];
    extern char D_002BE821[];
    s8 *data = (s8 *)&gameState;

    switch (job) {
    case 0:
#ifdef DOTR_DC_VMU_FILE_PICKER
        if(!load_pending)
#endif
            TkMc_Load_Main(1);
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 2;
        break;
    case 1: {
#ifndef DOTR_DREAMCAST
        u8 path[128];

        func_0019B648(path, D_002BE821, (s32)SzFile_GetEnv((s32)D_002BE7D0));
        SzFile_ReadRequestParam(0, 0, (s32)path, GAME_DATA_COPY_ADDR, -1, 0, -1, 0, 0);
#endif
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 1;
        break;
    }
    case 2: {
#ifndef DOTR_DREAMCAST
        u8 path[128];

        func_0019B648(path, D_002BE821, (s32)SzFile_GetEnv((s32)D_002BE7D0));
        SzFile_ReadRequestParam(0, 0, (s32)path, GAME_DATA_COPY_ADDR, -1, 0, -1, 0, 0);
#endif
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 1;
        break;
    }
    case 3:
        TkMc_Custom_Main(1);
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 1;
        break;
    case 4:
        TkMc_Trade_Load_Main(1);
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 1;
        break;
    case 5:
        TkMc_Trade_Save_Main(1);
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 1;
        break;
    case 6:
        TkMc_Check_Main(1);
        ((Flags2E_001AAFA0 *)(data + 0x22E))->value = 1;
        break;
    }
    *(s16 *)(data + 0x21C) = 0;
    ((Flags2D_001AAFA0 *)(data + 0x22D))->second = job;
    ((Flags2E_001AAFA0 *)(data + 0x22E))->bit3 = (job == 2) ? 1 : 0;
}

typedef struct Flags2D_001AB1D0 {
    u8 first : 3;
    u8 second : 3;
    u8 high : 2;
} Flags2D_001AB1D0;

typedef struct Flags2E_001AB1D0 {
    u8 value : 3;
    u8 bit3 : 1;
    u8 high : 4;
} Flags2E_001AB1D0;

#define F2D ((Flags2D_001AB1D0 *)(data + 0x22D))
#define F2E ((Flags2E_001AB1D0 *)(data + 0x22E))
#define RESULT (*(s32 *)(data + 0x210))
#define CODE (*(u16 *)(data + 0x21C))

#ifdef DOTR_DC_VMU_FILE_PICKER
enum {
    VMU_A = 0x40, VMU_B = 0x20,
    VMU_UP = 0x1000, VMU_DOWN = 0x4000,
    VMU_LEFT = 0x8000, VMU_RIGHT = 0x2000
};

static union {
    struct dotr_vmu_save_output save;
    struct dotr_vmu_load_output load;
} vmu_menu;
static unsigned vmu_sequence, vmu_focus, vmu_popup_kind;
static bool save_active, save_show, load_active;
static bool vmu_presented, vmu_presented_sent;

static void vmu_menu_new_sequence(void) {
    if(++vmu_sequence == 0)
        ++vmu_sequence;
    vmu_presented = vmu_presented_sent = false;
}

static void vmu_menu_move(unsigned count, unsigned back, unsigned next) {
    if(!count) {
        vmu_focus = 0;
        return;
    }
    if(vmu_focus >= count)
        vmu_focus = count - 1;
    unsigned previous = vmu_focus;
    if(SzPad_Check(0, 0, back))
        vmu_focus = (vmu_focus + count - 1) % count;
    else if(SzPad_Check(0, 0, next))
        vmu_focus = (vmu_focus + 1) % count;
    if(previous != vmu_focus)
        SzSound_PlaySE(0, 3);
}

static dotr_vmu_picker_key_t vmu_select(const struct dotr_vmu_picker_view *view,
                                         bool choose_card, bool accept) {
    if(choose_card) {
        vmu_menu_move(view->card_count, VMU_LEFT, VMU_RIGHT);
        return accept && view->card_count ? view->cards[vmu_focus].key : 0;
    }
    vmu_menu_move(DOTR_VMU_PICKER_SAVE_SLOTS, VMU_UP, VMU_DOWN);
    return accept ? dotr_vmu_picker_slot_key(view, vmu_focus) : 0;
}

static s32 save_menu_act(s8 *data, bool begin) {
    enum dotr_vmu_save_stage previous = begin ? DOTR_VMU_SAVE_CLOSED : vmu_menu.save.stage;
    struct dotr_vmu_save_input input = {0};
    if(begin) {
        vmu_menu_new_sequence();
        vmu_focus = 0;
        save_active = true;
        input.action = DOTR_VMU_SAVE_BEGIN;
    } else {
        bool accept = SzPad_Check(0, 0, VMU_A) != 0;
        bool back = SzPad_Check(0, 0, VMU_B) != 0;
        const struct dotr_vmu_picker_view *view = &vmu_menu.save.view;
        switch(previous) {
        case DOTR_VMU_SAVE_PICK_CARD:
            input.key = vmu_select(view, true, accept);
            if(input.key)
                input.action = DOTR_VMU_SAVE_SELECT_CARD;
            break;
        case DOTR_VMU_SAVE_PICK_FILE:
            input.key = vmu_select(view, false, accept);
            if(input.key)
                input.action = DOTR_VMU_SAVE_SELECT_FILE;
            break;
        case DOTR_VMU_SAVE_OVERWRITE:
            if(SzPad_Check(0, 0, VMU_LEFT | VMU_RIGHT)) {
                unsigned yes = SzPad_Check(0, 0, VMU_LEFT) != 0;
                if(F2E->bit3 != yes)
                    SzSound_PlaySE(0, 3);
                F2E->bit3 = yes;
            } else if(accept) {
                input.action = F2E->bit3 ? DOTR_VMU_SAVE_OVERWRITE_YES : DOTR_VMU_SAVE_BACK;
            }
            break;
        case DOTR_VMU_SAVE_NO_VMU:
        case DOTR_VMU_SAVE_NO_SPACE:
        case DOTR_VMU_SAVE_COMPLETE:
        case DOTR_VMU_SAVE_FAILED:
            if(accept || back)
                input.action = DOTR_VMU_SAVE_ACKNOWLEDGE;
            break;
        case DOTR_VMU_SAVE_SAVING:
            if(vmu_presented && !vmu_presented_sent) {
                input.action = DOTR_VMU_SAVE_PRESENTED;
                vmu_presented_sent = true;
            }
            break;
        default:
            break;
        }
        if(back && (previous == DOTR_VMU_SAVE_PICK_CARD ||
                    previous == DOTR_VMU_SAVE_PICK_FILE ||
                    previous == DOTR_VMU_SAVE_CHECKING ||
                    previous == DOTR_VMU_SAVE_OVERWRITE))
            input.action = DOTR_VMU_SAVE_BACK;
        input.revision = view->revision;
        if(input.action == DOTR_VMU_SAVE_BACK)
            SzSound_PlaySE(0, 5);
        else if(input.action != DOTR_VMU_SAVE_POLL && input.action != DOTR_VMU_SAVE_PRESENTED)
            SzSound_PlaySE(0, 4);
    }

    dotr_vmu_save_menu_frame(&input, &vmu_menu.save);
    if(vmu_menu.save.stage != previous) {
        if(vmu_menu.save.stage == DOTR_VMU_SAVE_PICK_CARD ||
           (vmu_menu.save.stage == DOTR_VMU_SAVE_PICK_FILE &&
            previous != DOTR_VMU_SAVE_OVERWRITE && previous != DOTR_VMU_SAVE_CHECKING))
            vmu_focus = 0;
        if(vmu_menu.save.stage == DOTR_VMU_SAVE_OVERWRITE)
            F2E->bit3 = 0;
    }
    F2E->value = 2;
    CODE = 0;
    RESULT = -1;
    s32 kind = 6;
    switch(vmu_menu.save.stage) {
    case DOTR_VMU_SAVE_PICK_CARD:
    case DOTR_VMU_SAVE_PICK_FILE:
        break;
    case DOTR_VMU_SAVE_CHECKING:
        kind = 5;
        RESULT = 0x9B2;
        break;
    case DOTR_VMU_SAVE_OVERWRITE:
        kind = 7;
        RESULT = 0x9D9 | (F2E->bit3 ? 0x8000 : 0);
        break;
    case DOTR_VMU_SAVE_SAVING:
        kind = 5;
        RESULT = 0x9D4;
        break;
    case DOTR_VMU_SAVE_NO_VMU: RESULT = 0x9B5; break;
    case DOTR_VMU_SAVE_NO_SPACE: RESULT = 0x9BA; break;
    case DOTR_VMU_SAVE_COMPLETE:
        RESULT = 0x9D7;
        CODE = 0x100;
        break;
    case DOTR_VMU_SAVE_FAILED: RESULT = 0x9D8; break;
    case DOTR_VMU_SAVE_CLOSED:
        save_active = save_show = false;
        F2E->value = 0;
        SzDuel_CloseMsgPopup();
        if(previous == DOTR_VMU_SAVE_COMPLETE)
            CODE = 0x100;
        return previous == DOTR_VMU_SAVE_COMPLETE ? 1 : 2;
    }
    if(RESULT < 0)
        SzDuel_CloseMsgPopup();
    else {
        vmu_popup_kind = kind + 15;
        SzDuel_OpenMsgPopup(kind, 0, 0, RESULT);
    }
    return 0;
}

static s32 load_menu_act(s8 *data) {
    enum dotr_vmu_load_stage previous = load_pending ? DOTR_VMU_LOAD_CLOSED : vmu_menu.load.stage;
    struct dotr_vmu_load_input input = {0};
    if(load_pending) {
        load_pending = false;
        load_active = true;
        vmu_menu_new_sequence();
        vmu_focus = 0;
        input.action = DOTR_VMU_LOAD_BEGIN;
    } else {
        bool accept = SzPad_Check(0, 0, VMU_A) != 0;
        bool back = SzPad_Check(0, 0, VMU_B) != 0;
        const struct dotr_vmu_picker_view *view = &vmu_menu.load.view;
        switch(previous) {
        case DOTR_VMU_LOAD_PICK_CARD:
        case DOTR_VMU_LOAD_PICK_FILE: {
            bool choose_card = previous == DOTR_VMU_LOAD_PICK_CARD;
            input.key = vmu_select(view, choose_card, accept);
            if(input.key) {
                input.action = choose_card ? DOTR_VMU_LOAD_SELECT_CARD : DOTR_VMU_LOAD_SELECT_FILE;
                input.revision = view->revision;
            }
            if(back)
                input.action = DOTR_VMU_LOAD_BACK;
            break;
        }
        case DOTR_VMU_LOAD_CHECKING:
            if(back)
                input.action = DOTR_VMU_LOAD_BACK;
            break;
        case DOTR_VMU_LOAD_LOADING:
            if(vmu_presented && !vmu_presented_sent) {
                input.action = DOTR_VMU_LOAD_PRESENTED;
                vmu_presented_sent = true;
            } else if(back && !vmu_presented_sent) {
                input.action = DOTR_VMU_LOAD_BACK;
            }
            break;
        case DOTR_VMU_LOAD_NO_VMU:
        case DOTR_VMU_LOAD_COMPLETE:
        case DOTR_VMU_LOAD_FAILED:
            if(accept || back)
                input.action = DOTR_VMU_LOAD_ACKNOWLEDGE;
            break;
        case DOTR_VMU_LOAD_CLOSED:
            break;
        }
        if(input.action == DOTR_VMU_LOAD_BACK)
            SzSound_PlaySE(0, 5);
        else if(input.action != DOTR_VMU_LOAD_POLL && input.action != DOTR_VMU_LOAD_PRESENTED)
            SzSound_PlaySE(0, 4);
    }

    dotr_vmu_load_menu_frame(&input, &vmu_menu.load);
    if(vmu_menu.load.stage != previous) {
        if(vmu_menu.load.stage == DOTR_VMU_LOAD_LOADING)
            vmu_menu_new_sequence();
        if(vmu_menu.load.stage == DOTR_VMU_LOAD_PICK_CARD ||
           vmu_menu.load.stage == DOTR_VMU_LOAD_PICK_FILE)
            vmu_focus = 0;
    }
    F2E->value = 2;
    CODE = 0;
    RESULT = -1;
    s32 kind = 6;
    switch(vmu_menu.load.stage) {
    case DOTR_VMU_LOAD_PICK_CARD:
    case DOTR_VMU_LOAD_PICK_FILE:
        break;
    case DOTR_VMU_LOAD_CHECKING:
        kind = 5;
        RESULT = 0x9B2;
        break;
    case DOTR_VMU_LOAD_LOADING:
        kind = 5;
        RESULT = 0x9C3;
        break;
    case DOTR_VMU_LOAD_NO_VMU: RESULT = 0x9B5; break;
    case DOTR_VMU_LOAD_COMPLETE: RESULT = 0x9C6; break;
    case DOTR_VMU_LOAD_FAILED: RESULT = 0x9C7; break;
    case DOTR_VMU_LOAD_CLOSED:
        load_active = false;
        F2E->value = 0;
        SzDuel_CloseMsgPopup();
        if(previous == DOTR_VMU_LOAD_COMPLETE) {
            CODE = 0x100;
            return 1;
        }
        return 2;
    }
    if(RESULT < 0)
        SzDuel_CloseMsgPopup();
    else {
        vmu_popup_kind = kind + 15;
        SzDuel_OpenMsgPopup(kind, 0, 0, RESULT);
    }
    return 0;
}

static void vmu_layer_picker(dotr_vmu_layer_t *layer,
                             const struct dotr_vmu_picker_view *view, bool choose_card) {
    layer->pick = true;
    layer->picker = *view;
    layer->focus = vmu_focus;
    if(choose_card) {
        layer->focus = -1;
        layer->picker.row_count = 0;
        layer->picker.selected_card = vmu_focus < view->card_count ?
            vmu_focus : DOTR_VMU_PICKER_NO_CARD;
    }
}

int dotr_game_vmu_layer(dotr_vmu_layer_t *layer) {
    if(!layer)
        return -EINVAL;
    if(!save_show && !load_active)
        return 0;
    *layer = (dotr_vmu_layer_t){0};
    layer->sequence = vmu_sequence;
    layer->progress = (save_active && vmu_menu.save.stage == DOTR_VMU_SAVE_SAVING) ||
                      (load_active && vmu_menu.load.stage == DOTR_VMU_LOAD_LOADING);
    if(save_active && (vmu_menu.save.stage == DOTR_VMU_SAVE_PICK_CARD ||
                       vmu_menu.save.stage == DOTR_VMU_SAVE_PICK_FILE)) {
        vmu_layer_picker(layer, &vmu_menu.save.view, vmu_menu.save.stage == DOTR_VMU_SAVE_PICK_CARD);
        return 1;
    }
    if(load_active && (vmu_menu.load.stage == DOTR_VMU_LOAD_PICK_CARD ||
                       vmu_menu.load.stage == DOTR_VMU_LOAD_PICK_FILE)) {
        vmu_layer_picker(layer, &vmu_menu.load.view, vmu_menu.load.stage == DOTR_VMU_LOAD_PICK_CARD);
        return 1;
    }
    s8 *data = (s8 *)&gameState;
    if(RESULT < 0)
        return 0;
    layer->popups.count = 1;
    layer->popups.selection = (RESULT & 0x8000) != 0;
    layer->popups.dialogs[0] = (dotr_card_popup_t){
        .message = RESULT & 0x7fff, .kind = vmu_popup_kind, .slot = 3,
    };
    return 1;
}

void dotr_game_vmu_presented(unsigned sequence) {
    if(vmu_sequence == sequence &&
       ((save_active && vmu_menu.save.stage == DOTR_VMU_SAVE_SAVING) ||
        (load_active && vmu_menu.load.stage == DOTR_VMU_LOAD_LOADING)))
        vmu_presented = true;
}
#elif defined(DOTR_DREAMCAST)
/* Keep the existing display callback ABI without activating the picker. */
int dotr_game_vmu_layer(dotr_vmu_layer_t *layer) {
    return layer ? 0 : -EINVAL;
}

void dotr_game_vmu_presented(unsigned sequence) {
    (void)sequence;
}
#endif

/* Runs one frame of the memory-card job: shows its messages and asks the player. Returns < 0 when it is done. */
s32 SzGame_ActMemCardProc(void) {
    s8 *data = (s8 *)&gameState;
    s32 prev;
    s32 cancel;
    s32 cmd;
    s32 res;
    s32 old;
    s32 mode;

#ifdef DOTR_DC_VMU_FILE_PICKER
    if(save_active)
        return save_menu_act(data, false);
    save_show = false;
    if(load_pending || load_active)
        return load_menu_act(data);
#endif
    if (((&debugMenupage)[1] & 7)) {
        cmd = 5;
        cancel = 0;
        res = 0;
        prev = F2E->value;
        if (SzFile_InqRequestEx() != 0) {
            return 0;
        }
        mode = F2D->second;
        switch (mode) {
        case 0:
            switch (F2E->value) {
            case 1:
                F2E->value = 2;
            case 2:
            case 3:
            case 4:
                CODE = TkMc_Load_Main(F2E->value - 2);
                res = lSzGame_GetMCardMsg(F2D->second, CODE, &RESULT);
                F2E->value = 2;
                switch (CODE & 0xFF00) {
                case 0:
                    if (res != 0 && SzPad_Check(0, 0, 0xF0) != 0) {
                        SzSound_PlaySE(0, 4);
                        F2E->value = 0;
                        RESULT = -1;
                        cancel = 1;
                    }
                    break;
                case 0x100:
                    F2E->value = 5;
                    break;
                case 0x700:
                    F2E->bit3 = 0;
                    F2E->value = 3;
                    break;
                }
                break;
            case 5:
                res = 1;
                if (SzPad_Check(0, 0, 0xF0) != 0) {
                    SzSound_PlaySE(0, 4);
                    F2E->value = 0;
                    RESULT = -1;
                }
                break;
            }
            break;
        case 1:
        case 2:
            switch (F2E->value) {
            case 1:
                if (mode == 1) {
                    TkMc_Save_Main(1);
                    F2E->value = 2;
                    break;
                }
                res = 2;
                RESULT = 0x9C9;
#ifdef DOTR_DC_VMU_FILE_PICKER
                save_show = true;
                vmu_popup_kind = 22;
#endif
                if (SzPad_Check(0, 0, 0xA000) != 0) {
                    old = F2E->bit3;
                    if (SzPad_Check(0, 0, 0x8000) != 0) {
                        F2E->bit3 = 1;
                    } else {
                        F2E->bit3 = 0;
                    }
                    if (F2E->bit3 != old) {
                        SzSound_PlaySE(0, 3);
                    }
#ifdef DOTR_DC_VMU_FILE_PICKER
                } else if (SzPad_Check(0, 0, VMU_A) != 0) {
#else
                } else if (SzPad_Check(0, 0, 0xC0) != 0) {
#endif
                    SzSound_PlaySE(0, 4);
                    if (F2E->bit3) {
#ifdef DOTR_DC_VMU_FILE_PICKER
                        return save_menu_act(data, true);
#else
                        TkMc_Save_Main(1);
                        F2E->value = 2;
#endif
                    } else {
                        F2E->value = 0;
                        RESULT = -1;
#ifdef DOTR_DC_VMU_FILE_PICKER
                        save_show = false;
#endif
                        cancel = 1;
                    }
                } else if (SzPad_Check(0, 0, 0x20) != 0) {
                    SzSound_PlaySE(0, 5);
                    F2E->value = 0;
                    RESULT = -1;
#ifdef DOTR_DC_VMU_FILE_PICKER
                    save_show = false;
#endif
                    cancel = 1;
                }
                break;
            case 2:
            case 3:
            case 4:
                CODE = TkMc_Save_Main(F2E->value - 2);
                res = lSzGame_GetMCardMsg(F2D->second, CODE, &RESULT);
                F2E->value = 2;
                switch (CODE & 0xFF00) {
                case 0:
                    if (res == 0) {
                    } else if (res == 2) {
                        if (SzPad_Check(0, 0, 0xA000) != 0) {
                            old = F2E->bit3;
                            if (SzPad_Check(0, 0, 0x8000) != 0) {
                                F2E->bit3 = 1;
                            } else {
                                F2E->bit3 = 0;
                            }
                            if (F2E->bit3 != old) {
                                SzSound_PlaySE(0, 3);
                            }
                        } else if (SzPad_Check(0, 0, 0xC0) != 0) {
                            SzSound_PlaySE(0, 4);
                            if (F2E->bit3) {
                                F2E->value = 4;
                            } else if (F2D->second == 1) {
                                cancel = 1;
                                F2E->value = 0;
                                RESULT = -1;
                            } else {
                                prev = F2E->value = 1;
                                F2E->bit3 = 1;
                            }
                        } else if (SzPad_Check(0, 0, 0x20) != 0) {
                            SzSound_PlaySE(0, 5);
                            if (F2D->second == 1) {
                                cancel = 1;
                                F2E->value = 0;
                                RESULT = -1;
                            } else {
                                prev = F2E->value = 1;
                                F2E->bit3 = 1;
                            }
                        }
                    } else if (res == 3) {
                        if (SzPad_Check(0, 0, 0xF0) != 0) {
                            SzSound_PlaySE(0, 4);
                            F2E->value = 4;
                        }
                    } else {
                        if (SzPad_Check(0, 0, 0xF0) != 0) {
                            SzSound_PlaySE(0, 4);
                            if (F2D->second == 1) {
                                cancel = 1;
                                F2E->value = 0;
                                RESULT = -1;
                            } else {
                                prev = F2E->value = 1;
                                F2E->bit3 = 1;
                            }
                        }
                    }
                    break;
                case 0x100:
                    F2E->value = 5;
                    break;
                case 0x700:
                    F2E->bit3 = 0;
                    F2E->value = 3;
                    break;
                }
                break;
            case 5:
                res = 1;
                if (SzPad_Check(0, 0, 0xF0) != 0) {
                    SzSound_PlaySE(0, 4);
                    F2E->value = 0;
                    RESULT = -1;
                }
                break;
            }
            break;
        case 3:
            switch (F2E->value) {
            case 1:
                F2E->value = 2;
            case 2:
            case 3:
            case 4:
                CODE = TkMc_Custom_Main(F2E->value - 2);
                res = lSzGame_GetMCardMsg(F2D->second, CODE, &RESULT);
                F2E->value = 2;
                switch (CODE & 0xFF00) {
                case 0:
                    if (res != 0 && SzPad_Check(0, 0, 0xF0) != 0) {
                        SzSound_PlaySE(0, 4);
                        F2E->value = 0;
                        RESULT = -1;
                        cancel = 1;
                    }
                    break;
                case 0x100:
                case 0x200:
                case 0x300:
                case 0x400:
                case 0x500:
                    F2E->value = 5;
                    break;
                case 0x700:
                    F2E->bit3 = 0;
                    F2E->value = 3;
                    break;
                }
                break;
            case 5:
                res = 1;
                if (SzPad_Check(0, 0, 0xF0) != 0) {
                    SzSound_PlaySE(0, 4);
                    F2E->value = 0;
                    RESULT = -1;
                }
                break;
            }
            break;
        case 4:
            switch (F2E->value) {
            case 1:
                F2E->value = 2;
            case 2:
            case 3:
            case 4:
                CODE = TkMc_Trade_Load_Main(F2E->value - 2);
                res = lSzGame_GetMCardMsg(F2D->second, CODE, &RESULT);
                F2E->value = 2;
                switch (CODE & 0xFF00) {
                case 0:
                    if (res != 0) {
                        if (SzPad_Check(0, 0, 0xF0) != 0 || SzPad_Check(1, 0, 0xF0) != 0) {
                            SzSound_PlaySE(0, 4);
                            F2E->value = 0;
                            RESULT = -1;
                            cancel = 1;
                        }
                    }
                    break;
                case 0x100:
                    F2E->value = 5;
                    break;
                case 0x700:
                    F2E->bit3 = 0;
                    F2E->value = 3;
                    break;
                }
                break;
            case 5:
                res = 1;
                if (SzPad_Check(0, 0, 0xF0) != 0 || SzPad_Check(1, 0, 0xF0) != 0) {
                    SzSound_PlaySE(0, 4);
                    F2E->value = 0;
                    RESULT = -1;
                }
                break;
            }
            break;
        case 5:
            switch (F2E->value) {
            case 1:
                F2E->value = 2;
            case 2:
            case 3:
            case 4:
                CODE = TkMc_Trade_Save_Main(F2E->value - 2);
                res = lSzGame_GetMCardMsg(F2D->second, CODE, &RESULT);
                F2E->value = 2;
                switch (CODE & 0xFF00) {
                case 0:
                    if (res != 0) {
                        res = 1;
                        if (SzPad_Check(0, 0, 0xF0) != 0 || SzPad_Check(1, 0, 0xF0) != 0) {
                            SzSound_PlaySE(0, 4);
                            F2E->value = 0;
                            RESULT = -1;
                            cancel = 1;
                        }
                    }
                    break;
                case 0x100:
                case 0x600:
                    F2E->value = 5;
                    break;
                case 0x700:
                    F2E->bit3 = 0;
                    F2E->value = 3;
                    break;
                }
                break;
            case 5:
                res = 1;
                if (SzPad_Check(0, 0, 0xF0) != 0 || SzPad_Check(1, 0, 0xF0) != 0) {
                    SzSound_PlaySE(0, 4);
                    F2E->value = 0;
                    RESULT = -1;
                }
                break;
            }
            break;
        case 6:
            switch (F2E->value) {
            case 1:
                F2E->value = 2;
            case 2:
            case 3:
            case 4:
                CODE = TkMc_Check_Main(F2E->value - 2);
                res = lSzGame_GetMCardMsg(F2D->second, CODE, &RESULT);
                if (RESULT == 0x9B2) {
                    RESULT = -1;
                }
                F2E->value = 2;
                switch (CODE & 0xFF00) {
                case 0:
                    if (res != 0 && SzPad_Check(0, 0, 0xF0) != 0) {
                        SzSound_PlaySE(0, 4);
                        F2E->value = 0;
                        RESULT = -1;
                        cancel = 1;
                    }
                    break;
                case 0x100:
                    F2E->value = 0;
                    RESULT = -1;
                    break;
                case 0x700:
                    F2E->bit3 = 0;
                    F2E->value = 3;
                    break;
                }
                break;
            }
            break;
        }
        if (RESULT < 0) {
            SzDuel_CloseMsgPopup();
            return (cancel != 0) ? 2 : 1;
        }
        switch (res) {
        case 1:
        case 3:
            cmd = 6;
            break;
        case 2:
            if (F2E->bit3) {
                RESULT |= 0x8000;
            } else {
                RESULT &= 0xFFFF7FFF;
            }
            if (F2E->value != prev) {
                F2E->bit3 = 0;
            }
            cmd = 7;
            break;
        }
        SzDuel_OpenMsgPopup(cmd, 0, 0, RESULT);
        return 0;
    }
    return -1;
}

#undef F2D
#undef F2E
#undef RESULT
#undef CODE

/* The message to show for memory-card job `job` in state `status`, through `msgId`. */
s32 lSzGame_GetMCardMsg(s32 job, s32 status, s32 *msgId) {
    s32 alt;
    s32 result;

    alt = (status & 0x80) ? 1 : 0;
    result = 0;
    *msgId = (alt ? 1 : 0) + 0x9B2;
    switch (status & 0x7F) {
    case 1:
        *msgId = 0x9D9;
        result = 2;
        break;
    case 2:
    case 4:
        *msgId = (alt ? 1 : 0) + 0x9B5;
        result = 1;
        break;
    case 3:
    case 14:
        *msgId = (alt ? 1 : 0) + 0x9CA;
        result = 2;
        break;
    case 5:
        if (job == 6) {
            *msgId = 0x9BB;
        } else {
            *msgId = (alt ? 3 : 0) + 0x9BA;
        }
        result = 1;
        break;
    case 6:
        *msgId = (alt ? 1 : 0) + 0x9B8;
        result = 1;
        break;
    case 7:
        *msgId = (alt ? 2 : 0) + 0x9BF;
        result = 1;
        break;
    case 9:
        if (job == 4 || job == 5) {
            if (job == 4) {
                *msgId = 0x9C5;
            } else {
                *msgId = 0x9D6;
            }
        } else if (job == 0 || job == 3) {
            *msgId = (alt ? 1 : 0) + 0x9C3;
        } else {
            *msgId = (alt ? 1 : 0) + 0x9D4;
        }
        break;
    case 8:
    case 10:
        if (job == 0 || job == 3 || job == 4) {
            *msgId = 0x9C7;
        } else {
            *msgId = 0x9D8;
        }
        result = 1;
        break;
    case 11:
        *msgId = (alt ? 1 : 0) + 0x9CE;
        break;
    case 12:
        *msgId = (alt ? 1 : 0) + 0x9D0;
        result = 3;
        break;
    case 13:
        *msgId = (alt ? 1 : 0) + 0x9D2;
        result = 1;
        break;
    }
    switch (status & 0xFF00) {
    case 0x100:
    case 0x200:
    case 0x300:
    case 0x400:
    case 0x500:
        if (job == 4) {
            *msgId = 0x9DA;
        } else if (job == 0 || job == 3) {
            *msgId = 0x9C6;
        } else {
            *msgId = 0x9D7;
        }
        break;
    case 0x600:
        *msgId = 0x9DB;
        break;
    }
    return result;
}

/* Starts the memory-card check at boot. */
void lSzGame_InitMemCheck(void) {
    s32 i;

    i = 0;
    do {
        SzModel_SetDrawFlag(i, 0);
        i += 1;
    } while (i < 0x54);
    SzGame_InitMemCardProc(6);
}

typedef struct Block_001AC560 {
    u8 entries[0x26];
    s8 mode;
    s8 selected;
    s8 previous;
    u8 index;
} Block_001AC560;

extern s32 D_003173B0;
extern Block_001AC560 setModeIndex;

/* Runs the boot memory-card check, then goes to the title screen. */
void lSzGame_ActMemCheck(void) {
    if (SzGame_ActMemCardProc() < 0) {
        D_003173B0 = 0;
        SzFade_Entry(0, 1, 1, 0, 60, 0);
        setModeIndex.mode = -2;
        setModeIndex.selected = 10;
        setModeIndex.previous = 0;
        setModeIndex.entries[setModeIndex.index + setModeIndex.previous] = 0;
        SzGame_ReqBGM(-2, 1);
    }
}

/* Ends the boot memory-card check (nothing to do). */
void lSzGame_TermMemCheck(void) {

}

typedef struct State_001AC610 {
    s32 pad0[2];
    s32 counter;
    u8 padC[0x218];
    u8 red;
    u8 green;
    u8 blue;
    u8 alpha;
    u8 pad228[4];
    s8 mode : 2;
    s8 pad22C : 6;
    u8 pad22D[2];
    s8 pad22F : 1;
    s8 enabled : 1;
    s8 pad22FHigh : 6;
} State_001AC610;

/* Starts the title screen. */
void lSzGame_InitTitle(s32 param) {
    State_001AC610 *state = (State_001AC610 *)&gameState;
    s32 i;

    i = 0;
    do {
        SzModel_SetDrawFlag(i, 0);
        i += 1;
    } while (i < 0x54);
    i = 0;
    do {
        SzModel_SetDrawFlag(i + 0x22, 1);
        i += 1;
    } while (i < 0x28);
    if (param < 2) {
        D_003173B0 = 2;
        state->red = 0;
        state->green = 0;
        state->blue = 0;
        state->alpha = 0x80;
        state->mode = 1;
        state->enabled = 1;
        state->counter = 0;
    }
}

/* Ends the title screen (nothing to do). */
void lSzGame_TermTitle(void) {

}

typedef unsigned int DotrMovieAddress;
struct DotrMovieOperationsStatePrefix_1ac700 {
    unsigned char unknown_000[8];
    unsigned int field_008; 
    int field_00c;
    unsigned char unknown_010[0x14c];
    int field_15c; 
    int field_160; 
    int field_164; 
    unsigned char unknown_168[0x28];
    int field_190; 
    unsigned char unknown_194[0x5d];
    signed char bytes_1f1[8];
    unsigned char bytes_1f9[8];
    unsigned char unknown_201[0xb];
    unsigned char bytes_20c[4]; 
    unsigned char unknown_210[4];
    int field_214; 
    int field_218;
    unsigned short field_21c;
    signed char field_21e;
    signed char field_21f;
    signed char field_220;
    signed char field_221;
    unsigned char field_222;
    unsigned char unknown_223;
    unsigned char field_224; 
    unsigned char field_225; 
    unsigned char field_226; 
    unsigned char field_227;
    signed char field_228;
    signed char field_229;
    unsigned char unknown_22a[2];
    struct {
        signed char unknown_0 : 2;
        signed char field_2 : 2;
        unsigned char field_4 : 2;
        signed char unknown_6 : 2;
    } field_22c;
    unsigned char unknown_22d;
    struct {
        signed char unknown_0 : 4;
        signed char field_4 : 1;
        signed char field_5 : 1;
        signed char unknown_6 : 2;
    } field_22e;
    struct {
        signed char field_0 : 1;
        signed char field_1 : 1;
    } field_22f;
};
extern struct DotrMovieOperationsStatePrefix_1ac700 D_00317250_1ac700;
#ifdef DOTR_DREAMCAST
#define func_001FCC70_b SzFade_Entry
#define func_001AAAF0_1ac700 SzGame_ReqBGM
#define func_00197548_b dotr_disc_env
#else
extern void func_001FCC70_b(int, int, int, int, int, int);
extern void func_001AAAF0_1ac700(int, int);
extern char *func_00197548_b(const char *label);
#endif
/* SzGame_Push written out, as lSzGame_ActTitle inlines it. */
static inline void SzGame_Push_inline(int mode, int param)
{
    struct DotrMovieOperationsStatePrefix_1ac700 *state = &D_00317250_1ac700;
    if (state->field_222 + 1 < 8) {
        func_001FCC70_b(0, 1, 1, 0, 60, 0);
        state->field_21f = -2;
        state->field_220 = mode;
        state->field_221 = 1;
        ((signed char *)(state->field_221 + (state->field_222 + (DotrMovieAddress)state)))[0x1f9] = param;
        if (param < 2)
            func_001AAAF0_1ac700(-2, 1);
    }
}

/* Runs the title screen's menu. */
void lSzGame_ActTitle(void)
{
    struct DotrMovieOperationsStatePrefix_1ac700 *p = &D_00317250_1ac700;
    int v;

    switch (SzGame_ActMemCardProc()) {
    case 0:
    case 2:
        return;
    case 1:
        switch (p->field_225) {
        case 1:
            p->field_164 = 1;
            SzGame_Push_inline(11, 0);
            break;
        case 2:
            D_00317250_1ac700.field_15c = (p->field_21c >> 8) - 1;
            SzGame_Push_inline(9, 0);
            break;
        case 3:
            SzGame_Push_inline(8, 0);
            break;
        }
        SzSound_SetOutput(SzData_GetOption(0, 2));
        return;
    }
    if (p->field_22f.field_1) {
        if (p->field_224 >= 128) {
            p->field_227 += p->field_22c.unknown_0 * 4;
            if (p->field_227 <= 128 || p->field_227 >= 240)
                p->field_22c.unknown_0 = -p->field_22c.unknown_0;
            if (func_00197548_b(D_002BE80F_b) != 0) {
                if (++p->field_008 >= 900) {
                    D_00317250_1ac700.field_160 = 0;
                    func_001FCC70_b(0, 1, 1, 0, 60, 0);
                    D_00317250_1ac700.field_21f = -2;
                    D_00317250_1ac700.field_220 = 10;
                    D_00317250_1ac700.field_221 = 0;
                    (D_00317250_1ac700.bytes_1f9 + D_00317250_1ac700.field_222)[D_00317250_1ac700.field_221] = 0;
                    func_001AAAF0_1ac700(-2, 1);
                    return;
                }
            }
            if (SzPad_Check(0, 0, 2048)) {
                SzSound_PlaySE(0, 4);
                p->field_22f.field_1 = 0;
            }
        } else {
            if (SzSound_IsStandby() && !SzSound_IsPlaySE())
                return;
            v = p->field_224 + 4;
            v = v < 128 ? v : 128; p->field_224 = v;
        }
    } else if (p->field_226 >= 128) {
        if (SzPad_Check(0, 2, 20480)) {
            if (SzPad_Check(0, 2, 4096))
                p->field_225 = (p->field_225 + 3) % 4;
            else
                p->field_225 = (p->field_225 + 5) % 4;
            SzSound_PlaySE(0, 3);
            return;
        }
        if (SzPad_Check(0, 0, 192)) {
            SzSound_PlaySE(0, 4);
            switch (p->field_225) {
            case 0:
                p->field_164 = 0;
                SzGame_Push_inline(11, 0);
                SzData_SetOption(0, 0, 1);
                SzData_SetOption(0, 1, 1);
                SzData_SetOption(0, 2, 1);
                break;
            case 1:
#ifdef DOTR_DC_VMU_FILE_PICKER
                load_pending = true;
#endif
                SzGame_InitMemCardProc(0);
                break;
            case 2:
                SzGame_InitMemCardProc(3);
                break;
            case 3:
                SzGame_InitMemCardProc(4);
                break;
            }
            

            return;
        }
    } else {
        v = p->field_226 + 4;
        v = v < 128 ? v : 128; p->field_226 = v;
    }
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
/* Draws the title screen. */
void lSzGame_DrawTitle(void) {
    RhBase_SetVifPacketArea(lSzGame_DrawTitle_Pipe(RhBase_GetVifPacketArea()));
}

typedef struct {
    u16 count;
    u16 flags;
    u32 reserved;
    u64 registers;
} Tag_001ACC80;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Color_001ACC80;

typedef struct {
    u64 u : 14;
    u64 reserved0 : 2;
    u64 v : 14;
    u64 reserved1 : 34;
} UV_001ACC80;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} XYZ_001ACC80;

typedef struct {
    u64 uv;
    XYZ_001ACC80 xyz;
} Vertex_001ACC80;

typedef struct {
    u64 tag[2];
    Color_001ACC80 color;
    XYZ_001ACC80 xyz[2];
    u64 reserved;
} Rect_001ACC80;

typedef struct {
    u64 tag[2];
    Color_001ACC80 color;
    Vertex_001ACC80 vertex[4];
} Texture_001ACC80;
#endif

typedef struct {
    s8 reserved : 1;
    s8 hidden : 1;
    s8 rest : 6;
} Flags_001ACC80;

typedef struct {
    u8 reserved0[0x224];
    u8 intensity;
    u8 selected;
    u8 alpha;
    u8 shade;
    u8 reserved1[7];
    Flags_001ACC80 flags;
} State_001ACC80;

#ifdef DOTR_DREAMCAST
int dotr_game_title_snapshot(dotr_title_state_t *out) {
    if(!out || SzGame_GetMode(1) != 10) return -1;
    if(D_00317250_1a98b0.enabled && (CurrentMode.state>=3 || D_00317250_1a98b0.busy))
        return -1; /* An authored loading layer requires its own composition. */
    if(CurrentMode.state >= 3) return 0;
    if(((u8 *)&gameState)[0x228]) return -1;
    const State_001ACC80 *state = (const void *)&gameState;
    *out = (dotr_title_state_t) {
        .intensity = state->intensity, .selected = state->selected,
        .menu_alpha = state->alpha, .prompt_shade = state->shade,
        .prompt_only = state->flags.hidden != 0
    };
    return 1;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_BOOT_REFERENCE)
typedef union {
    s64 value;
    u8 edge[8];
} Cuts_001ACC80;

extern u8 D_0028FF28[];
#pragma opt_strength_reduction off
#pragma opt_propagation off

/* Builds the title screen's draw packet at `packet`; returns the end of the packet. */
s32 lSzGame_DrawTitle_Pipe(s32 packet) {
    s32 y;
    u16 x;
#ifndef DOTR_DREAMCAST
    extern s32 SzText_InitClutManage();
#endif
    extern s32 SzText_LoadRequest();
    extern s32 ExSortPrim_Pipe();
    s32 full;
    State_001ACC80 *state;
    s32 rowOffset;
    s32 rowHeight;
    u16 left;
    u16 right;
    s32 uvTop;
    s32 uvBottom;
    u16 top;
    u8 *rowEdges;
    s32 row;
    s32 selectedY;
    s32 images[2];
    Cuts_001ACC80 cuts;
    Rect_001ACC80 rect __attribute__((aligned(8)));
    Texture_001ACC80 texture __attribute__((aligned(8)));
    s32 length;
    s32 resourceOffset;
    s32 source;
    s32 result;
    s32 i;
    s32 *image;

    state = (State_001ACC80 *)&gameState;
    resourceOffset = 0x37C0;
    cuts = *(Cuts_001ACC80 *)D_0028FF28;
    resourceOffset += SzText_InitClutManage(resourceOffset, 2);
    image = images;
    i = 0;
    while (1) {
        *image = SzText_LoadRequest(9, i);
        image++;
        i++;
        if (i > 1) break;
    }
    source = SzText_DoRequest_Pipe(packet, 9, resourceOffset, &length);
    SzText_FreeRequest(9, -1);
    result = RhText_SetTextureFlush(source);
    ((Tag_001ACC80 *)&texture.tag)->flags = 0x26;
    ((Tag_001ACC80 *)&texture.tag)->count = 5;
    ((Tag_001ACC80 *)&texture.tag)->registers = 0x42421;
    ((Tag_001ACC80 *)&texture.tag)->reserved = 0;
    ((Tag_001ACC80 *)&texture.tag)->flags |= 0x800;
    texture.color.r = 0x80;
    texture.color.g = 0x80;
    texture.color.b = 0x80;
    texture.color.a = 0x80;
    texture.color.q = 1.0f;
    texture.vertex[0].xyz.z = 0xFFFFF8;
    texture.vertex[0].xyz.f = 0;
    texture.vertex[1].xyz.z = 0xFFFFF8;
    texture.vertex[1].xyz.f = 0;
    ExAssignTexture(&texture, (void *)images[0], 0);
    ((UV_001ACC80 *)&texture.vertex[0].uv)->u = 8;
    ((UV_001ACC80 *)&texture.vertex[0].uv)->v = 8;
    ((UV_001ACC80 *)&texture.vertex[1].uv)->u = 0x2808;
    ((UV_001ACC80 *)&texture.vertex[1].uv)->v = 0x1C08;
    texture.vertex[0].xyz.x = 0x6C00;
    texture.vertex[0].xyz.y = 0x7200;
    texture.vertex[1].xyz.x = 0x9400;
    texture.vertex[1].xyz.y = 0x8E00;
    result = ExSortPrim_Pipe(result, (s32)&texture, 0, 0);
    ExAssignAlpha(&texture, ExGetAlphaVal(0));
    ExAssignTexture(&texture, (void *)images[1], 0);
    if (state->alpha < 0x80) {
        s32 x = 0x800;
        s32 y = 0x884;
        texture.color.r = texture.color.g = state->shade;
        texture.color.a = 0x80 - state->alpha;
        texture.color.a = (texture.color.a * state->intensity) >> 7;
        ((UV_001ACC80 *)&texture.vertex[0].uv)->u = 8;
        ((UV_001ACC80 *)&texture.vertex[0].uv)->v = 0xC08;
        ((UV_001ACC80 *)&texture.vertex[1].uv)->u = 0xB88;
        ((UV_001ACC80 *)&texture.vertex[1].uv)->v = 0xD08;
        texture.vertex[0].xyz.x = (x - 0x5C) << 4;
        texture.vertex[0].xyz.y = y << 4;
        texture.vertex[1].xyz.x = (0x5C + x) << 4;
        texture.vertex[1].xyz.y = (y + 0x10) << 4;
        result = ExSortPrim_Pipe(result, (s32)&texture, 0, 0);
        if (state->flags.hidden != 0) {
            return result;
        }
    }
    ((Tag_001ACC80 *)&rect.tag)->flags = 6;
    ((Tag_001ACC80 *)&rect.tag)->count = 3;
    ((Tag_001ACC80 *)&rect.tag)->registers = 0x441;
    ((Tag_001ACC80 *)&rect.tag)->reserved = 0;
    ExAssignAlpha(&rect, ExGetAlphaVal(2));
    rect.color.r = 0x80;
    rect.color.g = 0x80;
    rect.color.b = 0x80;
    rect.color.a = (state->alpha * 0x60) >> 7;
    rect.color.q = 1.0f;
    rect.xyz[0].x = 0x6C00;
    rect.xyz[0].y = 0x7200;
    rect.xyz[0].z = 0xFFFFF8;
    rect.xyz[0].f = 0;
    rect.xyz[1].x = 0x9400;
    rect.xyz[1].y = 0x8E00;
    rect.xyz[1].z = 0xFFFFF8;
    rect.xyz[1].f = 0;
    result = ExSortPrim_Pipe(result, (s32)&rect, 0, 0);
    full = 0x80;
    {
        s32 y = 0x740;
        u16 offset;
        s32 uvY = 0;
        u16 y0;
        u16 y1;
        s32 index = 0;
        s32 x = 0x800;
        texture.color.a = state->alpha;
        offset = index * 0x70;
        y0 = y + offset;
        y1 = offset + 0x30;
        left = (x - 0x80) << 4;
        right = (x + 0x80) << 4;
        do {
            if (state->selected == index) {
                texture.color.b = 0x80;
                texture.color.g = 0x80;
                texture.color.r = 0x80;
            } else {
                texture.color.b = 0x40;
                texture.color.g = 0x40;
                texture.color.r = 0x40;
            }
            ((UV_001ACC80 *)&texture.vertex[0].uv)->u = 8;
            ((UV_001ACC80 *)&texture.vertex[0].uv)->v = (uvY << 4) + 8;
            ((UV_001ACC80 *)&texture.vertex[1].uv)->u = 0x1008;
            ((UV_001ACC80 *)&texture.vertex[1].uv)->v = ((index + 1) * 0x300) + 8;
            texture.vertex[0].xyz.x = left;
            texture.vertex[0].xyz.y = y0 << 4;
            texture.vertex[1].xyz.x = right;
            texture.vertex[1].xyz.y = (y + y1) << 4;
            result = ExSortPrim_Pipe(result, (s32)&texture, 0, 0);
            y0 += 0x70;
            y1 += 0x70;
            index++;
            uvY += 0x30;
        } while (index < 4);
    }
    texture.color.b = full;
    texture.color.g = 0x80;
    texture.color.r = 0x80;
    {
        s32 y = state->selected * 0x70 - 0xA8;
        result = lSzGame_DrawTitle_Rose_Pipe(result, 0x22, -0x9B, y, 0x20, 0x20, 50.0f);
        result = lSzGame_DrawTitle_Rose_Pipe(result, 0x23, 0x9B, y, 0x20, 0x20, 50.0f);
    }
    rowOffset = 0;
    row = 0;
    selectedY = state->selected * 0x70 + 0x738;
    rowEdges = cuts.edge;
    do {
        s32 columnOffset;
        s32 uvY;
        u16 y;
        s32 column;
        s32 uvHeight;
        s32 columnWidth;
        u16 bottom;
        u8 *columnEdges;
        s32 cx = 0x778;
        uvY = rowEdges[4];
        uvHeight = rowEdges[5] - uvY;
        rowHeight = (1 == row) ? 0x40 - cuts.edge[5] * 2 : uvHeight;
        uvTop = ((uvY + 0xD0) << 4) + 8;
        columnOffset = 0;
        uvBottom = ((uvY + 0xD0 + uvHeight) << 4) + 8;
        column = 0;
        y = selectedY + rowOffset;
        columnEdges = cuts.edge;
        top = y << 4;
        bottom = (rowHeight + y) << 4;
        do {
            s32 uvX = columnEdges[0];
            s32 uvWidth = columnEdges[1] - uvX;
            columnWidth = (1 == column) ? 0x110 - cuts.edge[1] * 2 : uvWidth;
            ((UV_001ACC80 *)&texture.vertex[0].uv)->u = (uvX << 4) + 8;
            ((UV_001ACC80 *)&texture.vertex[0].uv)->v = uvTop;
            ((UV_001ACC80 *)&texture.vertex[1].uv)->u = ((uvX + uvWidth) << 4) + 8;
            ((UV_001ACC80 *)&texture.vertex[1].uv)->v = uvBottom;
            x = cx + columnOffset;
            texture.vertex[0].xyz.x = x << 4;
            texture.vertex[0].xyz.y = top;
            texture.vertex[1].xyz.x = (columnWidth + x) << 4;
            texture.vertex[1].xyz.y = bottom;
            result = ExSortPrim_Pipe(result, (s32)&texture, 0, 0);
            column++;
            columnOffset += columnWidth;
            columnEdges++;
        } while (column < 3);
        rowOffset += rowHeight;
        rowEdges++;
        row++;
    } while (row < 3);
    {
        s32 x = 0x752;
        y = state->selected * 0x70 + 0x738;
        ((UV_001ACC80 *)&texture.vertex[0].uv)->u = 0xDA8;
        ((UV_001ACC80 *)&texture.vertex[0].uv)->v = 0xC08;
        ((UV_001ACC80 *)&texture.vertex[1].uv)->u = 0x1008;
        ((UV_001ACC80 *)&texture.vertex[1].uv)->v = 0x1008;
        texture.vertex[0].xyz.x = x << 4;
        texture.vertex[0].xyz.y = y << 4;
        texture.vertex[1].xyz.x = (0x26 + x) << 4;
        texture.vertex[1].xyz.y = (0x40 + y) << 4;
        result = ExSortPrim_Pipe(result, (s32)&texture, 0, 0);
    }
    {
        s32 x = 0x888;
        s32 y = state->selected * 0x70 + 0x738;
        ((UV_001ACC80 *)&texture.vertex[0].uv)->u = 0xD98;
        ((UV_001ACC80 *)&texture.vertex[0].uv)->v = 0xC08;
        ((UV_001ACC80 *)&texture.vertex[1].uv)->u = 0xFF8;
        ((UV_001ACC80 *)&texture.vertex[1].uv)->v = 0x1008;
        texture.vertex[0].xyz.x = (0x26 + x) << 4;
        texture.vertex[0].xyz.y = y << 4;
        texture.vertex[1].xyz.x = x << 4;
        texture.vertex[1].xyz.y = (y + 0x40) << 4;
        result = ExSortPrim_Pipe(result, (s32)&texture, 0, 0);
    }
    return result;
}

typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Tag_001AD670;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Color_001AD670;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_001AD670;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001AD670;

typedef struct {
    u64 tag[2];
    Color_001AD670 color;
    u64 uv0;
    Vertex_001AD670 vertex0;
    u64 uv1;
    Vertex_001AD670 vertex1;
    u64 test;
    s64 texture0;
    s64 texture1;
    u64 clamp;
} Packet_001AD670;

typedef struct {
    u8 pad00[0x40];
    f32 eyeX;
    f32 eyeY;
    f32 eyeZ;
    u8 pad4C[4];
    f32 targetX;
    f32 targetY;
    f32 targetZ;
    u8 pad5C[0x24];
    s32 roll;
    u8 pad84[0xC];
} View_001AD670;

/* Sets a sprite corner's texture coordinates. */
static inline void set_uv_001AD670(UV_001AD670 *p, s32 u, s32 v) {
    p->u = u;
    p->v = v;
}
#pragma opt_propagation reset
#pragma opt_strength_reduction reset

/* Draws the title screen's rose model into a texture and puts it on screen. */
s32 lSzGame_DrawTitle_Rose_Pipe(s32 packet, s32 id, s32 x, s32 y, s32 width, s32 height, f32 depth) {
    extern u8 D_00317476;
    extern s32 RhBase_AssignRenderFrame(s32, s32, s32);
    View_001AD670 view;
    Packet_001AD670 sprite __attribute__((aligned(8)));

    ((Tag_001AD670 *)sprite.tag)->flags = 0x26;
    ((Tag_001AD670 *)sprite.tag)->count = 5;
    ((Tag_001AD670 *)sprite.tag)->registers = 0x42421;
    ((Tag_001AD670 *)sprite.tag)->padding = 0;
    ((Tag_001AD670 *)sprite.tag)->flags |= 0x800;
    ExAssignAlpha(sprite.tag, 0x44 | ((s64)0x80 << 32));
    sprite.color.r = 0x80;
    sprite.color.g = 0x80;
    sprite.color.b = 0x80;
    sprite.color.a = D_00317476;
    sprite.color.q = 1.0f;
    sprite.vertex0.z = 0xFFFFF8;
    sprite.vertex0.fog = 0;
    sprite.vertex1.z = 0xFFFFF8;
    sprite.vertex1.fog = 0;
    RhView_GetCurView(&view);
    if (RhView_PushStack() != 0) {
        RhBase_AssignRenderFrame(0, 2, 0x32);
        packet = (s32)RhBase_EnableRenderFrame((void *)packet);
        packet = (s32)RhBase_ClearRenderFrame((u8 *)packet, 0);
        view.eyeX = 0.0f;
        view.eyeY = 0.0f;
        view.eyeZ = -depth;
        view.targetX = 0.0f;
        view.targetY = 0.0f;
        view.targetZ = 1.0f;
        view.roll = 0;
        RhView_SetClipZ(1.0f, 512.0f);
        RhView_Modify(&view);
        packet = SzModel_DrawWithOutCalc_Pipe(RhView_SendViewParameters(packet), id, 0, 0, 0, 0, 0);
        RhBase_GetTextureInfoForRender(&sprite.texture0, &sprite.texture1);
        packet = RhText_SetTextureFlush((s32)RhBase_DisableRenderFrame((void *)packet));
        set_uv_001AD670((UV_001AD670 *)&sprite.uv0, 0, 0);
        set_uv_001AD670((UV_001AD670 *)&sprite.uv1, 0x280 << 4, 0x1C0 << 4);
        sprite.vertex0.x = (((x + 0x800) - (width >> 1)) << 4) - 8;
        sprite.vertex0.y = (((y + 0x800) - (height >> 1)) << 4) - 8;
        sprite.vertex1.x = (((x + 0x800) + (width >> 1)) << 4) - 8;
        sprite.vertex1.y = (((y + 0x800) + (height >> 1)) << 4) - 8;
        RhView_PopStack();
        RhView_GetCurView(&view);
        RhView_Modify(&view);
        packet = ExSortPrim_Pipe(RhView_SendViewParameters(packet), (s32)&sprite, 0, 0);
        RhBase_FreeRenderFrame();
    }
    return packet;
}
#endif
