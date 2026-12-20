#ifndef DOTR_CARD_CONTROL_H
#define DOTR_CARD_CONTROL_H
#include "abbreviated_card.h"
#include "dotrdc_math.h"
/* SzDuel_Act uses a 0..30 counter, then quantizes it to 0..128 before
 * SzDuel_DoCardControl0 blends the endpoints. Selection adds two per tick;
 * deployment adds one. Preserve the source's integer-angle truncation
 * and 16-bit wrapping. */
static inline abbreviated_card_pose_t card_control_pose(
        const abbreviated_card_pose_t *from,const abbreviated_card_pose_t *to,
        unsigned progress) {
    assert(progress<=30);
    float blend=(float)((progress*128)/30)/128.0f,inverse=1.0f-blend;
    abbreviated_card_pose_t p;
    for(unsigned i=0;i<3;++i) {
        p.position[i]=shz_fmaf(to->position[i],blend,from->position[i]*inverse);
        p.rotation[i]=(uint16_t)(int32_t)(shz_fmaf(to->rotation[i],blend,from->rotation[i]*inverse));
        p.look[i]=(uint16_t)(int32_t)(shz_fmaf(to->look[i],blend,from->look[i]*inverse));
    }
    for(unsigned i=0;i<2;++i)p.scale[i]=shz_fmaf(to->scale[i],blend,from->scale[i]*inverse);
    return p;
}
#endif
