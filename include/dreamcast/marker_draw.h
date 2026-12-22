#ifndef DOTR_MARKER_DRAW_H
#define DOTR_MARKER_DRAW_H

typedef struct { float x, y, z, w; } dotr_marker_point_t;

/* One synchronous draw of the member's two authored triangles. Neither
 * pointer is borrowed after return (including across an overlay swap). */
void dotr_practice_marker_triangles(const dotr_marker_point_t points[6], const float view[16]);
void dotr_practice_marker_model(const void *points, const float view[16], unsigned alpha);
#endif
