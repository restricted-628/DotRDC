#ifndef DOTR_MODEL_METHOD_H
#define DOTR_MODEL_METHOD_H

typedef enum {
    DOTR_MODEL_DIRECT = 0x30,
    DOTR_MODEL_DIRECT_HEIGHT = 0xe8,
    DOTR_MODEL_DIRECT_CLIPPED = 0x1a4,
    DOTR_MODEL_DIRECT_CLIPPED_HEIGHT = 0x274,
    DOTR_MODEL_POINT = 0x580,
    DOTR_MODEL_POINT_CLIPPED = 0x6d4,
} dotr_model_method_t;

/* The point argument is the existing range gate AND the active light.
 * Pass the final clipping flags after the model pose has supplied bounds. */
dotr_model_method_t dotr_model_select_method(int clipped, int height_fog, int point);

#endif
