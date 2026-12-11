#ifndef DOTR_PRACTICE_SEAL_H
#define DOTR_PRACTICE_SEAL_H
#include "duel_window_media.h"
#include "practice_effect_order.h"

enum { DOTR_SEAL_MAX_QUADS=60+2*30+4+64+4+2, DOTR_SEAL_HEADERS=2+4+16 };
typedef struct { pvr_poly_hdr_t header[DOTR_SEAL_HEADERS]; } dotr_seal_materials_t;
typedef struct {
    const dotr_seal_materials_t *materials;
    dotr_field_packet_buffer_t *span;
    size_t start;
    float x,y;
    unsigned card,count;
    uint8_t kinds[DOTR_SEAL_MAX_QUADS];
    int error;
} dotr_seal_capture_t;
int dotr_seal_bind(dotr_seal_materials_t *,const dotr_duel_panel_frame_t *);
int dotr_seal_begin(dotr_seal_capture_t *,dotr_field_packet_buffer_t *,const dotr_seal_materials_t *,
                    unsigned card,float,float);
int dotr_seal_finish(dotr_seal_capture_t *,int);
#endif
