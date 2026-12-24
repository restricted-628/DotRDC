/* Native game input. KOS owns Maple devices and the completed sample;
 * retain only what game-tick and VBlank callers share. */
#include "dreamcast/pad.h"
#include "dreamcast/maple_controls.h"

typedef struct {
    s32 repeats[16];
    u16 held, previous, pending;
    u8 axes[4], attach_ticks, analog;
    s8 delay, period;
    dotr_pad_context_t context;
    u16 raw, suppressed;
    u8 start_ticks, claimed, board_triggers;
} MapleGamePad;

static MapleGamePad pads[2];
static int pads_open;

void SzPad_Init(void) {
    __builtin_memset(pads, 0, sizeof(pads));
    for (int i = 0; i < 2; ++i) {
        pads[i].delay = 10;
        pads[i].period = 4;
    }
    pads_open = 1;
}

void SzPad_Term(void) {
    pads_open = 0;
    __builtin_memset(pads, 0, sizeof(pads));
}

void SzPad_SetParam(s32 port, s8 delay, s64 interval) {
    if ((unsigned)port >= 2) return;
    pads[port].delay = delay;
    /* The original repeat divisor is a signed four-bit game setting. */
    int n = (unsigned)interval & 15;
    pads[port].period = n < 8 ? n : 16 - n;
}

static void reset_sample(MapleGamePad *p) {
    p->board_triggers = 0;
    p->raw = p->suppressed = p->start_ticks = p->claimed = 0;
    p->held = p->previous = p->pending = 0;
    __builtin_memset(p->axes, 128, sizeof(p->axes));
    for (int i = 0; i < 16; ++i) p->repeats[i] = -p->delay;
    p->attach_ticks = p->analog = 0;
}

void SzPad_Status(void) {
    for (int i = 0; i < 2; ++i) {
        MapleGamePad *p = &pads[i];
        struct dotr_pad_sample sample;
        if (!pads_open || !dotr_pad_sample(i, &sample)) {
            reset_sample(p);
            continue;
        }
        if (!p->attach_ticks || p->analog != !!sample.analog) {
            reset_sample(p);
            p->analog = !!sample.analog;
            /* Preserve the game's attach cadence, without issuing any
             * controller mode-change or pressure-mode transactions. */
            p->attach_ticks = p->analog ? 1 : 4;
        } else if (p->attach_ticks < 4) {
            ++p->attach_ticks;
        }
    }
}

void dotr_pad_select_context(int port, dotr_pad_context_t context) {
    if((unsigned)port>=2) return;
    MapleGamePad *p = &pads[port];
    if(p->context == context) return;
    /* A chord opening a dialog must not confirm it on the next poll.
     * Never turn a Start held across a screen change into a tap. */
    if(p->raw & DOTR_KEY_START)
        p->suppressed |= p->raw;
    if(p->context == DOTR_PAD_BOARD || context == DOTR_PAD_BOARD)
        p->suppressed |= p->raw & (DOTR_KEY_L|DOTR_KEY_R);
    p->board_triggers = 0;
    p->start_ticks = p->claimed = 0;
    p->context = context;
}

int dotr_pad_gallery_held(int port) {
    return (unsigned)port<2 && pads[port].start_ticks && pads[port].claimed;
}

static u16 board_buttons(MapleGamePad *p, u16 raw, u16 previous) {
    const unsigned pair = DOTR_KEY_L|DOTR_KEY_R;
    const unsigned triggers = raw & pair;
    const unsigned armed = p->board_triggers;
    p->board_triggers = 0;
    /* Only the free field cursor owns these shortcuts. Holding both
     * triggers borrows the stick for distance; neither trigger may
     * subsequently open a menu. Reset restores both camera controls. */
    if(triggers == pair) {
        p->axes[1] = raw == pair ? p->axes[3] : 128;
        p->axes[2] = p->axes[3] = 128;
        if(raw == (pair|DOTR_KEY_X) || raw == (pair|DOTR_KEY_Y)) {
            p->suppressed |= raw;
            const unsigned face = raw & ~pair;
            if(previous & face) return 0;
            return face == DOTR_KEY_X ? 0x600 : 1;
        }
    }
    if(raw & ~pair) {
        /* Surrender opens the normal No/Yes dialog. Don't also end the
         * turn, open a trigger menu or accept the confirmation. */
        p->suppressed |= triggers;
        if(triggers && (raw & DOTR_KEY_START)) {
            p->suppressed |= DOTR_KEY_START;
            return raw==(pair|DOTR_KEY_START) && !(previous&DOTR_KEY_START) ? 0x100 : 0;
        }
        return raw & ~pair;
    }
    if(triggers) {
        p->board_triggers = armed==pair ? pair : triggers;
        return 0;
    }
    return armed==pair ? 0 : armed;
}

