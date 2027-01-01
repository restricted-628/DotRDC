/* The duel screen, part 5 of 12: custom duel set-up menus. */

#include "common.h"
#include "terrain_grid.h"
#include "dreamcast/practice_mode.h"
/* Numeric names in the recovered menus are aliases, not alternate ABIs:
 * in particular the frame/portrait depth and ratio-draw coordinates are
 * 64-bit parameters. Always let the named callee's prototype place them. */
#define CUSTOM_RGB(p) ((u8 *)(p))
#define CUSTOM_DRAW_WORD ((s32)SzMsg_DrawRect_Pipe)
#define CUSTOM_DRAW_FN ((void (*)(void))SzMsg_DrawRect_Pipe)
#define CUSTOM_SIDE(side) (dotr_custom_duel + (u32)(side))
#define func_0019BEF0 strlen
#define func_001B4540 lSzDuel_DrawWindow_Emblem_Pipe
#define func_001B4780 lSzDuel_DrawWindow_Frame_Pipe
#define func_001B65F0 lSzDuel_DrawWindow_ExBoard_Pipe
#define func_001B6CA0 SzDuel_DrawWindow_ExDigit_Pipe
#define func_001B6EA0 SzDuel_DrawWindow_FontDigit_Pipe
#define func_001B6F70 SzDuel_DrawWindow_Font_Pipe
#define func_001B7F90 lSzDuel_DrawWindow_PicMini_Pipe
#define func_001DD0E0 SzDuel_GetCardConstInfo
#define func_001DE210 SzDuel_GetMsgName
#define func_001DE690 SzDuel_GetSummonCharge
#define func_001DF470 SzDuel_GetLP
#define func_001FD680 SzMsg_LoadFont_Pipe
#define func_001FE660 SzMsg_DrawRatioX_Pipe
#define func_001FE7D0 SzMsg_DrawX_Pipe
#define func_001FEAB0 SzMsg_GetInfo
#define func_001FEAF0 SzMsg_Free
#define func_0020F290 RhText_SetTextureFlush
#define func_002145E0 SzData_GetData
#define func_002158B0 SzData_GetCurrentDeck
#define func_002159D0 SzData_GetLeader
#define func_00215D30 SzData_GetRank
#define func_00215F00 SzData_GetDeckCost
#define SzData_GetData_b SzData_GetData
#define RhMem_CopyMemory_b RhMem_CopyMemory
#define func_00215920_b SzData_SetCurrentDeck
#define func_002029B0_b SzText_Free
#define func_001DE690_b SzDuel_GetSummonCharge
#define func_001DE6B0_b SzDuel_SetSummonCharge
#define func_001E2220_b SzDuel_SetField
extern u8 duelIcons[]; /* original: gSzDuel_Icon */
extern s32 D_002908E6;
extern u8 D_002908F0[];

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct DotrMiscLargeEntry {
    int unknown_words[16360];
};

struct DotrMiscControlPair {
    unsigned short top;
    unsigned short count;
};
struct DotrMiscControlLists {
    unsigned char unknown_000[0x6d4];
    void *table;
    short *lists[2];
    unsigned char *counts[2];
    unsigned char unknown_6e8[0x5a2];
    struct DotrMiscControlPair pairs[2];
    short unknown_c92;
    short unknown_c94;
    short unknown_c96;
    short unknown_c98;
    unsigned char unknown_c9a[0x1c];
    unsigned char unknown_cb6[6];
    unsigned char unknown_cbc[2];
    unsigned char unknown_cbe[2];
    unsigned char modes[2];
    unsigned char unknown_cc2[0x9a];
    unsigned char side;         
    unsigned char unknown_d5d;
    unsigned char rows[2];
};
extern struct DotrMiscControlLists D_00317490_1c5d70;
struct DotrCustomDuelSide {
    unsigned char unknown_000[0x33a];
    unsigned short lp;
    unsigned char deck;
    unsigned char unknown_33d[5];
    unsigned char n;
    unsigned char unknown_343[0xd];
};
struct DotrCustomDuelControl {
    struct DotrCustomDuelSide side[2];
    unsigned char unknown_6a0[0x692];
    unsigned char a;
    unsigned char b;
};
struct DotrCustomDuel {
    unsigned char f0[2];
    unsigned char f2[2];
    unsigned char deck[2];
    unsigned char f6[2];
    unsigned char f8[2];
    unsigned char fa[2];
    unsigned char fc[2];
    unsigned char fe[2];
    unsigned short lp[2];
    unsigned short lp2[2];
    unsigned short list[56];
    unsigned char mode;
    unsigned char last;
    unsigned char count;
    unsigned char f8b;
    unsigned char f8c;
    unsigned char f8d;
};
#define DOTR_CUSTOM_DUEL ((struct DotrCustomDuel *)CUSTOM_DUEL_ADDR)
struct DotrCustomDuelFlags {
    unsigned char unknown_0000[0xff9c];
    unsigned int b0 : 5;
    unsigned int b5 : 1;
};


