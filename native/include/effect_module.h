#ifndef DOTR_EFFECT_MODULE_H
#define DOTR_EFFECT_MODULE_H
#include "campaign_scene.h"
#define EFFECT_COOKIE 0x44436f40u
#define EFFECT_ABI 3u
enum {EFFECT_ID, EFFECT_INIT, EFFECT_TICK, EFFECT_QUAD, EFFECT_ACTIVE,
      EFFECT_FLASH, EFFECT_LIGHT, EFFECT_VISITS};
typedef struct {
    unsigned cookie, abi, operation, argument;
    void (*event)(const char *, int);
    /* Output points to resident stack storage, used only during this call. */
    void *quad;
    float light;
} effect_context_t;
#endif
