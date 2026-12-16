#ifndef DOTR_RAIN_DRAW_H
#define DOTR_RAIN_DRAW_H

/* Consecutive setup/draw callbacks share only the two edge colours.
 * Buffer and vertex addresses are borrowed for this invocation only. */
#include <stdint.h>

typedef struct { uint8_t top[4], bottom[4]; } dotr_rain_tint_t;

static inline void dotr_rain_tint(void *buf,const void *top,const void *bottom) {
    dotr_rain_tint_t t;
    __builtin_memcpy(t.top,top,4);
    __builtin_memcpy(t.bottom,bottom,4);
    __builtin_memcpy(buf,&t,sizeof(t));
}

void dotr_practice_c006_box(const float *pos,const dotr_rain_tint_t *t,float depth);
void dotr_practice_c006_mote(void *q,const float *m,const dotr_rain_tint_t *t,
                             float *depth,int strip,int frame);
void dotr_practice_c015_icon(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int frame);
void dotr_practice_c015_halo(void *q,const dotr_rain_tint_t *t,float *depth);
void dotr_practice_c030_column(void *q,const float *m,const dotr_rain_tint_t *t,float *depth);
void dotr_practice_c031_flash(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int right);
void dotr_practice_c051_sheet(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int band);
void dotr_practice_c022_band(void *quad,const dotr_rain_tint_t *t,float *depth,int fan);
void dotr_practice_c026_ring(void *quad,const float *matrix,const dotr_rain_tint_t *t,
                             float *depth,int ring);
void dotr_practice_c027_glow(void *quad,const float *matrix,const dotr_rain_tint_t *t,
                             float *depth,int trail);
#endif
