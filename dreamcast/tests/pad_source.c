/* Controlled Maple device replies for a second build of the production
 * adapter, never linked to the game. Actual driver is used outside playback. */
#include <dc/maple.h>
#include <dc/maple/controller.h>
#include "dreamcast/pad.h"
static maple_device_t dev[2];
static cont_snapshot_t snap[2];
static unsigned present,script;
extern int pad_fixture_sample(int,struct dotr_pad_sample *);
extern int __real_dotr_pad_sample(int,struct dotr_pad_sample *);
maple_device_t *pad_fixture_enum(int port,int unit) {
    return (unsigned)port<2 && unit==0 && (present&(1u<<port)) ? dev+port : NULL;
}
int pad_fixture_snapshot(const maple_device_t *d,cont_snapshot_t *s) {
    *s=snap[d-dev]; return s->sequence ? 0 : -1;
}
int __wrap_dotr_pad_sample(int p,struct dotr_pad_sample *s) {
    return script ? pad_fixture_sample(p,s) : __real_dotr_pad_sample(p,s);
}
void pad_fixture_set(unsigned stage) {
    script=1; present=stage==3 ? 2 : 3;
    dev[0].info.functions=dev[1].info.functions=MAPLE_FUNC_CONTROLLER;
    dev[0].info.function_data[0]=stage==6 ? CONT_CAPABILITY_A : CONT_TYPE_STANDARD_CONTROLLER;
    dev[1].info.function_data[0]=CONT_CAPABILITY_B;
    snap[0].sequence=snap[1].sequence=stage==5 ? 0 : 1;
    snap[0].state.buttons=stage==1 ? CONT_A|CONT_LTRIG_DIGITAL|CONT_DPAD_UP :
                          stage==2 ? CONT_START : 0;
    snap[0].state.joyx=-128; snap[0].state.joyy=127;
    snap[0].state.joy2x=-128; /* unreported axis: must stay centered */
    snap[1].state.buttons=CONT_B;
    if(!stage) script=0;
}
