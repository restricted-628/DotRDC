/* LkAssignUVST3 may respawn or delay this point. Geometry starts only after
 * its clock. Size, aspect and angular spread are common to the whole call. */
if(!shape_ready) {
    const int fixed=e->flags & 1;
    dotr_billboard_shape(&shape, fixed ? e->w : e->fw, fixed ? e->h : e->fh,
                         e->size,e->angle,
                         (e->flags & (1u<<30)) ? DOTR_BB_RADIAL : DOTR_BB_AXIS,
                         fixed ? DOTR_BB_FIT : DOTR_BB_EMITTER_ST);
    shape_ready=1;
}
#ifdef DOTR_C_MESH_H
dotr_mesh_face(&pkt,cam->view,shape.x,shape.y,e->pts[i].x,e->pts[i].y,e->pts[i].z,
               (unsigned)e->texture,e->flags,&e->u);
#else
dotr_billboard_corner_t projected[4];
const unsigned accepted=dotr_billboard_project(&shape,e->pts[i].x,e->pts[i].y,e->pts[i].z,
                                               cam->view,projected);
e->flags|=accepted<<20;
#include "dreamcast/effect_billboard_packet.inc"
#endif
