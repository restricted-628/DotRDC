/* The duel screen, part 2 of 12: windows, hand cards, dialogs, the info panels, fonts, join fades. */

#include "common.h"
#include "dotr_resident_aliases.generated.h"
#include "dreamcast/card_popup.h"
#include "dreamcast/duel_card_draw.h"
#include <errno.h>
#include "dreamcast/duel_player_panels.h"
#include "dreamcast/duel_field_preview.h"
/* Use the callee's SH-4 prototype, not EE register-class declarations. */
#define WINDOW_WORD(p) ((s32)(p))
#define WINDOW_CALLBACK(p) ((void (*)(void))(p))
#define WINDOW_RGB(p) ((u8 *)(p))

static int capture_card_slots(dotr_card_popups_t *result, unsigned first) {
    dotr_card_popups_t next = {0};
    if(!result) return -1;
    next.selection = duelState.b[0xd35] != 0;
    for(unsigned slot = first; slot < 4; ++slot) {
        unsigned kind = duelState.b[0xcb2 + slot];
        if(kind == 24) continue;
        if(kind < 20 || kind > 22) return -1;
        dotr_card_popup_t *item = &next.dialogs[next.count++];
        item->kind = kind;
        item->slot = slot;
        __builtin_memcpy(&item->message, duelState.b + 0xcaa + 2 * slot, 2);
        __builtin_memcpy(&item->dx, duelState.b + 0xc9a + 4 * slot, 2);
        __builtin_memcpy(&item->dy, duelState.b + 0xc9c + 4 * slot, 2);
    }
    *result = next;
    return 0;
}

int dotr_game_card_popups(dotr_card_popups_t *result) {
    return capture_card_slots(result, 0);
}

int dotr_game_gallery_popup(dotr_card_popups_t *result) {
    if(!result) return -EINVAL;
    /* Only SzDuel_OpenMsgPopup commands 5/6/7 use the card text pack.
     * Don't reinterpret the other modes' options or an unused zeroed slot. */
    unsigned kind = duelState.b[0xcb5];
    if(kind >= 20 && kind <= 22) return capture_card_slots(result, 3);
    *result = (dotr_card_popups_t){0};
    return 0;
}


typedef struct {
    u8 pad[0x6A0];
    s32 entries[8];
} Data_001AF140;

/* The address of duel window texture `index` (0..7), or 0. */
s32 SzDuel_GetWindowTexture(s32 index) {
    Data_001AF140 *data = (Data_001AF140 *)duelState.b;

    if ((index < 0) || (index >= 8)) {
        return 0;
    }
    return data->entries[index];
}

