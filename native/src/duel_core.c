/* Recovered card containers and shared native duel setup. */
#include "duel_core.h"
#include "practice.h"
#include <string.h>

DuelStateBytes duelState;
extern const u8 dotr_retail_duel_maps[DUEL_RETAIL_MAPS][DUEL_BOARD_CELLS];

bool duel_read_map(unsigned stage, u8 terrain[DUEL_BOARD_CELLS]) {
    if (stage >= DUEL_MAP_COUNT || !terrain) return false;
    const u8 *source;
    if (stage < DUEL_RETAIL_MAPS) {
        source = dotr_retail_duel_maps[stage];
    } else {
        unsigned edited_map = stage - DUEL_RETAIL_MAPS;
        const u8 *profile = SzData_GetData(edited_map / DUEL_PROFILE_MAPS);
        source = profile + 0xfea3 + (edited_map % DUEL_PROFILE_MAPS) * DUEL_BOARD_CELLS;
    }
    for (unsigned cell = 0; cell < DUEL_BOARD_CELLS; ++cell) {
        if (source[cell] > 9) return false;
    }
    memcpy(terrain, source, DUEL_BOARD_CELLS);
    return true;
}

static bool valid_card(unsigned card) {
    return card < CARD_COUNT && card != CARD_REJECTED;
}

bool duel_setup_profiles(duel_setup_t *setup, unsigned stage, unsigned first_side,
                         const unsigned player_modes[2], const u16 life[2],
                         const u8 summon_charge[2]) {
    if (!setup || !player_modes || first_side > 1) return false;
    /* From stage 22 the PS2 keeps the LP and charge supplied by its caller. */
    if (stage >= 22 && (!life || !summon_charge)) return false;
    duel_setup_t candidate = {0};
    if (!duel_read_map(stage, candidate.terrain)) return false;
    candidate.stage = stage;
    candidate.first_side = first_side;
    for (unsigned side = 0; side < 2; ++side) {
        if (player_modes[side] % 1000 > 127) return false;
        int deck = SzData_GetCurrentDeck(side);
        if (deck < 0 || deck >= 3) return false;
        int leader = SzData_GetLeader(side, deck);
        if (leader < 0 || leader >= 683 || !valid_card(leader)) return false;
        candidate.leader[side] = leader;
        candidate.player[side] = player_modes[side] % 1000;
        candidate.shuffle[side] = player_modes[side] >= 1000;
        candidate.life[side] = stage < 22 ? 4000 : life[side];
        candidate.summon_charge[side] = stage < 22 ? 3 : summon_charge[side];
        if (candidate.life[side] > 9999 || candidate.summon_charge[side] > 127) return false;
        for (unsigned slot = 0; slot < 40; ++slot) {
            int card = SzData_GetCardNo(side, deck, slot);
            if (!valid_card((unsigned)card)) return false;
            candidate.deck[side][slot] = card;
        }
    }
    *setup = candidate;
    return true;
}

/* Filling random free slots gives a random permutation. The bounded native
 * shuffle avoids re-rolling occupied slots and uses the resident PRNG. */
static void shuffle_deck(u16 cards[40]) {
    for (unsigned count = 40; count > 1; --count) {
        const u32 range = 0x80000000u;
        const u32 limit = range - range % count;
        u32 random;
        do {
            random = (u32)func_0019A5C8();
        } while (random >= limit);
        unsigned slot = random % count;
        u16 card = cards[count - 1];
        cards[count - 1] = cards[slot];
        cards[slot] = card;
    }
}