/* Sets up the custom duel from its saved settings: decks, leaders and the message text. */
void SzDuel_InitCustomDuel(int mode)
{
    struct DotrCustomDuelControl *c = (struct DotrCustomDuelControl *)&D_00317490_1c5d70;
    unsigned short *p = DOTR_CUSTOM_DUEL->list;
    int deck = 101;
    int i;
    struct DotrMiscLargeEntry *src;
    struct DotrMiscLargeEntry *dst;

    if (mode >= 0) {
        DOTR_CUSTOM_DUEL->mode = mode;
    }
    switch (DOTR_CUSTOM_DUEL->mode) {
    case 0:
        break;
    case 1:
        src = SzData_GetData_b(0);
        dst = SzData_GetData_b(1);
        RhMem_CopyMemory_b((unsigned char *)dst, (unsigned char *)src, 0xffa0);
        ((struct DotrCustomDuelFlags *)dst)->b5 = 0;
        deck = 22;
        break;
    case 2:
        SzData_SetupFromConstDeck(1, 50);
        deck = 25;
        break;
    case 3:
        SzData_SetupFromConstDeck(1, 49);
        deck = 24;
        break;
    case 4:
        SzData_SetupFromConstDeck(1, 48);
        deck = 23;
        break;
    }
#ifndef DOTR_DREAMCAST_DECK_EDIT
    SzText_Free(0, 1);
    SzText_Free(0, 0);
    SzText_Free(1, -1);
#endif
    if (mode >= 0) {
        c->side[0].deck = 100;
        c->side[0].lp = 4000;
        c->side[0].n = 3;
        c->side[1].deck = deck;
        c->side[1].lp = 4000;
        c->side[1].n = 3;
        DOTR_CUSTOM_DUEL->f0[0] = 0;
        DOTR_CUSTOM_DUEL->f2[0] = 0;
        DOTR_CUSTOM_DUEL->deck[0] = SzData_GetCurrentDeck(0);
        DOTR_CUSTOM_DUEL->lp[0] = 4000;
        DOTR_CUSTOM_DUEL->lp2[0] = 4000;
        DOTR_CUSTOM_DUEL->f6[0] = 3;
        DOTR_CUSTOM_DUEL->f8[0] = 1;
        DOTR_CUSTOM_DUEL->fa[0] = 1;
        DOTR_CUSTOM_DUEL->fc[0] = 1;
        DOTR_CUSTOM_DUEL->fe[0] = 1;
        DOTR_CUSTOM_DUEL->f0[1] = 0;
        DOTR_CUSTOM_DUEL->f2[1] = 0;
        DOTR_CUSTOM_DUEL->deck[1] = SzData_GetCurrentDeck(1);
        DOTR_CUSTOM_DUEL->lp[1] = 4000;
        DOTR_CUSTOM_DUEL->lp2[1] = 4000;
        DOTR_CUSTOM_DUEL->f6[1] = 3;
        DOTR_CUSTOM_DUEL->f8[1] = 1;
        DOTR_CUSTOM_DUEL->fa[1] = 1;
        DOTR_CUSTOM_DUEL->fc[1] = 1;
        DOTR_CUSTOM_DUEL->fe[1] = 1;
        DOTR_CUSTOM_DUEL->f8c = 0;
        DOTR_CUSTOM_DUEL->f8d = 0;
        DOTR_CUSTOM_DUEL->count = 24;
        for (i = 0; i < 24; i++) {
            *p++ = i | 0x200;
        }
        if (SzData_GetMapEditFlag(0)) {
            DOTR_CUSTOM_DUEL->count += 5;
            for (i = 0; i < 5; i++) {
                *p++ = i;
            }
            DOTR_CUSTOM_DUEL->f8d = 5;
            DOTR_CUSTOM_DUEL->f8c = DOTR_CUSTOM_DUEL->f8d - 2;
        }
        if (SzData_GetMapEditFlag(1)) {
            DOTR_CUSTOM_DUEL->count += 5;
            for (i = 0; i < 5; i++) {
                *p++ = i | 0x100;
            }
        }
        DOTR_CUSTOM_DUEL->last = DOTR_CUSTOM_DUEL->count - 2;
        DOTR_CUSTOM_DUEL->f8b = 0;
    } else {
        c->side[0].deck = 100;
        c->side[0].lp = DOTR_CUSTOM_DUEL->lp2[0];
        c->side[1].deck = deck;
        c->side[1].lp = DOTR_CUSTOM_DUEL->lp2[1];
    }
#ifndef DOTR_DREAMCAST_DECK_EDIT
    SzText_LoadMerge(4, 1);
    SzText_LoadMerge(7, 1);
#endif
    c->a = 0;
    c->b = 0;
}
#undef DOTR_CUSTOM_DUEL

