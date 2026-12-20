#ifndef DOTR_HAND_ARRIVAL_H
#define DOTR_HAND_ARRIVAL_H
#include <assert.h>
#include <stdbool.h>
/* SzDuel_Act3f..43: raise retained cards in eight updates, then deal each
 * new card from the right in five updates. Inventory is already committed;
 * this state owns presentation and controller admission only. */
typedef struct {unsigned rise,next,tick,count;} hand_arrival_t;
static inline hand_arrival_t hand_arrival_begin(unsigned retained,unsigned count) {
 assert(retained<=count&&count<=5);
 return (hand_arrival_t){.next=retained,.count=count};
}
static inline bool hand_arrival_ready(const hand_arrival_t *h) {
 return h->rise==128&&h->next==h->count;
}
/* True exactly on the first update of each new card (SYSTEM0 effect7). */
static inline bool hand_arrival_step(hand_arrival_t *h) {
 assert(h->rise<=128&&h->next<=h->count&&h->count<=5&&h->tick<5);
 if(h->rise<128) {h->rise+=16;return false;}
 if(h->next==h->count)return false;
 bool sound=h->tick==0;
 if(++h->tick==5) {++h->next;h->tick=0;}
 return sound;
}
#endif