bool duel_core_start(const duel_setup_t *setup) {
    if (!setup || setup->first_side > 1 || setup->stage >= DUEL_MAP_COUNT) return false;
    for (unsigned side = 0; side < 2; ++side) {
        if (setup->player[side] > 127 || setup->life[side] > 9999 || setup->summon_charge[side] > 127)
            return false;
        for (unsigned slot = 0; slot < 40; ++slot) {
            if (!valid_card(setup->deck[side][slot])) return false;
        }
    }
    memset(&duelState, 0, sizeof(duelState));
    for (unsigned side = 0; side < 2; ++side) {
        DuelPlayer *p = DUEL_PLAYER(side);
        SzDuel_InitDeck(side);
        SzDuel_InitHand(side);
        SzDuel_InitGrave(side);
        u16 cards[40];
        memcpy(cards, setup->deck[side], sizeof(cards));
        if (setup->shuffle[side]) shuffle_deck(cards);
        for (unsigned slot = 0; slot < 40; ++slot) {
            s32 placed = SzDuel_SetDeck(side, slot, cards[slot]);
            assert(placed);
        }
        SzDuel_SetPlayer(side, setup->player[side]);
        SzDuel_CalcLP(side, DUEL_CALC_SET, setup->life[side]);
        SzDuel_CalcSummonPower(side, DUEL_CALC_SET, 4);
        SzDuel_SetSummonCharge(side, setup->summon_charge[side]);
        SzDuel_SetHandPhase(side, 1);
        p->cursorX = 3;
        p->cursorZ = side ? 0 : 6;
        p->cursorHeight = 40;
        p->cameraOrbit[0] = 200;
        p->cameraOrbit[1] = side ? 0xC000 : 0x4000;
        p->cameraOrbit[2] = 0x2000;
    }
    duelState.b[0xD37] = setup->stage;
    DUEL_STATE->turnFirst = setup->first_side;
    DUEL_STATE->turnOwner = setup->first_side;
    SzDuel_SetWindowDisp(1);
    SzDuel_SetWindowDraw(1);
    return true;
}

bool duel_setup_practice(duel_setup_t *setup, unsigned lesson) {
    if (!setup || lesson >= PRACTICE_LESSONS) return false;
    duel_setup_t candidate = {.life = {4000, 4000}, .summon_charge = {3, 3}};
    if (!duel_read_map(0, candidate.terrain)) return false;
    for (unsigned side = 0; side < 2; ++side) {
        const u16 *deck = gSzData_ConstDeck[17 + 2 * lesson + side];
        candidate.player[side] = 32 + lesson;
        candidate.leader[side] = deck[0] & 4095;
        for (unsigned slot = 0; slot < 40; ++slot) {
            candidate.deck[side][slot] = deck[slot + 1] & 4095;
        }
    }
    *setup = candidate;
    return true;
}

extern const u16 dotr_destiny_cards[8][3];

/* Ta_GetDestinyDraw adds the leader class and rank offsets to 10/20/70.
 * A used flag survives later turns. The draw leaves the deck card in place. */
static unsigned destiny_card(unsigned side, unsigned kind, unsigned flags) {
    static const s8 offsets[][2] = {
        {0,0},{2,1},{12,6},{2,1},{5,3},{8,4},{6,3},{0,0},{12,6},{10,5},
        {14,7},{15,8},{8,4},{14,7},{3,1},{10,5},{2,1},{13,6},{10,5},{10,5},{-5,-2},
    };
    unsigned row = flags & 15;
    if (row >= 8 || kind >= sizeof(offsets) / sizeof(offsets[0])) return CARD_NONE;
    int bonus = (flags & 0x70) * 5;
    int first = 10 + offsets[kind][0] + bonus;
    int second = 20 + offsets[kind][1] + (bonus >> 1);
    int roll = (100u * (u64)func_0019A5C8()) >> 31;
    unsigned choice = roll < first ? 0 : roll < first + second ? 1 : 2;
    SzDuel_SetDestinyFlag(side, flags | 0x80);
    return dotr_destiny_cards[row][choice];
}

bool duel_draw_hand(unsigned side, unsigned leader) {
    if (side > 1 || leader >= 683) return false;
    unsigned flags = SzDuel_InqDestinyFlag(side);
    unsigned hand = SzDuel_GetHandCount(side);
    unsigned deck = SzDuel_GetDeckCount(side);
    bool destiny = deck && flags && !(flags & 0x80);
    unsigned count = hand + deck + destiny;
    if (count > 5) count = 5;
    for (unsigned slot = hand; slot < count; ++slot) {
        int card = CARD_NONE;
        if (destiny && slot == count - 1)
            card = destiny_card(side, SzDuel_GetCardConstInfo(leader)->kind & 31, flags);
        if (card == CARD_NONE) card = SzDuel_DrawDeck(side);
        if (card == CARD_NONE) break;
        assert(SzDuel_AddHand(side, card) >= 0);
    }
    return SzDuel_GetHandCount(side) == 5;
}
