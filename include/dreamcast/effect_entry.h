/* Native callable entries for *named module images*. Card-number
 * translation, resource readiness and work-memory ownership belong to the
 * resident manager; lookup alone does not start or load an effect. */
#ifndef DOTR_DREAMCAST_EFFECT_ENTRY_H
#define DOTR_DREAMCAST_EFFECT_ENTRY_H
#include "common.h"
typedef s32 (*DotrEffectEntry)(void *work, s32 mode);
DotrEffectEntry dotr_find_named_effect(s32 group, s32 card);
int dotr_effect_valid_selector(s32 group, s32 card);
/* Image is a readable module header from the model or the resident file
 * cache. Inspect identity only; no address in the image is executed. */
DotrEffectEntry dotr_effect_for_image(s32 group,s32 card,const void *image,int model);
#endif
