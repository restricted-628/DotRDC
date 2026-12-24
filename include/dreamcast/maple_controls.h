#ifndef DOTR_MAPLE_CONTROLS_H
#define DOTR_MAPLE_CONTROLS_H

/* KOS translates hardware bits once in kos_pad. These are the resulting
 * game masks, not CONT_* values. The prompt writer reads this same table. */
enum {
    DOTR_KEY_L=4, DOTR_KEY_R=8, DOTR_KEY_Y=16, DOTR_KEY_B=32,
    DOTR_KEY_A=64, DOTR_KEY_X=128, DOTR_KEY_START=0x800,
    DOTR_KEY_UP=0x1000, DOTR_KEY_RIGHT=0x2000, DOTR_KEY_DOWN=0x4000, DOTR_KEY_LEFT=0x8000
};
typedef enum {
    DOTR_PAD_PLAIN, DOTR_PAD_LIBRARY, DOTR_PAD_TRUNK, DOTR_PAD_DECK, DOTR_PAD_TRADE,
    DOTR_PAD_BOARD
} dotr_pad_context_t;

/* Only the field cursor has the release-L, release-R and surrender guide.
 * CPU and lesson identities produce their own game commands. */
static inline dotr_pad_context_t dotr_board_context(unsigned port, int controller, int step) {
    return port<2 && controller==100+(int)port && step==0x18 ? DOTR_PAD_BOARD : DOTR_PAD_PLAIN;
}

/* Selected card: toggle each axis once from the actual stance, leaving the
 * original legality, flip lock and animation decisions to the game. */
static inline unsigned dotr_maple_card_keys(unsigned keys, int controller, int defense, int face) {
    if(controller!=100 && controller!=101) return keys;
    unsigned result = keys & ~(DOTR_KEY_L | DOTR_KEY_R);
    if(keys & DOTR_KEY_L) result |= defense ? 4 : 8;
    if(keys & DOTR_KEY_R) result |= face ? 1 : 2;
    return result;
}

static inline dotr_pad_context_t dotr_gallery_context(int mode, unsigned port, int state) {
    if(mode==8 && state==1 && port<2)
        return DOTR_PAD_TRADE;
    if(mode!=6 || port!=0)
        return DOTR_PAD_PLAIN;
    switch(state) {
        case 0: return DOTR_PAD_LIBRARY;
        case 2: case 3: return DOTR_PAD_TRUNK;
        case 4: case 5: return DOTR_PAD_DECK;
        default: return DOTR_PAD_PLAIN;
    }
}

typedef struct {
    unsigned short key, action;
} dotr_gallery_chord_t;

enum { DOTR_SORT_PREV, DOTR_SORT_NEXT, DOTR_SECOND_PREV, DOTR_SECOND_NEXT,
       DOTR_EXTRA_LEFT, DOTR_EXTRA_RIGHT, DOTR_GALLERY_CHORDS };

/* Hold Start first. Keep the alternate sort bit paired with its direction
 * so the original repeat logic and the displayed sort key agree. */
static const dotr_gallery_chord_t dotr_gallery_chords[DOTR_GALLERY_CHORDS] = {
    [DOTR_SORT_PREV]   = {DOTR_KEY_L,    1},
    [DOTR_SORT_NEXT]   = {DOTR_KEY_R,    2},
    [DOTR_SECOND_PREV] = {DOTR_KEY_UP,   0x101},
    [DOTR_SECOND_NEXT] = {DOTR_KEY_DOWN, 0x102},
    [DOTR_EXTRA_LEFT]  = {DOTR_KEY_X,    0x200},
    [DOTR_EXTRA_RIGHT] = {DOTR_KEY_Y,    0x400},
};

static inline unsigned dotr_gallery_chord_count(dotr_pad_context_t context) {
    switch(context) {
        case DOTR_PAD_LIBRARY: return DOTR_SECOND_PREV;
        case DOTR_PAD_DECK: return DOTR_EXTRA_LEFT;
        case DOTR_PAD_TRUNK: case DOTR_PAD_TRADE: return DOTR_GALLERY_CHORDS;
        default: return 0;
    }
}

void dotr_pad_select_context(int port, dotr_pad_context_t context);
int dotr_pad_gallery_held(int port);

#endif
