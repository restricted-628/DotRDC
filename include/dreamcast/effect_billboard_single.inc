dotr_billboard_shape_t shape;
const int fixed = (s->flags & 33) != 0;
dotr_billboard_shape(&shape, fixed ? s->w : s->fw, fixed ? s->h : s->fh,
                     p->scale*s->size,s->angle,
                     (u32)s->flags>>31 ? DOTR_BB_RECTANGLE : DOTR_BB_AXIS,
                     (s->flags & 32) ? DOTR_BB_SCALE_Y : DOTR_BB_FIT);
#ifdef DOTR_C_MESH_H
dotr_mesh_face(&pkt,cam->view,shape.x,shape.y,p->x,p->y,p->z,
               (unsigned)p->texture,s->flags,&s->u);
#else
dotr_billboard_corner_t projected[4];
const unsigned accepted=dotr_billboard_project(&shape,p->x,p->y,p->z,cam->view,projected);
p->flags|=accepted<<20;
#include "dreamcast/effect_billboard_packet.inc"
#endif
