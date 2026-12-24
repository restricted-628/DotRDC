#include <arch/irq.h>
#include <dc/maple.h>
#include <dc/maple/controller.h>
#include "dreamcast/pad.h"
#include "dreamcast/maple_controls.h"

int dotr_pad_sample(int port, struct dotr_pad_sample *out) {
    if((unsigned)port >= 2 || !out) return 0;
    cont_snapshot_t s;
    uint32_t caps;
    /* Hot unplug may retire dev/status. Copy descriptor and completed
     * sample under the same exclusion, then translate outside it. */
    irq_mask_t irq=irq_disable();
    maple_device_t *dev=maple_enum_dev(port,0);
    int valid=dev && maple_dev_function_data(dev,MAPLE_FUNC_CONTROLLER,&caps)
                  && cont_get_snapshot(dev,&s)==0;
    irq_restore(irq);
    if(!valid) return 0;
    const unsigned b=s.state.buttons;
    struct dotr_pad_sample p={0,{128,128,128,128},0};
    if(b&CONT_A) p.buttons|=DOTR_KEY_A;
    if(b&CONT_B) p.buttons|=DOTR_KEY_B;
    if(b&CONT_X) p.buttons|=DOTR_KEY_X;
    if(b&CONT_Y) p.buttons|=DOTR_KEY_Y;
    if(b&CONT_START) p.buttons|=DOTR_KEY_START;
    if(b&CONT_DPAD_UP) p.buttons|=DOTR_KEY_UP;
    if(b&CONT_DPAD_RIGHT) p.buttons|=DOTR_KEY_RIGHT;
    if(b&CONT_DPAD_DOWN) p.buttons|=DOTR_KEY_DOWN;
    if(b&CONT_DPAD_LEFT) p.buttons|=DOTR_KEY_LEFT;
    if(b&CONT_LTRIG_DIGITAL) p.buttons|=DOTR_KEY_L;
    if(b&CONT_RTRIG_DIGITAL) p.buttons|=DOTR_KEY_R;
    if((caps&CONT_CAPABILITY_Z) && (b&CONT_Z)) p.buttons|=1;
    if((caps&CONT_CAPABILITY_C) && (b&CONT_C)) p.buttons|=2;
    if((caps&CONT_CAPABILITY_D) && (b&CONT_D)) p.buttons|=0x100;
    if(caps&CONT_CAPABILITY_ANALOG2_X) p.axes[0]=128+s.state.joy2x;
    if(caps&CONT_CAPABILITY_ANALOG2_Y) p.axes[1]=128+s.state.joy2y;
    if(caps&CONT_CAPABILITY_ANALOG_X) p.axes[2]=128+s.state.joyx;
    if(caps&CONT_CAPABILITY_ANALOG_Y) p.axes[3]=128+s.state.joyy;
    p.analog=!!(caps&(CONT_CAPABILITY_ANALOG_X|CONT_CAPABILITY_ANALOG_Y|
                      CONT_CAPABILITY_ANALOG2_X|CONT_CAPABILITY_ANALOG2_Y));
    *out=p;
    return 1;
}
