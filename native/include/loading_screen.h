#ifndef DOTR_LOADING_SCREEN_H
#define DOTR_LOADING_SCREEN_H
#include <stdint.h>
/* SzGame_ModeDrawLast / Cells: 35 x 16 cells with a 48-pixel text gap.
 * Counter is a simulation/presentation tick, not a transfer progress value. */
typedef struct {unsigned page,x,y;} loading_cell_t;
static inline unsigned loading_alpha(unsigned counter,unsigned busy) {
    return busy?busy:counter<128?counter:128;
}
static inline unsigned loading_text_alpha(unsigned alpha,unsigned pulse) {
    unsigned a=pulse+64;return (alpha*(a<128?a:128))>>7;
}
static inline loading_cell_t loading_cell(unsigned counter,unsigned index) {
    unsigned page=(counter/560)%5,n=counter%560,row=index/35;
    if(index>=n)page=(page+4)%5;
    return (loading_cell_t){page,index%35*18+5,row*24+4+(row>=8?48:0)};
}
static inline unsigned loading_cell_count(unsigned counter) {return counter<560?counter:560;}
/* Period 64, matching the original +4/-4 pulse between 0 and 128. */
static inline unsigned loading_pulse(unsigned counter) {
    unsigned phase=counter%64;return (phase<=32?phase:64-phase)*4;
}
#endif