/* Ends the custom duel setup (nothing to do). */
void SzDuel_TermCustomDuel(void) {

}

/* Runs the custom duel setup for side 0, then side 1 unless side 0 decided or both are ready. */
s32 SzDuel_ActCustomDuel(void) {
    s32 result = lSzDuel_ActCustomDuelProc(0);

    if (result != 0 || *(u8 *)(CUSTOM_DUEL_ADDR + 0x88) != 0) {
        return result;
    }
    return lSzDuel_ActCustomDuelProc(1);
}

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct DotrCustomProcControlSide {
    unsigned char unknown_000[0x33c];
    unsigned char deck;                 
    unsigned char unknown_33d[0x13];
};
struct DotrCustomProcControl {
    struct DotrCustomProcControlSide side[2];
    unsigned char unknown_6a0[0x692];
    unsigned char reload[2];            
};
extern signed char D_00317490_b[];
struct DotrCustomProc {
    unsigned char cur[2];               
    unsigned char menu[2];              
    unsigned char deck[2];              
    unsigned char charge[2];            
    unsigned char f8[2];                
    unsigned char fa[2];                
    unsigned char fc[2];                
    unsigned char fe[2];                
    short lp[2];                        
    short lp2[2];                       
    unsigned short list[56];            
    unsigned char mode;                 
    unsigned char last;                 
    unsigned char count;                
    unsigned char f8b;                  
    unsigned char map;                  
    unsigned char maps;                 
    unsigned char yes;                  
};
struct DotrCustomProcAt {
    unsigned char cur;
    unsigned char pad01;
    unsigned char menu;
    unsigned char pad03;
    unsigned char deck;
    unsigned char pad05;
    unsigned char charge;
    unsigned char pad07;
    unsigned char f8;
    unsigned char pad09;
    unsigned char fa;
    unsigned char pad0b;
    unsigned char fc;
    unsigned char pad0d;
    unsigned char fe;
};
#define DOTR_CUSTOM_PROC ((struct DotrCustomProc *)CUSTOM_DUEL_ADDR)
/* Side 1 shifts each byte field by one byte, but its LP by a halfword.
 * The shifted view therefore contains only byte fields on SH-4. */
#define DOTR_CUSTOM_PROC_BYTES_AT(i) ((struct DotrCustomProcAt *)CUSTOM_SIDE(i))
_Static_assert(_Alignof(struct DotrCustomProcAt) == 1, "unaligned side 1 byte view");
_Static_assert(__builtin_offsetof(struct DotrCustomProc, lp) == 0x10 &&
               __builtin_offsetof(struct DotrCustomProc, lp2) == 0x14 &&
               __builtin_offsetof(struct DotrCustomProc, yes) == 0x8e &&
               sizeof(struct DotrCustomProc) <= sizeof(dotr_custom_duel), "custom-duel work");
