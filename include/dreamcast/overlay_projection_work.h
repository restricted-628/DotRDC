#ifndef DOTR_OVERLAY_PROJECTION_WORK_H
#define DOTR_OVERLAY_PROJECTION_WORK_H

/* One 64-bit tag word with sixteen 4-bit slots: neither Auto projector
 * can transform more than sixteen XYZW vectors per call. Game-thread only;
 * projection and packet filling are synchronous, with no outstanding loan. */
typedef float dotr_overlay_projection_work_t[16][4];
extern dotr_overlay_projection_work_t dotr_overlay_projection_work;

#endif
