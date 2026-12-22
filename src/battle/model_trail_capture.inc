/* Native scene-thread alternative to swapping saved state into a live model
 * and invoking the old packet writer. Slot zero remains entirely untouched. */
#include "dreamcast/model_trails.h"

_Static_assert(sizeof(dotr_trail_transform_t)==sizeof(((Slot_001EDFD0 *)0)->pad00),
               "saved transform extent");
_Static_assert(sizeof(((dotr_model_trail_t *)0)->motion)==sizeof(((Slot_001EDFD0 *)0)->pos),
               "saved animation lanes");

int dotr_szmodel_take_trails(int boundary,dotr_model_trail_pass_t *pass,
                            dotr_model_trail_t *out,size_t capacity) {
    if(!pass || boundary < -1 || boundary >= 84 || (!out && capacity)) return -EINVAL;
    if(pass->captured) {
        return pass->boundary==boundary && pass->poses==out && pass->count<=capacity ? 0 : -ESTALE;
    }

    /* Determine capacity before retiring invisible trails or aging visible
     * ones. Visibility is tested before the alternate flag, as on retail. */
    unsigned drawn=0, hidden=0, count=0;
    for(unsigned i=31;i;i--) {
        const Slot_001EDFD0 *s=&motionBlurs[i];
        int index=s->index;
        if(index<0 || (boundary>=0 && boundary!=index)) continue;
        if(!SzModel_IsModelDisp(index)) hidden|=1u<<i;
        else if(modelSlots[index] && (!!s->alternate)==(boundary<0)) {
            drawn|=1u<<i; ++count;
        }
    }
    if(count>capacity) return -ENOSPC;
    unsigned n=0;
    for(unsigned i=31;i;i--) {
        Slot_001EDFD0 *s=&motionBlurs[i];
        if(hidden&(1u<<i)) { s->index=-1; continue; }
        if(!(drawn&(1u<<i))) continue;
        dotr_model_trail_t *p=out+n++;
        __builtin_memcpy(&p->transform,s->pad00,sizeof(p->transform));
        __builtin_memcpy(p->motion,s->pos,sizeof(p->motion));
        __builtin_memcpy(p->clip,s->level,sizeof(p->clip));
        /* The packet reads the first three stored bytes in reverse order. */
        p->rgba[0]=model_blur_component(s->color.b,s->target.b,s->duration,s->timer);
        p->rgba[1]=model_blur_component(s->color.g,s->target.g,s->duration,s->timer);
        p->rgba[2]=model_blur_component(s->color.r,s->target.r,s->duration,s->timer);
        p->rgba[3]=model_blur_component(s->color.a,s->target.a,s->duration,s->timer);
        p->blend=s->style; p->model=s->index;
        if(++s->timer>=s->duration) s->index=-1;
    }
    *pass=(dotr_model_trail_pass_t){.poses=out,.count=n,.boundary=boundary,.captured=true};
    return 0;
}
