#ifndef DOTR_PRACTICE_C500_STRIP_H
#define DOTR_PRACTICE_C500_STRIP_H

#include "dreamcast/c500_strip.h"
#include "retained_field.h"

typedef struct {
    pvr_poly_hdr_t cells[2];
} dotr_practice_c500_strip_materials_t;

typedef struct {
    const dotr_practice_c500_strip_materials_t *materials;
    dotr_field_packet_buffer_t *span;
    size_t original_bytes;
    float origin_x, origin_y;
    dotr_c500_strip_quad_t quads[2];
    unsigned count;
    int error;
} dotr_practice_c500_strip_t;

/* The verified practice window generation owns bank 3 and both 32x64
 * curse surfaces. Keep that loan through the final sampling ticket. */
int dotr_practice_c500_strip_bind(dotr_practice_c500_strip_materials_t *out,
                                 const pvr_txr_surface_t cells[2]);
/* Caller chooses the ordered world span. The camera origin maps directly
 * to the physical PVR viewport. Do not mutate the span during capture. */
int dotr_practice_c500_strip_begin(dotr_practice_c500_strip_t *capture,
                                  const dotr_practice_c500_strip_materials_t *materials,
                                  dotr_field_packet_buffer_t *span, float origin_x, float origin_y);
/* Detach the synchronous sink and leave the ordered records with the caller. */
int dotr_practice_c500_strip_close(dotr_practice_c500_strip_t *capture, int invocation);
void dotr_practice_c500_strip_vertices(pvr_vertex_t out[4], const dotr_c500_strip_quad_t *quad,
                                        float origin_x, float origin_y);
int dotr_practice_c500_strip_finish(dotr_practice_c500_strip_t *capture, int invocation);

#endif