#define LP(i) (DOTR_CUSTOM_PROC->lp[i])
#define LP2(i) (DOTR_CUSTOM_PROC->lp2[i])
struct DotrCustomProcSave {
    unsigned char pad[0xfea3];
    unsigned char map[5][7][7];
};
static int valid_map_key(unsigned key) {
    return key < 0x218 && ((key >> 8) == 2 || (key & 255) < 5);
}

int dotr_custom_capture(dotr_custom_frame_t *out) {
    extern unsigned char D_002BEAC0_1c6170[2][2][5];
    extern u8 gSzDuel_MapData[][7][7];
    if (!out) return -EINVAL;
    const struct DotrCustomProc *c = DOTR_CUSTOM_PROC;
    if (c->mode > 4) return -ERANGE;
    dotr_custom_frame_t frame = {.opponent = c->mode, .yes = c->yes != 0};
    __builtin_memcpy(frame.items,D_002BEAC0_1c6170[c->mode != 0],sizeof frame.items);
    for (unsigned i = 0; i < 2; ++i) {
        /* The panel describes the committed deck, not the pending cursor. */
        unsigned active = SzData_GetCurrentDeck(i);
        if (active >= 3) return -ERANGE;
        int leader = SzData_GetLeader(i, active);
        frame.players[i] = (dotr_setup_player_t){
            .cursor = c->cur[i], .menu = c->menu[i], .deck = c->deck[i],
            .duelist = duelState.s.players[i].duelistId, .active_deck = active,
            .name_message = !i ? 3 : c->mode ? 0x8c + c->mode : 4,
            .leader = leader, .cost = SzData_GetDeckCost(i, active),
            .rank = leader==999 ? -1 : SzData_GetRank(i, leader),
            .portraits = {-1,-1,-1}, .can_edit = SzData_GetMapEditFlag(i) != 0,
            .charge = SzDuel_GetSummonCharge(i), .pending_charge = c->charge[i],
            .life = SzDuel_GetLP(i), .pending_life = c->lp[i],
            .leader_ability = c->fa[i], .pending_ability = c->f8[i],
            .show_cards = c->fe[i], .pending_cards = c->fc[i]
        };
        dotr_setup_player_t *p = &frame.players[i];
        if (leader != 999) {
            const CardConstInfo *card = SzDuel_GetCardConstInfo(leader);
            if (!card) return -ERANGE;
            p->kind = card->kind & 31;
            p->leader_message = SzDuel_GetMsgName(leader);
        }
        for (unsigned j=0;j<3;++j) {
            if (j!=active && (p->menu!=0x10 || (i && c->mode))) continue;
            int id = j==active ? leader : SzData_GetLeader(i,j);
            if (id==999) continue;
            int replacement = SzData_ExchSpecial(i,id);
            p->portraits[j] = replacement==id ? id : replacement-0xab;
            if (SzData_GetDeckCount(i,j)>=40) p->playable |= 1u<<j;
        }
        frame.choose_map |= (c->menu[i] & 0xf0) == 0x40;
        frame.exit |= (c->menu[i] & 0xf0) == 0x30;
    }
    /* The shared board selector takes precedence over both player menus. */
    /* Only the single-controller menu has entry 7. Its editor reads and
     * saves profile zero; the shared chooser can still preview both saves. */
    frame.edit_map = !frame.choose_map && c->mode && c->menu[0] == 0x17;
    if (frame.choose_map || frame.edit_map) {
        unsigned count = frame.choose_map ? c->count : c->maps;
        unsigned first = frame.choose_map ? c->last : c->map;
        if (count < (frame.choose_map ? 24u : 1u) ||
            count > (frame.choose_map ? 34u : 5u) || first >= count)
            return -ERANGE;
        for (unsigned i = 0; i < 5; ++i) {
            unsigned index = (first + i) % count;
            unsigned key = frame.choose_map ? c->list[index] : index;
            if (!valid_map_key(key)) return -ERANGE;
            frame.choices[i] = key;
        }
        unsigned owner = frame.choices[2] >> 8, index = frame.choices[2] & 255;
        const u8 *cells;
        if (owner == 2) cells = &gSzDuel_MapData[index + 22][0][0];
        else {
            cells = saved_terrain(owner, index);
            if (!cells) return -ENOENT;
        }
        int rc = terrain_grid(&frame.preview, cells);
        if (rc) return rc;
    }
    *out = frame;
    return 0;
}
extern unsigned char D_002BEAC0_1c6170[2][2][5];


