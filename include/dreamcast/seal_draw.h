/* Native C518/C533 draw call. All seal quads are additive, affine, and
 * prepend at the same order key. The active member owns the texture set. */
#ifndef DOTR_SEAL_DRAW_H
#define DOTR_SEAL_DRAW_H
#include <stdint.h>
enum { DOTR_SEAL_BOARD, DOTR_SEAL_OUTLINE, DOTR_SEAL_BACK, DOTR_SEAL_RING,
       DOTR_SEAL_STAR, DOTR_SEAL_GLYPH };
typedef struct { uint16_t x,y; } dotr_seal_point_t;
void dotr_practice_seal_quad(unsigned material,unsigned cell,unsigned alpha,
                             const dotr_seal_point_t xy[4]);
#endif
