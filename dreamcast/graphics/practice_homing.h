#ifndef DOTR_PRACTICE_HOMING_H
#define DOTR_PRACTICE_HOMING_H
#include "practice_c557.h"
enum { DOTR_HOMING_QUADS = 3*(27*4+2*8)+5 };
typedef struct {
    pvr_poly_hdr_t hit, hit_mask, extra_burst[2], radial[10], trail;
    const dotr_practice_c557_materials_t *common;
    const pvr_poly_hdr_t *numeral;
} dotr_homing_materials_t;
typedef struct {
    dotr_field_packet_buffer_t *span;
    const dotr_homing_materials_t *materials;
    float x,y;
    size_t start;
    unsigned count, groups;
    uint16_t begins[3], ends[3], keys[DOTR_HOMING_QUADS];
    uint8_t kinds[DOTR_HOMING_QUADS], numeral_tint;
    bool open;
    int error;
} dotr_homing_capture_t;
int dotr_homing_bind(dotr_homing_materials_t *,const pvr_txr_surface_t *,
                     const pvr_poly_hdr_t *,const dotr_practice_c557_materials_t *);
int dotr_homing_begin(dotr_homing_capture_t *,dotr_field_packet_buffer_t *,const dotr_homing_materials_t *,
                      float,float);
int dotr_homing_finish(dotr_homing_capture_t *,int);
#endif