#define MENU(i) (DOTR_CUSTOM_PROC_BYTES_AT(i)->menu)
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP(v, lo, hi) MIN(MAX(v, lo), hi)
/* Whether deck `list` of `side` has 40 cards and a leader. */
static inline int DotrCustomProcIsDeckReady(int side, int list)
{
    int count = SzData_GetDeckCount(side, list);
    int value = SzData_GetLeader(side, list);

    if (count >= 40) {
        if (value == 999) {
            if (!list && !count) {
            }
        } else {
            return 1;
        }
    }
    return 0;
}

/* Runs side `side`'s custom duel menus: deck, life points, summon charge, leader ability, card display, map. */
int lSzDuel_ActCustomDuelProc(int side)
{
    struct DotrCustomProcControl *c = (struct DotrCustomProcControl *)D_00317490_b;
    int deck = SzData_GetCurrentDeck(side);
#ifndef DOTR_DREAMCAST_DECK_EDIT
    unsigned char *reload = side ? &c->reload[1] : &c->reload[0];
#endif


    struct DotrCustomProcAt *w = DOTR_CUSTOM_PROC_BYTES_AT(side);

    int m;
    int old;
    int x;
    int y;
    int v;
    int row;

#ifndef DOTR_DREAMCAST_DECK_EDIT
    if (SzFile_InqRequestEx() == 0 && *reload) {
        SzText_LoadMerge(side + 5, 1);
        *reload = 0;
        if (DOTR_CUSTOM_PROC->mode == 1) {
            SzText_LoadMerge(6, 1);
        }
    }
#endif


    m = w->menu;
    if (m & 0xf0) {
    switch (m & 0xf0) {
    case 0x10:
        switch (m & 0xf) {
        case 0:
            if (SzPad_Check(side, 2, 0xa000) || SzPad_Check(side, 2, 12)) {
                if (SzPad_Check(side, 2, 0x8004)) {
                    w->deck = (w->deck + 2) % 3;
                } else {
                    w->deck = (w->deck + 4) % 3;
                }
                SzSound_PlaySE(0, 3);
            } else if (SzPad_Check(side, 0, 192)) {
                if (DotrCustomProcIsDeckReady(side, w->deck)) {
                    if (deck != w->deck) {
                        SzSound_PlaySE(0, 4);
                        func_00215920_b(side, w->deck);
#ifndef DOTR_DREAMCAST_DECK_EDIT
                        func_002029B0_b(2, side);
                        *reload = 1;
#endif
                        if (DOTR_CUSTOM_PROC->mode == 1) {
                            func_00215920_b(1, w->deck);
#ifndef DOTR_DREAMCAST_DECK_EDIT
                            func_002029B0_b(2, 1);
#endif
                        }
                    }
                } else {
                    SzSound_PlaySE(0, 6);
                }
            } else if (SzPad_Check(side, 0, 32)) {
                SzSound_PlaySE(0, 5);
                w->menu &= 0xf;
            }
            break;
        case 1:
            if (SzPad_Check(side, 2, 0xa000) || SzPad_Check(side, 2, 12)) {
                short *p = &LP(side);

                old = *p;
                if (SzPad_Check(side, 2, 0x8004)) {
                    *p = ((*p + 50) / 100 - 1) * 100;
                } else {
                    *p = ((*p + 50) / 100 + 1) * 100;
                }
                *p = CLAMP(*p, 1, 9999);
                if (*p == old) {
                    SzSound_PlaySE(0, 6);
                } else {
                    SzSound_PlaySE(0, 3);
                }
            } else if (SzPad_Check(side, 0, 192)) {
                short *p = &LP(side);

                if (*p != SzDuel_GetLP(side)) {
                    SzSound_PlaySE(0, 4);
                    SzDuel_CalcLP(side, 4, *p);
                    LP2(side) = *p;
                    if (DOTR_CUSTOM_PROC->mode) {


                        v = MAX(*p, 4000);
                        side ^= 1;
                        SzDuel_CalcLP(side, 4, v);
                        LP2(side) = MAX(*p, 4000);
                    }
                }
            } else if (SzPad_Check(side, 0, 32)) {
                SzSound_PlaySE(0, 5);
                w->menu &= 0xf;
            }
            break;
        case 2:
            if (SzPad_Check(side, 2, 0xa000) || SzPad_Check(side, 2, 12)) {
                old = w->charge;
                if (SzPad_Check(side, 2, 0x8004)) {
                    w->charge = MAX(w->charge - 1, 1);
                } else {
                    w->charge = MIN(w->charge + 1, 12);
                }
                if (w->charge == old) {
                    SzSound_PlaySE(0, 6);
                } else {
                    SzSound_PlaySE(0, 3);
                }
            } else if (SzPad_Check(side, 0, 192)) {
                if (w->charge != func_001DE690_b(side)) {
                    SzSound_PlaySE(0, 4);
                    func_001DE6B0_b(side, w->charge);
                    if (DOTR_CUSTOM_PROC->mode) {
                        func_001DE6B0_b(side ^ 1, (unsigned char)MAX(w->charge, 3));
                    }
                }
            } else if (SzPad_Check(side, 0, 32)) {
                SzSound_PlaySE(0, 5);
                w->menu &= 0xf;
            }
            break;
        case 3:
            if (SzPad_Check(side, 2, 0xa000)) {
                old = w->f8;
                if (SzPad_Check(side, 2, 0x8000)) {
                    w->f8 = 0;
                } else {
                    w->f8 = 1;
                }
                if (w->f8 != old) {
                    SzSound_PlaySE(0, 3);
                }
            } else if (SzPad_Check(side, 0, 192)) {
                if (w->f8 != w->fa) {
                    SzSound_PlaySE(0, 4);
                    w->fa = w->f8;
                }
            } else if (SzPad_Check(side, 0, 32)) {
                SzSound_PlaySE(0, 5);
                w->menu &= 0xf;
            }
            break;
        case 4:
            if (SzPad_Check(side, 2, 0xa000)) {
                old = w->fc;
                if (SzPad_Check(side, 2, 0x8000)) {
                    w->fc = 0;
                } else {
                    w->fc = 1;
                }
                if (w->fc != old) {
                    SzSound_PlaySE(0, 3);
                }
            } else if (SzPad_Check(side, 0, 192)) {
                if (w->fc != w->fe) {
                    SzSound_PlaySE(0, 4);
                    w->fe = w->fc;
                }
            } else if (SzPad_Check(side, 0, 32)) {
                SzSound_PlaySE(0, 5);
                w->menu &= 0xf;
            }
            break;
        case 5:
            w->menu &= 0xf;
            break;
        case 6:
            if (SzGame_ActMemCardProc() < 0) {
                w->menu &= 0xf;
            }
            break;
        case 7:
            if (side || !DOTR_CUSTOM_PROC->mode || DOTR_CUSTOM_PROC->maps > 5 ||
                DOTR_CUSTOM_PROC->map >= DOTR_CUSTOM_PROC->maps) {
                w->menu &= 0xf;
                break;
            }
            if (SzPad_Check(side, 2, 0x5000)) {
                if (SzPad_Check(side, 2, 0x1000)) {
                    DOTR_CUSTOM_PROC->map = (DOTR_CUSTOM_PROC->map + DOTR_CUSTOM_PROC->maps - 1) % DOTR_CUSTOM_PROC->maps;
                } else {
                    DOTR_CUSTOM_PROC->map = (DOTR_CUSTOM_PROC->map + DOTR_CUSTOM_PROC->maps + 1) % DOTR_CUSTOM_PROC->maps;
                }
                SzSound_PlaySE(0, 3);
            } else if (SzPad_Check(side, 0, 192)) {
                int n = (DOTR_CUSTOM_PROC->map + 2) % DOTR_CUSTOM_PROC->maps;

                const u8 *cells = saved_terrain(0, n);
                dotr_terrain_grid_t grid = {0};
                if (!cells || terrain_grid(&grid, cells)) break;
                for (int i = 0; i < 49; ++i)
                    SzDuel_SetField(i%7, i/7, grid.field[i]);
                SzSound_PlaySE(0, 4);
                SzGame_SetMenuNum(13, 0);
                SzGame_Push(13, 2);
            } else if (SzPad_Check(side, 0, 32)) {
                SzSound_PlaySE(0, 5);
                w->menu &= 0xf;
            }
            break;
        }
        break;
    case 0x20:
        if (SzPad_Check(side, 0, 32)) {
            SzSound_PlaySE(0, 5);
            w->menu &= 0xf;
        }
        break;
    case 0x30:
        if (SzPad_Check(side, 0, 0xa000)) {
            old = DOTR_CUSTOM_PROC->yes;
            if (SzPad_Check(side, 0, 0x8000)) {
                DOTR_CUSTOM_PROC->yes = 1;
            } else {
                DOTR_CUSTOM_PROC->yes = 0;
            }
            if (DOTR_CUSTOM_PROC->yes != old) {
                SzSound_PlaySE(0, 3);
            }
        } else if (SzPad_Check(side, 0, 192)) {
            SzSound_PlaySE(0, 4);
            if (DOTR_CUSTOM_PROC->yes) {
                SzGame_Pop();
            } else {
                DOTR_CUSTOM_PROC->menu[0] &= 0xf;
                DOTR_CUSTOM_PROC->menu[1] &= 0xf;
            }
        } else if (SzPad_Check(side, 0, 32)) {
            SzSound_PlaySE(0, 5);
            DOTR_CUSTOM_PROC->menu[0] &= 0xf;
            DOTR_CUSTOM_PROC->menu[1] &= 0xf;
        }
        break;
    case 0x40:
        if (DOTR_CUSTOM_PROC->count < 24 || DOTR_CUSTOM_PROC->count > 34 ||
            DOTR_CUSTOM_PROC->last >= DOTR_CUSTOM_PROC->count) {
            w->menu &= 0xf;
            break;
        }
        if (SzPad_Check(side, 2, 12)) {
            if (SzPad_Check(side, 2, 4)) {
                DOTR_CUSTOM_PROC->last = (DOTR_CUSTOM_PROC->last + DOTR_CUSTOM_PROC->count - 5) % DOTR_CUSTOM_PROC->count;
            } else {
                DOTR_CUSTOM_PROC->last = (DOTR_CUSTOM_PROC->last + DOTR_CUSTOM_PROC->count + 5) % DOTR_CUSTOM_PROC->count;
            }
            SzSound_PlaySE(0, 3);
        } else if (SzPad_Check(side, 2, 0x5000)) {
            if (SzPad_Check(side, 2, 0x1000)) {
                DOTR_CUSTOM_PROC->last = (DOTR_CUSTOM_PROC->last + DOTR_CUSTOM_PROC->count - 1) % DOTR_CUSTOM_PROC->count;
            } else {
                DOTR_CUSTOM_PROC->last = (DOTR_CUSTOM_PROC->last + DOTR_CUSTOM_PROC->count + 1) % DOTR_CUSTOM_PROC->count;
            }
            SzSound_PlaySE(0, 3);
        } else if (SzPad_Check(side, 0, 192)) {

            v = DOTR_CUSTOM_PROC->list[(DOTR_CUSTOM_PROC->last + 2) % DOTR_CUSTOM_PROC->count];
            /* Confirm may enter the duel without another preview draw. */
            if (!valid_map_key(v)) break;
            if ((v >> 8) < 2) {
                const u8 *cells = saved_terrain(v >> 8, v & 255);
                dotr_terrain_grid_t grid = {0};
                if (!cells || terrain_grid(&grid, cells)) break;
            }
            row = v >> 8;
            v = v & 0xff;
            if (row < 2) {
                v += row * 5 + 46;
            } else {
                v += 22;
            }
            SzGame_SetMenuNum(2, 0);
            SzGame_SetMenuNum(1, v);
            SzGame_SetMenuNum(3, c->side[0].deck + 1000);
            SzGame_SetMenuNum(4, c->side[1].deck + 1000);
            SzGame_SetMenuNum(28, (DOTR_CUSTOM_PROC->f8[0] ? 1 : 0) | (DOTR_CUSTOM_PROC->f8[1] ? 2 : 0));
            SzGame_SetMenuNum(29, (DOTR_CUSTOM_PROC->fc[0] ? 1 : 0) | (DOTR_CUSTOM_PROC->fc[1] ? 2 : 0));
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
            dotr_game_push_duel(1);
#else
            SzGame_Push(1, 1);
#endif
            SzSound_PlaySE(0, 4);
            return 1;
        } else if (SzPad_Check(side, 0, 32)) {
            SzSound_PlaySE(0, 5);
            DOTR_CUSTOM_PROC->menu[0] &= 0xf;
            DOTR_CUSTOM_PROC->menu[1] &= 0xf;
            if (DOTR_CUSTOM_PROC->mode == 0) {
                MENU(side ^ 1) |= 0x20;
            }
        }
        break;
    }
    return 0;
    }
    switch (m) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            if (SzPad_Check(side, 2, 0xf000)) {

                int row;
                int col;
                unsigned char (*t)[5];

                row = w->cur / 5;
                col = w->cur % 5;
                t = D_002BEAC0_1c6170[DOTR_CUSTOM_PROC->mode ? 1 : 0];
                do {
                    if (SzPad_Check(side, 2, 0x1000)) {
                        col = (col + 4) % 5;
                    } else if (SzPad_Check(side, 2, 0x4000)) {
                        col = (col + 6) % 5;
                    } else if (SzPad_Check(side, 2, 0x8000)) {
                        row = (row + 1) % 2;
                    } else if (SzPad_Check(side, 2, 0x2000)) {
                        row = (row + 3) % 2;
                    }
                    v = t[row][col];
                } while (v == 255 || (v == 7 && !SzData_GetMapEditFlag(side)));
                if (w->menu != v) {
                    w->cur = col + row * 5;
                    w->menu = v;
                    SzSound_PlaySE(0, 3);
                }
            } else if (SzPad_Check(side, 0, 2048)) {
                unsigned char *q = &MENU(side ^ 1);

                if ((*q & 0xf0) == 0x20) {
                    SzSound_PlaySE(0, 4);
                    *q &= 0xf;
                    DOTR_CUSTOM_PROC->menu[0] |= 0x40;
                    DOTR_CUSTOM_PROC->menu[1] |= 0x40;
                } else {
                    SzSound_PlaySE(0, 4);
                    if (DOTR_CUSTOM_PROC->mode) {
                        DOTR_CUSTOM_PROC->menu[0] |= 0x40;
                        DOTR_CUSTOM_PROC->menu[1] |= 0x40;
                    } else {
                        w->menu |= 0x20;
                    }
                }
            } else if (SzPad_Check(side, 0, 192)) {
                SzSound_PlaySE(0, 4);
                switch (w->menu) {
                case 5:
                    SzGame_SetMenuNum(6, 0);
                    SzGame_Push(6, 1);
                    break;
                case 6:
                    SzGame_InitMemCardProc(1);
                    break;
                }
                w->menu |= 0x10;
            } else if (SzPad_Check(side, 0, 32)) {
                if (MENU(side ^ 1) < 8) {
                    SzSound_PlaySE(0, 5);
                    DOTR_CUSTOM_PROC->menu[0] |= 0x30;
                    DOTR_CUSTOM_PROC->menu[1] |= 0x30;
                    DOTR_CUSTOM_PROC->yes = 0;
                } else {
                    SzSound_PlaySE(0, 6);
                }
            }
            break;
        }
    return 0;
}
#undef DOTR_CUSTOM_PROC
#undef DOTR_CUSTOM_PROC_BYTES_AT
#undef DOTR_CUSTOM_PROC_WORDS_AT
#undef MENU
#undef LP
#undef LP2
#undef MAX
#undef MIN
#undef CLAMP
