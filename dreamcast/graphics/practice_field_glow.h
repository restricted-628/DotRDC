#ifndef DOTR_PRACTICE_FIELD_GLOW_H
#define DOTR_PRACTICE_FIELD_GLOW_H
#include "retained_field.h"

enum { DOTR_GLOW_LIMIT=9 }; /* two four-sided rings and one full-screen flash */
typedef struct { float x,y,q; uint32_t color; } dotr_glow_vertex_t;
typedef struct {
    dotr_field_packet_buffer_t *span;
    const pvr_poly_hdr_t *add, *invert, *replace;
    size_t start;
    float x,y;
    unsigned used;
    int error;
    uint16_t keys[DOTR_GLOW_LIMIT];
    uint8_t mode[DOTR_GLOW_LIMIT];
    dotr_glow_vertex_t v[DOTR_GLOW_LIMIT][4];
} dotr_field_glow_t;
void dotr_field_glow_bind(pvr_poly_hdr_t *add,pvr_poly_hdr_t *replace);
int dotr_field_glow_begin(dotr_field_glow_t *,dotr_field_packet_buffer_t *,float,float,
                          const pvr_poly_hdr_t *,const pvr_poly_hdr_t *,const pvr_poly_hdr_t *);
int dotr_field_glow_finish(dotr_field_glow_t *,int invocation);
#endif
