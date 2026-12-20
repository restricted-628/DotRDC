#ifndef DOTR_PRACTICE_PLACEMENT_H
#define DOTR_PRACTICE_PLACEMENT_H
#include "practice_placement_assets.h"
typedef struct {float x,y,z,scale;} practice_placement_t;
/* Board-only deform ratio32. Keep the authored centre, not the rest mesh's
 * lowest vertex or AABB midpoint. Native terrain surface is source y0 +5. */
static inline practice_placement_t practice_model_placement(unsigned model,unsigned side,unsigned x,unsigned z) {
 const practice_placement_asset_t *a=&practice_placements[model];
 float facing=side?1:-1,s=a->scale;
 return (practice_placement_t){((int)x-3)*50.0f-a->origin[0]*s*facing,
  55.0f+a->origin[1]*(1-s),((int)z-3)*50.0f-a->origin[2]*s*facing,s};
}
#endif
