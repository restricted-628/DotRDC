/* Native game input. KOS owns Maple devices and the completed sample;
 * retain only what game-tick and VBlank callers share. */
#include "dreamcast/pad.h"

typedef struct {
    s32 repeats[16];
    u16 held, previous, pending;
    u8 axes[4], attach_ticks, analog;
    s8 delay, period;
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

s32 SzPad_VSync(void) {
    for (int i = 0; i < 2; ++i) {
        MapleGamePad *p = &pads[i];
        struct dotr_pad_sample sample;
        if (pads_open && p->attach_ticks == 4 && dotr_pad_sample(i, &sample)) {
            if (p->analog) __builtin_memcpy(p->axes, sample.axes, sizeof(p->axes));
            p->pending |= sample.buttons;
        }
    }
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
