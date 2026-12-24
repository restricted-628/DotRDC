#ifndef DOTR_DREAMCAST_PAD_H
#define DOTR_DREAMCAST_PAD_H

/* One coherent poll of the main device on port A or B. No retained
 * device pointers. Button bits are in the game's SzPad_Check ordering;
 * axes are unsigned right X/Y followed by left X/Y. */
struct dotr_pad_sample {
    unsigned short buttons;
    unsigned char axes[4], analog;
};
int dotr_pad_take_debug(void);
int dotr_pad_sample(int port, struct dotr_pad_sample *out);
#endif
