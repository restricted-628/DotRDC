#ifndef DOTR_FRAME_PACER_H
#define DOTR_FRAME_PACER_H
#include <stdint.h>
/* Thirty game/display updates per second. Sleep yields the SH-4 to workers;
 * loading time is excluded, and late frames never cause a catch-up burst. */
typedef struct {uint64_t deadline;unsigned fraction;} frame_pacer_t;
static inline unsigned frame_pacer_wait_ms(const frame_pacer_t *p,uint64_t now) {
 return now<p->deadline?(unsigned)((p->deadline-now+999)/1000):0;
}
static inline void frame_pacer_finish(frame_pacer_t *p,uint64_t now,uint64_t loading_us) {
 unsigned period=33333;if(++p->fraction==3) {p->fraction=0;++period;}
 p->deadline+=period+loading_us;
 if(p->deadline<now)p->deadline=now;
}
#endif