typedef struct {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bit2 : 1;
    s8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Flags_001AF180;

typedef struct {
    u8 r, g, b, a;
} Color_001AF180;

typedef struct {
    u8 pad00[4];
    Color_001AF180 color;
} Palette_001AF180;

struct CardNode_001AF180_s {
    f32 x, y;
    u8 pad08[0x3C];
    Color_001AF180 color;
    u8 pad48[0x39];
    Flags_001AF180 flags81;
    u8 pad82;
    Flags_001AF180 flags83;
    u8 pad84[0xC];
    s32 resource;
};

typedef struct {
    CardNode_001AF180 *object;
    u8 pad04[0xC];
    u8 tracks[2][0x10];
    u8 pad30[0x40];
    f32 scale;
    u8 pad74[0x24];
    u16 duration;
    u16 timer;
    u8 pad9C[3];
    Flags_001AF180 flags9F;
} Actor_001AF180;

s32 func_001D9F00(void *, s32);
extern u16 D_00318118;

/* Draws one card of the hand as the 3D card it is on screen. */
static int draw_hand_cards(dotr_duel_hand_draw_t *capture) {
    CardNode_001AF180 *object;
    const int packet = 0;
    extern Palette_001AF180 sideColors[];
    u8 *state = duelState.b;
    s32 i;
    s32 id;
    Actor_001AF180 *actor;
    s32 resource;

    if (func_001AAF60(1) != 1) {
        return packet;
    }
    if (!((Flags_001AF180 *)(state + 0xD67))->bit2) {
        if (state[0xD45] == 0 && state[0xD47] == 0 && state[0xD48] == 0) {
            return packet;
        }
    }
    i = 5;
    do {
        id = state[0xD2C + i];
        actor = func_001CDE70(id);
        if (actor != NULL) {
            object = actor->object;
            if (object != NULL) {
                resource = object->resource;
                if (!object->flags83.bit6) {
                    if (id != 0) {
                        if (state[0xD47] == 0 && state[0xD4F] == id - 1) {
                            object->color = sideColors[state[0xD3C]].color;
                            object->color.a = D_00318118 >> 8;
                        } else {
                            object->color.a = 0;
                        }
                    }
                    int result = 1;
                    if (actor->flags9F.bit2)
                        dotr_duel_card_screen(object, 1, object->x, object->y);
                    else
                        result = dotr_duel_card_world(object, 1);
                    /* Capture before changing the card size for the next tick:
                     * these UVs still belong to the current face. */
                    dotr_duel_card_draw_t *draw = &capture->cards[capture->count];
                    const int status = dotr_duel_capture_board_card(result ? (const void *)resource : NULL,
                                                                   object, draw);
                    if (status < 0)
                        return status;
                    /* Bit 6 is still a hand-owned flight. The original
                     * interpolates a depth bias until placement. Preserve
                     * perspective and priority until the board takes over. */
                    if (status)
                        draw->mode = DOTR_CARD_HAND_FOREGROUND;
                    capture->count += status;
                    if (!actor->flags9F.bit2) {
                        if (0 != id) {
                            if (state[0xD47] != 0) {
                                if (((Flags_001AF180 *)(state + 0xD67))->bit4) {
                                    if (object->flags81.bit4 && result == 0) {
                                        object->flags81.bit4 = 0;
                                        object->flags81.bit6 = 0;
                                    }
                                } else {
                                    if (!object->flags81.bit4 && result == 0) {
                                        object->flags81.bit4 = 1;
                                        object->flags81.bit6 = 1;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        i--;
    } while (i >= 0);
    return packet;
}

int dotr_duel_capture_hand_draw(dotr_duel_hand_draw_t *out) {
    if (!out)
        return -EINVAL;
    out->count = 0;
    const int status = draw_hand_cards(out);
    if (status < 0)
        out->count = 0;
    return status;
}


static void capture_duel_hand_marks(dotr_duel_player_panels_t *out) {
    const u8 *state = duelState.b;
    if (SzGame_GetMode(1) != 1 || state[0xD45] == 0 || state[0xD47] != 0)
        return;
    const int player = duelState.s.turnOwner;
    const int count = SzDuel_GetHandCount(player);
    for (int i = 0; i < count && i < DOTR_DUEL_HAND_CAPACITY; ++i) {
        const void *unit = (const void *)(uintptr_t)(u32)SzDuel_GetUnit(2, i + 1);
        if (!unit)
            continue;
        const f32 *position;
        __builtin_memcpy(&position, (const u8 *)unit + sizeof(void *), sizeof(position));
        if (!position)
            continue;
        const int card = SzDuel_InqHand(player, i);
        if (card < 0)
            continue;
        const bool selected = state[0xD4F] == i;
        const unsigned order = (card & 0xFFF) == 0x3E7 ? 0 : (card & 0xF000) >> 12;
        if (!selected && !order)
            continue;
        out->hand_marks[out->hand_mark_count++] = (dotr_duel_hand_mark_t){
            .x = (s32)position[0] + 0x104,
            .y = (s32)position[1] + 0x8B,
            .pick_order = order,
            .selected = selected,
        };
    }
}

extern char *D_00291130[];
extern u8 duelIcons[]; /* original: gSzDuel_Icon */
extern u8 D_00290828[];
extern u8 D_00290832[];
extern u8 D_00290AA8[];
extern u8 D_00290AB2[];
extern u8 D_00290AF8[];
extern u8 D_00290B02[];


typedef int DotrDrawWord;
struct DotrWindowUnit {
    unsigned char unknown_00[64];
    unsigned char x;
    unsigned char y;
    unsigned char unknown_42[2];
    unsigned char side;
    unsigned char place;
    unsigned char unknown_46[17];
    signed char unknown_57_bit_0 : 1;
    signed char unknown_57_bits_1_3 : 3;
    signed char unknown_57_bit_4 : 1;
    signed char unknown_57_bit_5 : 1;
    signed char unknown_57_bit_6 : 1;
    signed char unknown_57_bit_7 : 1;
};
struct DotrWindowSide {
    unsigned char unknown_000[826];
    unsigned short points;
    unsigned char player;
    unsigned char x;
    unsigned char y;
    unsigned char unknown_33f[2];
    unsigned char hand;
    unsigned char unknown_342[4];
    signed char unknown_346_bit_0 : 1;
    signed char unknown_346_high : 7;
    unsigned char unknown_347[9];
};
struct DotrWindowControl {
    struct DotrWindowSide sides[2];
    unsigned char unknown_6a0[40];
    struct DotrWindowUnit *unit_6c8;
    struct DotrWindowUnit *unit_6cc;
    unsigned char unknown_6d0[1416];
    unsigned int unknown_c58;
    unsigned char unknown_c5c[217];
    unsigned char unknown_d35;
    unsigned char unknown_d36[6];
    unsigned char side;
    unsigned char unknown_d3d;
    unsigned char slide;
    unsigned char slide2;
    unsigned char x;
    unsigned char y;
    unsigned char x2;
    unsigned char y2;
    unsigned char unknown_d44;
    unsigned char unknown_d45;
    unsigned char unknown_d46;
    unsigned char unknown_d47;
    unsigned char unknown_d48;
    unsigned char unknown_d49[6];
    unsigned char unknown_d4f;
    unsigned char unknown_d50[3];
    unsigned char unknown_d53;
    unsigned char unknown_d54;
    unsigned char unknown_d55[2];
    unsigned char unknown_d57;
    unsigned char unknown_d58[13];
    signed char unknown_d65_low : 4;
    signed char unknown_d65_bit_4 : 1;
    signed char unknown_d65_high : 3;
    signed char unknown_d66_low : 3;
    signed char unknown_d66_bit_3 : 1;
    signed char unknown_d66_bits_4_6 : 3;
    signed char unknown_d66_bit_7 : 1;
    signed char unknown_d67_bit_0 : 1;
    signed char unknown_d67_bit_1 : 1;
    signed char unknown_d67_bit_2 : 1;
    signed char unknown_d67_bit_3 : 1;
    signed char unknown_d67_bit_4 : 1;
    signed char unknown_d67_high : 3;
};
extern struct DotrWindowControl D_00317490_b;
static bool advance_duel_window(struct DotrWindowControl *window) {
    if (window->unknown_d67_bit_1)
        return false;
    bool toward_visible = window->unknown_d67_bit_0;
    int step = 8;
    if ((window->unknown_d67_bit_2 || window->unknown_d45 || window->unknown_d47 || window->unknown_d48) &&
        !window->unknown_d65_bit_4) {
        toward_visible = true;
        step = 16;
    }
    if (toward_visible) {
        int slide = window->slide - step;
        window->slide = slide > 0 ? slide : 0;
    } else {
        int slide = window->slide + step;
        window->slide = slide < 128 ? slide : 128;
        if (window->slide == 128) {
            window->side = window->unknown_d54;
            window->unknown_d3d = window->unknown_d53;
            window->unknown_d67_bit_0 = window->unknown_d66_bit_7;
            const struct DotrWindowSide *side = &window->sides[window->side];
            window->x = side->x;
            window->y = side->y;
        }
    }
    return window->slide != 128;
}

static bool reveal_duel_panel_counts(unsigned side, unsigned window_side, const bool human[2]) {
    return (!human[0] && !human[1]) || human[window_side] == (side == window_side);
}

static int panel_portrait_row(unsigned side) {
    const int leader = SzData_GetLeader(side, SzData_GetCurrentDeck(side));
    if (leader == 999)
        return -1;
    const int alternate = SzData_ExchSpecial(side, leader);
    return alternate == leader ? leader : alternate - 0xAB;
}

void dotr_duel_player_panel_portraits(int16_t rows[2]) {
    for (unsigned side = 0; side < 2; ++side)
        rows[side] = panel_portrait_row(side);
}

typedef struct {
    struct DotrWindowUnit *unit;
    int column, row, side, top, mode, frame_style;
    bool highlight;
} DotrWindowCardRequest;

static DotrWindowCardRequest window_card_request(struct DotrWindowUnit *unit,
                                                 int column, int row, int side,
                                                 int top, int mode, int style, bool highlight) {
    return (DotrWindowCardRequest){unit, column, row, unit ? unit->side : side,
                                    top, mode, style, highlight};
}

static unsigned advance_window_card_requests(struct DotrWindowControl *g,
                                             DotrWindowCardRequest out[DOTR_DUEL_CARD_INFO_COUNT]) {
    const struct DotrWindowSide *side = &g->sides[g->side];
    unsigned count = 0;
    const int top = 368 + g->slide;
    if (g->unknown_d45 || g->unknown_d47) {
        struct DotrWindowUnit *other = g->unit_6cc;
        struct DotrWindowUnit *unit = (void *)SzDuel_GetUnit(2, g->unknown_d4f + 1);
        const bool hide = g->unknown_d67_bit_3 || (!g->unknown_d67_bit_4 && g->unknown_d47);
        const int slide = g->slide2 + (hide ? -16 : 16);
        g->slide2 = slide < 0 ? 0 : slide > 128 ? 128 : slide;
        const unsigned command = g->unknown_d57;
        if ((command >= 81 && command <= 83) ||
            (g->unknown_d35 == 83 && command >= 32 && command <= 34))
            other = g->unit_6c8;
        if (g->slide2)
            out[count++] = window_card_request(unit, side->x, side->y, g->side,
                                                top - (g->slide2 >> 1), -1, 6, true);
        out[count] = window_card_request(other, side->x, side->y, g->side, top, -1, 3, count == 0);
    } else {
        int x = -1, y = -1, primary = 1, secondary = 1;
        struct DotrWindowUnit *unit = g->unit_6c8, *other = g->unit_6cc;
        if (unit && unit->place < 11 && other && other->place < 11) {
            const int control = Ta_IsUnitControl(unit->side, unit->place);
            const int other_control = Ta_IsUnitControl(other->side, other->place);
            if (control != other_control) {
                primary = Ta_IsVisualAttrAdv(unit->side, unit->place, other->side, other->place);
                secondary = primary < 0 ? primary : 2 - primary;
            }
        }
        if (unit && unit->place < 11 && unit->unknown_57_bit_6) {
            g->x = unit->x;
            g->y = unit->y;
            if (side->x != g->x || side->y != g->y) {
                x = side->x;
                y = side->y;
                if (!g->slide2) {
                    g->x2 = x;
                    g->y2 = y;
                }
            }
        } else if (g->unknown_d57 == 24 || g->unknown_d57 == 62 || g->unknown_d57 == 48) {
            g->x = side->x;
            g->y = side->y;
        }
        const bool visible = g->x2 == x && g->y2 == y && SzDuel_GetMapUnit(x, y) != 0;
        const int slide = g->slide2 + (visible ? 16 : -16);
        g->slide2 = slide < 0 ? 0 : slide > 128 ? 128 : slide;
        if (g->slide2) {
            unit = (void *)SzDuel_GetMapUnit(g->x2, g->y2);
            out[count++] = window_card_request(unit, g->x2, g->y2, g->side,
                                                top - (g->slide2 >> 1), secondary, 3, true);
        }
        unit = (void *)SzDuel_GetMapUnit(g->x, g->y);
        out[count] = window_card_request(unit, side->x, side->y, g->side,
                                         top, primary, 3, count == 0);
    }
    return count + 1;
}

static void capture_window_detail(struct DotrWindowControl *g, dotr_duel_window_detail_t *out);

static int duel_command_guide_choice(void);

int dotr_duel_capture_player_panels(dotr_duel_player_panels_t *out) {
    if (!out)
        return -1;
    struct DotrWindowControl *window = &D_00317490_b;
    if (!advance_duel_window(window))
        return 0;
    const bool human[2] = {SzDuel_GetPlayer(0) >= 100, SzDuel_GetPlayer(1) >= 100};
    dotr_duel_player_panels_t captured = {.side = window->side, .slide = window->slide};
    for (unsigned side = 0; side < 2; ++side) {
        const DuelPlayer *player = &duelState.s.players[side];
        dotr_duel_player_panel_t *panel = &captured.panels[side];
        panel->life_points = player->lifePoints;
        panel->reveal_counts = reveal_duel_panel_counts(side, window->side, human);
        panel->human = player->duelistId >= 100;
        panel->deck = SzDuel_GetDeckCount(side);
        panel->portrait_row = panel_portrait_row(side);
        if (panel->reveal_counts) {
            panel->power = player->summonPower;
            panel->monsters = SzDuel_GetUnitMonsterCount(side);
            panel->spells = SzDuel_GetUnitSpellCount(side);
        }
    }
    const struct DotrWindowSide *side = &window->sides[window->side];
    capture_window_detail(window, &captured.detail);
    captured.guide_variant = duel_command_guide_choice();
    captured.field_kind = SzDuel_GetField(side->x, side->y);
    capture_duel_hand_marks(&captured);
    *out = captured;
    return 1;
}

#define func_001B3790_b(p,c,k,f,x,y) lSzDuel_DrawWindow_FieldPiece_Pipe(p,c,k,x,y,f)
#define func_001DF540_b(s,i) ((struct DotrWindowUnit *)SzDuel_GetUnit(s,i))
#define func_001E36E0_b(x,y) ((struct DotrWindowUnit *)SzDuel_GetMapUnit(x,y))
#define func_001B3100_b lSzDuel_DrawWindow_CommandGuide_Pipe
#define func_001B4780_b lSzDuel_DrawWindow_Frame_Pipe
#define func_001B6EA0_b SzDuel_DrawWindow_FontDigit_Pipe


typedef struct Flags_001B22F0 {
    signed char bit0 : 1;
    signed char bit1 : 1;
    signed char bit2 : 1;
    signed char rest : 5;
} Flags_001B22F0;

typedef struct Card_001B22F0 {
    s32 active;
    u8 pad04[0x38];
    u16 id;
    u8 type;
    u8 attribute;
    u8 pad40[4];
    u8 owner;
    u8 state;
    u8 pad46[3];
    u8 count1;
    u8 count2;
    u8 pad4B[0xD];
    Flags_001B22F0 flags;
} Card_001B22F0;

static unsigned window_card_stat(int value) {
    return value < 0 ? 0 : value > 9999 ? 9999 : value;
}

static void capture_card_info(const DotrWindowCardRequest *request, dotr_duel_card_info_t *out) {
    Card_001B22F0 *card = (void *)request->unit;
    *out = (dotr_duel_card_info_t){.side = request->side, .top = request->top,
                                   .frame_style = request->frame_style, .highlight = request->highlight};
    if (!card || !card->active)
        return;

    const int kind = card->type >> 5;
    const bool hidden = SzGame_GetMenuNum(0x1e) && card->state > 0 && lSzDuel_IsUnitHide(card);
    out->advantage = request->mode;
    if (hidden) {
        out->kind = DOTR_DUEL_INFO_HIDDEN;
        out->name_message = 0x1c;
        out->type_message = 0x1d;
        out->rank_message = 0x51;
    } else {
        const unsigned type = card->type & 31;
        const int rank = SzData_GetRank(request->side, card->id);
        out->kind = kind != 0 ? DOTR_DUEL_INFO_CARD :
                    card->state ? DOTR_DUEL_INFO_MONSTER : DOTR_DUEL_INFO_LEADER;
        out->rank = rank;
        out->rank_message = rank + 0x52;
        out->name_message = SzDuel_GetMsgName(card->id);
        out->type_message = kind ? kind + 0x1e : type + 0x25;
        out->type_icon = kind ? kind + 0x14 : type;
        out->attribute = SzDuel_Kind2Attr(kind, card->attribute);
        if (kind == 0) {
            const int x = request->column, y = request->row;
            if (!card->state) {
                const u8 *player = duelState.b + request->side * 0x350;
                if (duelState.b[0xD3C] == card->owner) {
                    const int deck = SzDuel_GetDeckCount(card->owner);
                    const int hand = SzDuel_GetHandCount(card->owner);
                    if ((player[0x346] & 1) && deck + hand > 0) {
                        out->summon_icon = true;
                        out->summon_ready = deck > 0 && player[0x344] > 0 && !(player[0x344] & 0x80);
                    }
                }
                for (unsigned i = 4; i <= 16; ++i) {
                    if (SzDuel_GetUnitLeaderAbility2(card, i, 0))
                        out->leader_abilities |= 1u << (i - 4);
                }
            } else {
                out->attack = window_card_stat(Ta_GetParamOfs((s32)card, x, y, 1) + SzDuel_GetUnitAP2(card, 0));
                out->defense = window_card_stat(Ta_GetParamOfs((s32)card, x, y, 0) + SzDuel_GetUnitDP2(card, 0));
                out->land_effect = CheckLandAgreement(SzDuel_GetField(x, y), card);
                out->monster_effect = SzDuel_GetUnitConstEffect2(card, 0) != NULL;
            }
            out->extended_range = (GetMoveRange((s32)card, x, y) & 15) > 1;
        }
    }

    if ((kind != 0 || card->state != 0) && !card->flags.bit2)
        out->bind = card->count1 > card->count2 ? card->count1 : card->count2;
}

static void capture_window_detail(struct DotrWindowControl *g, dotr_duel_window_detail_t *out) {
    DotrWindowCardRequest banners[DOTR_DUEL_CARD_INFO_COUNT];
    out->count = advance_window_card_requests(g, banners);
    for (unsigned i = 0; i < out->count; ++i)
        capture_card_info(&banners[i], &out->card_info[i]);

    out->badge_alpha = D_00318118 >> 8;
    out->turn_remaining = 100 - g->unknown_d3d;
    out->controller_visible = g->unknown_d44 != 0;
    if (out->controller_visible) {
        const unsigned side = WhoGoesFirst;
        const u8 *player = duelState.b + side * 0x350;
        s32 view_yaw;
        __builtin_memcpy(&view_yaw, player + 0x1D4, sizeof(view_yaw));
        const int16_t angle = (uint16_t)((side ? 0xc000u : 0x4000u) - (uint32_t)view_yaw);
        out->controller_cos = RhMath_CosI(angle);
        out->controller_sin = RhMath_SinI(angle);
        out->controller_alpha = g->unknown_d44;
        out->controller_y = 72 - g->slide;
    }

    out->cost_visible = g->unknown_d48 != 0;
    if (out->cost_visible) {
        out->cost_side = duelState.b[0xD54];
        out->cost_y = 54 - g->slide + (g->unknown_d45 - 128);
        out->cost_hidden = SzDuel_GetPlayer(WhoGoesFirst) < 0x20 &&
                           SzDuel_GetPlayer(duelState.b[0xD3C] ^ 1) >= 0x64;
        if (!out->cost_hidden) {
            out->level = SzDuel_GetUnitLevel(2, duelState.b[0xD4F] + 1, 0);
            out->summon_cost = duelState.b[0xD4E] ? Ta_GetSummonCost() : out->level;
        }
    }
}


typedef struct {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bit2 : 1;
    s8 bit3 : 1;
    s8 bit4 : 1;
    s8 bit5 : 1;
    s8 bit6 : 1;
    s8 bit7 : 1;
} Flags_001B3100;

typedef struct {
    u8 pad[0x44];
    u8 x;
    u8 y;
    u8 pad46[0x11];
    Flags_001B3100 flags;
} Card_001B3100;

typedef struct {
    u8 pad[0x33D];
    u8 x;
    u8 y;
    u8 pad33F[7];
    Flags_001B3100 flags;
    u8 pad347[0x381];
    Card_001B3100 *card;
    Card_001B3100 *other;
    u8 pad6D0[0x66C];
    u8 player;
    u8 padD3D[0x29];
    Flags_001B3100 state;
} State_001B3100;

typedef struct {
    u16 graphic : 10;
    u16 x : 3;
    u16 y : 3;
    u16 text;
} Entry_001B3100;

typedef struct {
    u8 pad[0xC];
    s32 width;
} Text_001B3100;
extern Entry_001B3100 D_00291180[];
extern u8 Player_GameState;
#pragma opt_propagation reset

static int duel_command_guide_choice(void) {
    State_001B3100 *state = (State_001B3100 *)duelState.b;
    State_001B3100 *player = (State_001B3100 *)(duelState.b + WhoGoesFirst * 0x350);
    s32 choice = -1;
    s32 value, otherValue;

#include "duel_command_guide_choice.inc"
    return choice;
}


typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Tag_001B3790;

typedef struct {
    u8 pad[4];
    u8 b;
    u8 g;
    u8 r;
    u8 a;
} Source_001B3790;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Color_001B3790;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_001B3790;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Vertex_001B3790;

typedef struct {
    u64 tag[2];
    Color_001B3790 color;
    Vertex_001B3790 vertex0;
    Vertex_001B3790 vertex1;
    u64 end;
} Box_001B3790;

typedef struct {
    u64 tag[2];
    Color_001B3790 color;
    u64 uv0;
    Vertex_001B3790 vertex0;
    u64 uv1;
    Vertex_001B3790 vertex1;
    u64 test;
    s64 texture0;
    s64 texture1;
    u64 clamp;
} Sprite_001B3790;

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
} View_001B3790;

typedef union {
    dotr_quadword q;
    s32 w[4];
} Params_001B3790;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
} Vec_001B3790;

/* Sets a sprite corner's texture coordinates. */
static inline void set_uv_001B3790(UV_001B3790 *p, s32 u, s32 v) {
    p->u = u;
    p->v = v;
}

int dotr_duel_capture_field_preview(const dotr_duel_player_panels_t *hud,
                                    dotr_duel_preview_record_t record, void *context) {
    extern Params_001B3790 D_002912D0;
    extern s32 RotY;
    extern u8 sideColors_2[];
    if (!hud || !record || hud->side > 1 || hud->slide >= 128 || hud->field_kind >= 10)
        return -1;
    const unsigned slot = 74 + hud->field_kind;
    if (!SzModel_IsModelDisp(slot))
        return 0;

    View_001B3790 view;
    RhView_GetCurView(&view);
    if (!RhView_PushStack())
        return 0;

    view.targetZ = func_001A6C60(view.targetX * view.targetX + view.targetZ * view.targetZ);
    view.targetX = 0.0f;
    RhGeom_NormalizeVector(&view.targetX);
    view.eyeX = -view.targetX * 100.0f;
    view.eyeY = -view.targetY * 100.0f - 25.0f;
    view.eyeZ = -view.targetZ * 100.0f;
    view.roll = 0;
    RhView_Modify(&view);

    Vec_001B3790 intensity;
    SzModel_GetIntensity(slot, &intensity.x);
    Vec_001B3790 front = intensity;
    front.z = 1.0f;
    SzModel_SetIntensity(slot, &front.x);
    const Source_001B3790 *ink = &((const Source_001B3790 *)sideColors_2)[hud->side];
    const uint32_t background = 0xff000000u | ((u32)ink->r << 16) | ((u32)ink->g << 8) | ink->b;
    const int rotation[3] = {D_002912D0.w[0], RotY, D_002912D0.w[2]};
    const int status = record(slot, rotation, background, context);
    SzModel_SetIntensity(slot, &intensity.x);

    RhView_PopStack();
    RhView_GetCurView(&view);
    RhView_Modify(&view);
    if (status >= 0)
        RotY = (s32)((u32)RotY + 0x200u);
    return status;
}


#include "window_icon.inc"

typedef struct {
    u8 texture;
    u8 padding;
    u16 left;
    u16 top;
    u16 right;
    u16 bottom;
} Glyph_001B6F70;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_001B6F70;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} XYZ_001B6F70;

typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Header_001B6F70;

typedef struct {
    u64 uv;
    XYZ_001B6F70 xyz;
} Corner_001B6F70;

typedef struct {
    u64 header[2];
    u8 r, g, b, a;
    f32 q;
    Corner_001B6F70 corners[4];
    u64 extra[4];
} Sprite_001B6F70;

/* The glyph index of a character in the window font (A-Z, 0-9, ?), or -1. */
static s32 lSzDuel_GetFontIndex(s8 character) {
    s32 result = -1;

    if (character >= 'A' && character <= 'Z') {
        result = character - 'A';
    } else if (character >= 'a' && character <= 'z') {
        result = character - 'a';
    } else if (character >= '0' && character <= '9') {
        result = character - '0' + 26;
    } else if (character == '?') {
        result = 36;
    }
    return result;
}

typedef struct Glyph_001B76E0 {
    u16 unk0;
    u16 left;
    u16 unk4;
    u16 right;
    u16 unk8;
} Glyph_001B76E0;

extern u8 windowFontSizes[]; /* original: gSzDuel_abFontSize */
extern u8 D_002BE951[];
extern Glyph_001B6F70 windowFontGlyphs[];

/* Measures `count` characters of `text` in window font `font`: the width and height through
   `outWidth`/`outHeight`. */
void lSzDuel_GetFontSize(s32 font, s32 flags, s32 count, s8 *text, s32 *outWidth, s32 *outHeight) {
    s32 width;
    s32 lineHeight;
    s32 proportional;
    s32 maxWidth;
    s32 lineWidth;
    s32 height;
    s32 i;
    s32 halfWidth;
    s32 glyphBase;
    s8 *character;
    s32 glyph;
    Glyph_001B6F70 *entry;

    width = windowFontSizes[font * 2];
    lineHeight = D_002BE951[font * 2];
    proportional = 0;
    maxWidth = 0;
    lineWidth = 0;
    height = 0;
    if (flags & 1) {
        proportional = 1;
    }
    for (i = 0; i < count; i++) {
        halfWidth = width >> 1;
        glyphBase = font * 37;
        character = text + i;
        glyph = lSzDuel_GetFontIndex(*character);
        if (glyph < 0) {
            if (*character == '\n') {
                if (maxWidth < lineWidth) {
                    maxWidth = lineWidth;
                }
                height += lineHeight;
                lineWidth = 0;
            } else {
                lineWidth += proportional ? halfWidth : width;
            }
        } else {
            entry = &windowFontGlyphs[glyph + glyphBase];
            if (proportional) {
                lineWidth += entry->right - entry->left;
            } else {
                lineWidth += width;
            }
        }
    }
    if (maxWidth < lineWidth) {
        maxWidth = lineWidth;
    }
    height += lineHeight;
    if (outWidth != 0) {
        *outWidth = maxWidth;
    }
    if (outHeight != 0) {
        *outHeight = height;
    }
}


#if defined(DOTR_DREAMCAST_FIRST_PRACTICE)
#include "dreamcast/practice_entry.h"
#include "dreamcast/practice_mode.h"
#include "dreamcast/c605_card.h"
#include "dreamcast/duel_card_draw.h"
#include "dreamcast/duel_player_panels.h"

int dotr_duel_capture_join_cards(dotr_duel_card_draw_t cards[2]) {
    extern s32 CurrentlySelectedUnit;
    if(!cards)
        return -EINVAL;
    if(!dotr_duel_player_panels_mode_draw() || !CurrentlySelectedUnit)
        return 0;
    const u8 *state = duelState.b;
    const s32 left = *(const s32 *)(state + 0x6C8);
    const s32 right = *(const s32 *)(state + 0x6CC);
    const unsigned alpha = state[0xD3B];
    if(!right || !alpha)
        return 0;
    if(!left)
        return -EBADMSG;

    dotr_duel_effect_card_session();
    const int l = dotr_duel_capture_join_card((const void *)left, -150.0f, alpha, &cards[0]);
    if(l <= 0)
        return l < 0 ? l : -EBADMSG;
    const int r = dotr_duel_capture_join_card((const void *)right, 150.0f, alpha, &cards[1]);
    return r > 0 ? 2 : (r < 0 ? r : -EBADMSG);
}

static int duel_modal(dotr_duel_modal_t *out) {
    const DuelState *d=&duelState.s;
    const u8 *state=duelState.b;
    unsigned type=d->popupState[0], value=d->popupValue[0];
    if(type==24) return 0;
    int y=d->popupPos[0][1];
    *out=(dotr_duel_modal_t){.active=true,.type=type,.side=state[0xd54],
        .selection=state[0xd35],.flags=state[0xd36],.y=type==7 ? y : 512-8*y};
    out->prompt=((unsigned)SzGame_GetFrameCount()/5)%3;
    if(type<=6) {
        if(out->side>1) return -ERANGE;
        out->portrait=panel_portrait_row(out->side);
        if(type<2) out->message=value;
    }
    if(type<=8) return 0;
    if(type<=11) {
        unsigned id=value&0x3fff;
        if(id>=854) return -ERANGE;
        out->message=SzDuel_GetMsgName(id);
        if(type!=11) {
            out->side=value>>15;
            out->type=9+((value>>14)&1);
            out->rank=SzData_GetRank(out->side,id);
            if(out->rank>12) return -ERANGE;
            out->picture=(dotr_native_picture_t){.row=id,.left=256,.top=out->y+136,
                                                .extent=128,.depth=0xfffffe};
        }
        return 0;
    }
    if(type!=14) return -ENOTSUP;
    unsigned page=out->flags&127;
    if(page>1) return -ERANGE;
    out->side=page;
    out->cursor=state[0xd5e + page];
    out->players[0]=185+(SzDuel_GetPlayer(0)<100);
    out->players[1]=187+(SzDuel_GetPlayer(1)<100);
    const u16 *cards=page ? d->deckList : d->trunkList;
    unsigned start=page ? d->deckTop : d->trunkTop;
    unsigned end=page ? d->deckCount : d->trunkCount;
    if(end>120 || start>end || (start<end && !cards)) return -EBADMSG;
    for(unsigned n=0;n<5 && start+n<end;++n) {
        unsigned id=cards[start+n];
        const CardConstInfo *info=SzDuel_GetCardConstInfo(id);
        if(!info) continue;
        unsigned kind=info->kind>>5;
        out->rows[n].message=SzDuel_GetMsgName(id);
        out->rows[n].icon=kind ? 20+kind : info->kind&31;
        out->count=n+1;
    }
    return 0;
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "campaign.h"
int dotr_map_popup_capture(dotr_duel_modal_t *modal) {
    *modal=(dotr_duel_modal_t){0};
    if(campaignWork.iconUnderCursor==2 && campaignWork.helpOpen && duelState.s.popupState[0]==7)
        return duel_modal(modal);
    if(campaignWork.unk543E && duelState.s.popupState[3]==22)
        *modal=(dotr_duel_modal_t){.active=true,.type=22,.message=duelState.s.popupValue[3],
            .selection=duelState.b[0xd35],.y=duelState.s.popupPos[3][1]};
    return 0;
}
#endif

static int duel_detail(dotr_practice_after_t *frame) {
    u8 *state=duelState.b;
    unsigned side=state[0xd54], card;
    if(state[0xd35]==24) {
        const u8 *unit=*(const u8 **)(state+0x6c8);
        if(!unit) return -EBADMSG;
        card=*(const u16 *)(unit+0x3c);
        side=unit[0x44];
    } else if(state[0xd35]==45 || state[0xd35]==48) {
        card=duelState.s.popupValue[1];
        side=state[0xd36]&127;
    } else {
        int id=SzDuel_InqHand(side,state[0xd4f]);
        card=id<0 ? 999 : id&0xfff;
    }
    int rc=dotr_duel_detail_capture(&frame->detail,card,side);
    if(rc) return rc;
    if(frame->detail.has_picture)
        frame->detail.picture.depth=frame->detail.depth;
    state[0xd5c]=side;
    frame->detail_visible=true;
    return 0;
}

int dotr_first_practice_after(dotr_practice_after_t *frame) {
    const u8 *state = duelState.b;
    if(!frame)
        return -EINVAL;
    /* The join fade and cards share SzGame_ModeDrawAfter's mode gate.
     * A previous duel's fade byte is not a global screen overlay. */
    const unsigned fade = dotr_duel_player_panels_mode_draw() ? state[0xD3A] : 0;
    if(fade > 128)
        return -EBADMSG;
    /* The opening cover belongs to the camera, not the two-card join.
     * States 1/2 can wait for the effect and sound readiness barriers. */
    const unsigned phase = state[0xD57];
    *frame=(dotr_practice_after_t){.fade=fade,
        .turn_reveal=fade && (phase == 1 || phase == 2 || phase == 0x15) &&
            dotr_lesson_pair(DUEL_PLAYER(0)->duelistId, DUEL_PLAYER(1)->duelistId)};
    int rc=duel_modal(&frame->modal);
    if(rc) return rc;
    for(unsigned slot = 1; slot < 4; ++slot) {
        const unsigned type = state[0xCB2 + slot];
        if(type == 0x18)
            continue;
        if(slot==1 && type==17) {
            rc=duel_detail(frame);
            if(rc) return rc;
            continue;
        }
        if(slot==2 && type==18) continue; /* card-media batch */
        if(slot == 2 && type == 0x17) {
            frame->hand_visible = 1;
            frame->hand_x = duelState.s.popupPos[slot][0];
            frame->hand_y = duelState.s.popupPos[slot][1];
            continue;
        }
        if(slot != 3 || (type!=15 && type!=16 && (type<19 || type>22)))
            return -ENOTSUP;
        frame->message=duelState.s.popupValue[slot];
        frame->notice=type;
        frame->selection=state[0xd35];
        frame->dialog=type==15 ? DOTR_PRACTICE_TUTORIAL :
                      type==19 ? DOTR_PRACTICE_CARD_NAME : DOTR_PRACTICE_NOTICE;
        frame->x=duelState.s.popupPos[slot][0];
        frame->y=duelState.s.popupPos[slot][1];
        frame->brightness=SzDuel_WindowIntensity(1);
    }
    return 0;
}
#endif
