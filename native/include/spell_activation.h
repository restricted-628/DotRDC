#ifndef DOTR_SPELL_ACTIVATION_H
#define DOTR_SPELL_ACTIVATION_H
#include <stdbool.h>
#include <stdint.h>
/* C601 parameter1 lifecycle, checked against the pinned entry instructions.
 * One step is one accepted logic update. Draw snapshots precede source fades. */
typedef struct {
 unsigned tick,remaining,delay,alpha,burst_alpha,ray_alpha,ring_alpha[2],spark_alpha,rotation;
 uint32_t flags;float scale,card_scale;
 bool done,draw_effect;
 float draw_scale,draw_card_scale;
 unsigned draw_alpha,draw_burst,draw_ray,draw_ring[2],draw_spark,draw_rotation;
} spell_activation_t;
static inline void spell_activation_begin(spell_activation_t *s) {
 *s=(spell_activation_t){.remaining=20,.delay=8,.alpha=128,.burst_alpha=96,
  .ray_alpha=32,.ring_alpha={32,48},.spark_alpha=128,.scale=.1f,.card_scale=1,.draw_alpha=128,.draw_card_scale=1};
}
static inline bool spell_activation_decrement(unsigned *value,unsigned step) {
 if(*value>=step) {*value-=step;return true;}*value=0;return false;
}
static inline void spell_activation_step(spell_activation_t *s) {
 if(s->done)return;
 if((s->flags&1)&&!(s->flags&0x40000000u)) {
  if(s->delay)--s->delay;else s->flags|=0x40000000u;
 }
 s->draw_effect=(s->flags&0x40000001u)==0x40000001u;
 s->draw_scale=s->scale;s->draw_burst=s->burst_alpha;s->draw_ray=s->ray_alpha;
 s->draw_ring[0]=s->ring_alpha[0];s->draw_ring[1]=s->ring_alpha[1];
 s->draw_spark=s->spark_alpha;s->draw_rotation=s->rotation;
 if(s->draw_effect) {
  if(s->scale<=1)s->scale+=.2f;
  else {
   s->scale+=.005f;
   spell_activation_decrement(&s->spark_alpha,2);spell_activation_decrement(&s->ray_alpha,2);
   spell_activation_decrement(&s->ring_alpha[0],2);spell_activation_decrement(&s->ring_alpha[1],2);
   if(!spell_activation_decrement(&s->burst_alpha,3))s->flags|=0x80000000u;
  }
  s->rotation+=128;
 }
 if(s->flags&1) {
  if(s->flags&0x80000000u)s->card_scale=s->card_scale<=3.9f?s->card_scale+.1f:4;
 } else if(!--s->remaining)s->flags|=1;
 s->draw_alpha=s->alpha;s->draw_card_scale=s->card_scale;
 if((s->flags&0x80000000u)&&!spell_activation_decrement(&s->alpha,8))s->done=true;
 ++s->tick;if(s->tick>=300)s->done=true;
}
#endif
