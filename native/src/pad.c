/* DotR input contract backed by Maple samples. Main_LoopProc owns the
 * Status/Act boundary so all mode and scripted callers see the same snapshot. */
#include "dotr_pad.h"
#include <string.h>

typedef struct {
    unsigned held, previous, pressed, repeated, repeat_mask;
    uint8_t axes[4], repeat_in[16], delay, period;
    bool connected, analog_enabled;
} pad_state_t;

static pad_state_t pads[DOTR_PAD_COUNT];
static dotr_pad_sample_t submitted[DOTR_PAD_COUNT];

static pad_state_t *get_pad(s32 pad) {
    return (unsigned)pad < DOTR_PAD_COUNT ? &pads[pad] : NULL;
}

void dotr_pad_reset(void) {
    memset(submitted, 0, sizeof(submitted));
    memset(pads, 0, sizeof(pads));
    for (unsigned port = 0; port < DOTR_PAD_COUNT; ++port) {
        pad_state_t *pad = &pads[port];
        /* Keep DotRDC's shipping vertical menu repeat cadence. */
        pad->repeat_mask = DOTR_UP | DOTR_DOWN;
        pad->delay = 24;
        pad->period = 6;
        pad->analog_enabled = true;
        memset(pad->axes, 128, sizeof(pad->axes));
    }
}

void dotr_pad_submit(const dotr_pad_sample_t samples[DOTR_PAD_COUNT]) {
    memcpy(submitted, samples, sizeof(submitted));
}

void SzPad_Status(void) {
    for (unsigned port = 0; port < DOTR_PAD_COUNT; ++port) {
        pad_state_t *pad = &pads[port];
        dotr_pad_sample_t sample = submitted[port];
        pad->connected = sample.connected;
        pad->held = sample.connected ? sample.buttons : 0;
        pad->pressed = pad->held & ~pad->previous;
        pad->repeated = pad->pressed;
        memset(pad->axes, 128, sizeof(pad->axes));
        if (sample.connected && pad->analog_enabled) {
            /* Slot 2/3 is DotR's movement stick. Maple has one stick. */
            pad->axes[2] = (uint8_t)(128 + sample.stick_x);
            pad->axes[3] = (uint8_t)(128 + sample.stick_y);
        }
        for (unsigned bit = 0; bit < 16; ++bit) {
            unsigned mask = 1u << bit;
            if (!(pad->held & pad->repeat_mask & mask) || !pad->period)
                continue;
            if (pad->pressed & mask) {
                pad->repeat_in[bit] = pad->delay;
            } else {
                if (pad->repeat_in[bit]) --pad->repeat_in[bit];
                if (pad->repeat_in[bit] == 0) {
                    pad->repeated |= mask;
                    pad->repeat_in[bit] = pad->period;
                }
            }
        }
    }
}

void SzPad_Act(void) {
    for (unsigned port = 0; port < DOTR_PAD_COUNT; ++port)
        pads[port].previous = pads[port].held;
}

s32 SzPad_Check(s32 port, s32 mode, s32 mask) {
    pad_state_t *pad = get_pad(port);
    if (!pad) return 0;
    switch (mode) {
        case 0: return (s32)(pad->pressed & (unsigned)mask);
        case 1: return (s32)(pad->held & (unsigned)mask);
        case 2: return (s32)(pad->repeated & (unsigned)mask);
        default: return 0;
    }
}

void SzPad_SetParam(s32 port, s8 interval, s64 analog) {
    pad_state_t *pad = get_pad(port);
    if (!pad) return;
    pad->analog_enabled = analog != 0;
    pad->period = interval > 0 ? (uint8_t)interval : 0;
    pad->delay = pad->period;
    pad->repeat_mask = 0xffff;
    memset(pad->repeat_in, pad->delay, sizeof(pad->repeat_in));
    if (!pad->analog_enabled) memset(pad->axes, 128, sizeof(pad->axes));
}

s32 SzPad_ResetCounter(s32 port, s32 mask) {
    pad_state_t *pad = get_pad(port);
    if (!pad) return 0;
    for (unsigned bit = 0; bit < 16; ++bit) {
        if ((unsigned)mask & (1u << bit)) pad->repeat_in[bit] = pad->delay;
    }
    pad->repeated &= ~(unsigned)mask;
    pad->repeated |= pad->pressed & (unsigned)mask;
    return 0;
}

s32 SzPad_IsAnalog(s32 port) {
    pad_state_t *pad = get_pad(port);
    return pad && pad->connected && pad->analog_enabled;
}

u8 SzPad_GetAnalogInfo(s32 port, s32 index) {
    pad_state_t *pad = get_pad(port);
    return pad && (unsigned)index < sizeof(pad->axes) ? pad->axes[index] : 128;
}

void SzPad_SetAnalogInfo(s32 port, s32 index, s8 value) {
    pad_state_t *pad = get_pad(port);
    if (pad && (unsigned)index < sizeof(pad->axes)) pad->axes[index] = (u8)value;
}

/* Maple's digital face buttons have no DualShock pressure array. */
s32 SzPad_IsPress(s32 port) { (void)port; return 0; }
u8 SzPad_GetPressInfo(s32 port, s32 index) { (void)port; (void)index; return 0; }
