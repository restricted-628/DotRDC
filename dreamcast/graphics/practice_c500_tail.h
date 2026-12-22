#ifndef DOTR_PRACTICE_C500_TAIL_H
#define DOTR_PRACTICE_C500_TAIL_H

#include "dreamcast/c500_tail.h"
#include "retained_field.h"

enum { DOTR_C500_TAIL_FACES = 28 };

typedef struct {
    dotr_c500_tail_face_t faces[DOTR_C500_TAIL_FACES];
    unsigned count;
    int error;
} dotr_practice_c500_tail_t;

/* Records authored insertion order. Consume the keys together with the
 * strip so the resident batch can replay the member's shared OT. */
int dotr_practice_c500_tail_open(dotr_practice_c500_tail_t *out);
int dotr_practice_c500_tail_close(dotr_practice_c500_tail_t *out, int invocation);
void dotr_practice_c500_tail_bind(pvr_poly_hdr_t *out);
void dotr_practice_c500_tail_vertices(pvr_vertex_t out[4], const dotr_c500_tail_face_t *face,
                                       float origin_x, float origin_y);

#endif
