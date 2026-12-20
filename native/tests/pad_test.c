#include "dotr_pad.h"
#include <assert.h>
#include <stdio.h>

static void sample_frame(const dotr_pad_sample_t samples[DOTR_PAD_COUNT]) {
    dotr_pad_submit(samples);
    SzPad_Status();
    SzPad_Act();
}

int main(void) {
    dotr_pad_reset();
    dotr_pad_sample_t samples[DOTR_PAD_COUNT] = {
        {.buttons = DOTR_UP | DOTR_GRAVE, .stick_x = -128, .stick_y = 127, .connected = true},
        {.buttons = DOTR_CONFIRM, .stick_x = 47, .stick_y = -48, .connected = true},
    };
    sample_frame(samples);
    assert(SzPad_Check(0, 0, -1) == (DOTR_UP | DOTR_GRAVE));
    assert(SzPad_Check(1, 0, -1) == DOTR_CONFIRM);
    assert(SzPad_GetAnalogInfo(0, 2) == 0 && SzPad_GetAnalogInfo(0, 3) == 255);
    assert(SzPad_GetAnalogInfo(1, 2) == 175 && SzPad_GetAnalogInfo(1, 3) == 80);
    assert(SzPad_GetAnalogInfo(0, 0) == 128 && SzPad_GetAnalogInfo(1, 1) == 128);
    assert(SzPad_IsAnalog(1) && !SzPad_IsPress(1));
    SzPad_SetAnalogInfo(1, 0, 72);
    assert(SzPad_GetAnalogInfo(1, 0) == 72 && SzPad_GetAnalogInfo(0, 0) == 128);
    for (int tick = 1; tick <= 30; ++tick) {
        sample_frame(samples);
        assert(SzPad_Check(0, 0, -1) == 0);
        assert(SzPad_Check(0, 2, -1) == (tick == 24 || tick == 30 ? DOTR_UP : 0));
        assert(SzPad_Check(1, 2, -1) == 0);
    }
    samples[0].connected = false;
    sample_frame(samples);
    assert(!SzPad_IsAnalog(0) && SzPad_GetAnalogInfo(0, 3) == 128);
    assert(SzPad_Check(0, 1, -1) == 0 && SzPad_Check(1, 1, -1) == DOTR_CONFIRM);
    samples[0].connected = true;
    sample_frame(samples);
    assert(SzPad_Check(0, 0, -1) == (DOTR_UP | DOTR_GRAVE));
    SzPad_SetParam(1, 2, 0);
    assert(!SzPad_IsAnalog(1) && SzPad_GetAnalogInfo(1, 3) == 128);
    sample_frame(samples);
    assert(SzPad_Check(1, 2, -1) == 0);
    sample_frame(samples);
    assert(SzPad_Check(1, 2, -1) == DOTR_CONFIRM);
    SzPad_ResetCounter(1, DOTR_CONFIRM);
    assert(SzPad_Check(1, 2, -1) == 0);
    assert(SzPad_Check(-1, 1, -1) == 0 && SzPad_Check(2, 2, -1) == 0);
    assert(SzPad_Check(1, 3, -1) == 0 && SzPad_GetAnalogInfo(0, 4) == 128);
    puts("DOTR MAPLE INPUT PASS independent_ports=2 disconnect_reconnect=1 axes=1 repeat=1 synthetic_actions=1");
}
