/* SH-4 DCo@ entry. The two effect implementations have no ELF imports. */
#include "effect_module.h"
#ifndef MEMBER_ID
#error MEMBER_ID must be 400 or 401
#endif
static volatile unsigned identity=MEMBER_ID;
static unsigned visits;
static effect_context_t *services;
void module_event(const char *name,int value) {services->event(name,value);}
int overlay_entry(void *opaque) {
    effect_context_t *c=opaque;
    if(!c || c->cookie!=EFFECT_COOKIE || c->abi!=EFFECT_ABI)return -100;
    services=c;
    switch(c->operation) {
    case EFFECT_ID:return identity;
    case EFFECT_VISITS:return visits;
    case EFFECT_INIT:
        ++visits;
#if MEMBER_ID == 400
        c400_init(c->argument);
#else
        c401_init(c->argument);
#endif
        return 0;
    case EFFECT_TICK:
#if MEMBER_ID == 400
        c400_tick(c->argument!=0);
#else
        c401_tick();
#endif
        return 0;
    case EFFECT_QUAD:
        if(!c->quad)return 0;
#if MEMBER_ID == 400
        return c400_quad(c->argument,c->quad);
    case EFFECT_ACTIVE:return c400_active();
#else
        return c401_quad(c->argument,c->quad);
    case EFFECT_ACTIVE:return c401_active();
    case EFFECT_FLASH:return c401_flash_alpha();
    case EFFECT_LIGHT:c->light=c401_light_intensity();return 0;
#endif
    default:return -101;
    }
}
