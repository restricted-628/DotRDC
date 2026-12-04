#ifndef DOTR_MODEL_METHOD_H
#define DOTR_MODEL_METHOD_H

#include "dreamcast/model_volume.h"

typedef enum {
    DOTR_MODEL_NO_METHOD = 0,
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

typedef enum {
    DOTR_MODEL_VIEW_SPACE,
    DOTR_MODEL_PROJECT_ROOT,
    DOTR_MODEL_PROJECT_JOINTS,
} dotr_model_projection_t;

typedef struct {
    dotr_model_method_t method;
    dotr_model_projection_t projection;
} dotr_model_draw_plan_t;

/* Use the static route returned by dotr_model_volume_route, or NORMAL
 * for animated models. For NORMAL, volume_flags come from the final
 * posed bounds. point is the enabled, cached and in-range light test.
 * NO_METHOD means this draw has no admitted vertices. VIEW_SPACE retains
 * view-space joints. The static fast path preprojects the hierarchy root. */
dotr_model_draw_plan_t dotr_model_plan_draw(dotr_model_route_t route, int volume_flags,
                                           int height_fog, int point);

#endif
