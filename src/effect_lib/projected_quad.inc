/* The packet register list determines the vertex count. Argument three is
 * the transform; NULL selects the current world-to-screen matrix. */
#ifdef DOTR_DREAMCAST
#include "dreamcast/overlay_projection_work.h"
static s32 dotr_project_quad(void *corners, void *packet, void *matrix, void *ot) {
    f32 average;
    if (Ex3d_RotTransPersAuto(corners, dotr_overlay_projection_work, matrix, packet, &average))
        ExSortPrim(packet, (s32)ot, func_001A23B0(average));
    return 0;
}
s32 PAINT_PIRM_G4(void *corners, void *packet, void *matrix, void *ot) {
    return dotr_project_quad(corners, packet, matrix, ot);
}
s32 PAINT_PIRM_GT4(void *corners, void *packet, void *matrix, void *ot) {
    return dotr_project_quad(corners, packet, matrix, ot);
}
s32 PAINT_PIRM_LG2(void *points, void *packet, void *matrix, void *ot) {
    f32 average;
    if (Ex3d_RotTransPersAuto(points, dotr_overlay_projection_work, matrix, packet, &average)) {
        /* XYZF lane: force 24-bit Z, leaving screen XY and fog untouched. */
        u8 *p = packet;
        p[0x1c] = p[0x1d] = p[0x1e] = 0xff;
        p[0x2c] = p[0x2d] = p[0x2e] = 0xff;
        ExSortPrim(packet, (s32)ot, 0);
    }
    return 0;
}
#else
/* Projects a flat quad's `count` corners and sorts it into the draw list at its depth. */
s32 PAINT_PIRM_G4(s32 corners, s32 prim, s32 count, s32 ot) {
    f32 result[4];

    if (Ex3d_RotTransPersAuto(corners, 0x70000000, count, prim, result) != 0) {
        ExSortPrim((void *)prim, ot, func_001A23B0(result[0]));
    }
    return 0;
}

/* Projects a textured quad's `count` corners and sorts it into the draw list at its depth. */
s32 PAINT_PIRM_GT4(s32 corners, s32 prim, s32 count, s32 ot) {
    f32 depth[4];

    if (Ex3d_RotTransPersAuto(corners, 0x70000000, count, prim, depth) != 0) {
        ExSortPrim((void *)prim, ot, func_001A23B0(depth[0]));
    }
    return 0;
}
#endif