static u16 maple_buttons(MapleGamePad *p, u16 raw) {
    const u16 previous = p->raw;
    p->raw = raw;
    p->suppressed &= raw;
    if((p->suppressed & DOTR_KEY_START) ||
       (p->context==DOTR_PAD_BOARD && p->suppressed && (raw & DOTR_KEY_START))) {
        p->suppressed = raw;
        return 0;
    }
    if(p->context == DOTR_PAD_PLAIN)
        return raw & ~p->suppressed;
    if(p->context == DOTR_PAD_BOARD)
        return board_buttons(p,raw & ~p->suppressed,previous);
    if(!(raw & DOTR_KEY_START)) {
        const int tap = p->start_ticks && !p->claimed && !raw;
        p->start_ticks = p->claimed = 0;
        return tap ? DOTR_KEY_START : raw & ~p->suppressed;
    }
    const u16 keys = raw & ~DOTR_KEY_START;
    /* A long hold is help, not a delayed leader change or trade approval.
     * Chords still work from the first sample, without waiting for help. */
    if(p->start_ticks < 12 && ++p->start_ticks == 12)
        p->claimed = 1;
    if(!keys)
        return 0;
    /* Resolve each completed sample before accumulating VBlanks. Do not
     * infer a combination from unrelated presses on different polls. */
    p->claimed = 1;
    p->suppressed |= keys;
    if(!(previous & DOTR_KEY_START) && (previous & keys)) {
        p->suppressed |= DOTR_KEY_START;
        p->start_ticks = 0;
        return 0;
    }
    for(unsigned i=0; i<dotr_gallery_chord_count(p->context); ++i)
        if(keys == dotr_gallery_chords[i].key)
            return dotr_gallery_chords[i].action;
    /* Releasing just one key of an ambiguous chord isn't a new command. */
    p->suppressed |= DOTR_KEY_START;
    p->start_ticks = 0;
    return 0;
}

s32 SzPad_VSync(void) {
    for (int i = 0; i < 2; ++i) {
        MapleGamePad *p = &pads[i];
        struct dotr_pad_sample sample;
        if (pads_open && p->attach_ticks == 4 && dotr_pad_sample(i, &sample)) {
            if (p->analog) __builtin_memcpy(p->axes, sample.axes, sizeof(p->axes));
            p->pending |= maple_buttons(p,sample.buttons);
        }
    }
    return 1;
}

/* Read one complete sample, not the OR of unrelated VBlanks. Main
 * calls this after sampling and before publishing any game buttons. */
int dotr_pad_take_debug(void) {
    MapleGamePad *p = &pads[0];
    if(p->raw != (DOTR_KEY_L | DOTR_KEY_R | DOTR_KEY_UP)) return 0;
    p->raw = p->suppressed = p->held = p->previous = p->pending = 0;
    p->board_triggers = p->start_ticks = p->claimed = 0;
    __builtin_memset(p->axes, 128, sizeof(p->axes));
    return 1;
}

void SzPad_Act(void) {
    for (int i = 0; i < 2; ++i) {
        MapleGamePad *p = &pads[i];
        if (p->attach_ticks != 4) continue;
        u16 stable = p->held & p->previous;
        for (int bit = 0; bit < 16; ++bit) {
            if (stable & (1u << bit)) {
                /* Once nonnegative, only the phase of the repeat matters. */
                if (p->repeats[bit] == __INT_MAX__)
                    p->repeats[bit] = p->period ? p->repeats[bit] % p->period : 0;
                ++p->repeats[bit];
            } else {
                p->repeats[bit] = -p->delay;
            }
        }
        p->previous = p->held;
        p->held = p->pending;
        p->pending = 0;
    }
}

s32 SzPad_Check(s32 port, s32 mode, s32 wanted) {
    if ((unsigned)port >= 2) return 0;
    MapleGamePad *p = &pads[port];
    if (mode == 1) return p->held & wanted;
    u16 result = p->held & ~p->previous;
    if (mode == 2 && p->period) {
        for (int i = 0; i < 16; ++i)
            if ((wanted & (1u << i)) && p->repeats[i] >= 0 && !(p->repeats[i] % p->period))
                result |= 1u << i;
    } else if (mode != 0 && mode != 2) return 0;
    return result & wanted;
}

s32 SzPad_ResetCounter(s32 port, s32 mask) {
    if ((unsigned)port < 2) {
        MapleGamePad *p = &pads[port];
        for (int i = 0; i < 16; ++i)
            if (mask & (1u << i)) p->repeats[i] = -p->delay;
    }
    return 0;
}

s32 SzPad_IsAnalog(s32 port) {
    return (unsigned)port < 2 && pads[port].analog && pads[port].attach_ticks >= 3;
}

s32 SzPad_IsPress(s32 port) { (void)port; return 0; }
u8 SzPad_GetPressInfo(s32 port, s32 index) { (void)port; (void)index; return 0; }

u8 SzPad_GetAnalogInfo(s32 port, s32 index) {
    return (unsigned)port < 2 && (unsigned)index < 4 ? pads[port].axes[index] : 128;
}

void SzPad_SetAnalogInfo(s32 port, s32 index, s8 value) {
    if ((unsigned)port < 2 && (unsigned)index < 4) pads[port].axes[index] = (u8)value;
}
