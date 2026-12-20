#ifndef DOTR_PRACTICE_FIELD_H
#define DOTR_PRACTICE_FIELD_H
#include <stdint.h>
/* Source board colors use BGRA bytes and 128 as unit alpha. Keep that
 * representation until submission so bright additive ranges are preserved. */
typedef struct {uint8_t fill[4],border[4],blend;} practice_field_cell_t;
typedef struct {
    practice_field_cell_t cells[49];
    unsigned revision,ticks;
    int valid;
} practice_field_state_t;
static inline uint8_t practice_field_approach(uint8_t value,uint8_t target) {
    int d=(int)target-value;
    return value+(d>8?8:d< -8?-8:d);
}
/* SzDuel_CalcMapColor: drain old alpha before switching blend modes;
 * otherwise approach all eight channels by at most eight per update. */
static inline void practice_field_step(practice_field_cell_t *cell,unsigned blend,
                                      const uint8_t fill[4],const uint8_t border[4]) {
    if(cell->blend!=blend) {
        if(cell->fill[3])cell->fill[3]=practice_field_approach(cell->fill[3],0);
        else cell->blend=blend;
        return;
    }
    for(unsigned c=0;c<4;++c) {
        cell->fill[c]=practice_field_approach(cell->fill[c],fill[c]);
        cell->border[c]=practice_field_approach(cell->border[c],border[c]);
    }
}
static inline uint32_t practice_field_additive(const uint8_t bgra[4],unsigned brightness) {
    uint32_t argb=0xff000000;
    for(unsigned c=0;c<3;++c) {
        unsigned value=((bgra[c]*brightness)>>7)*bgra[3]>>7;
        argb|=(value>255?255:value)<<(c*8);
    }
    return argb;
}
#endif
