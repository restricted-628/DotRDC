#pragma once
#include "resident.h"

enum { DOTR_PAD_COUNT = 2 };

typedef struct {
    unsigned buttons;
    int8_t stick_x, stick_y;
    bool connected;
} dotr_pad_sample_t;

void dotr_frame_with_pads(const dotr_pad_sample_t samples[DOTR_PAD_COUNT]);
void dotr_pad_reset(void);
void dotr_pad_submit(const dotr_pad_sample_t samples[DOTR_PAD_COUNT]);
void SzPad_SetParam(s32 pad, s8 interval, s64 analog);
s32 SzPad_ResetCounter(s32 pad, s32 mask);
s32 SzPad_IsAnalog(s32 pad);
s32 SzPad_IsPress(s32 pad);
u8 SzPad_GetAnalogInfo(s32 pad, s32 index);
void SzPad_SetAnalogInfo(s32 pad, s32 index, s8 value);
u8 SzPad_GetPressInfo(s32 pad, s32 index);
