#ifndef DOTR_STOCK_SCHEDULER_H
#define DOTR_STOCK_SCHEDULER_H

#include <stdint.h>

/* The common scene thread is the only owner. Return negative errno; busy
 * admission is retryable. A successful init alone does not publish a slot. */
int dotr_pilot_has_member(unsigned group, unsigned card);
int dotr_pilot_is_owned(unsigned slot);
int dotr_pilot_is_closing(unsigned slot);
/* Read-only: exact card and generation of the SDK image currently on loan. */
int dotr_pilot_matches(unsigned slot, unsigned card);
#ifdef DOTR_DCO_SHARED_WINDOW
/* Seven fixed work areas also cover both VMU records + campaign backup.
 * For higher non-campaign slots, pass NULL to request lifetime-owned work. */
#define DOTR_FIXED_EFFECT_SLOTS 7
int dotr_shared_matches(unsigned slot, unsigned group, unsigned card);
int dotr_shared_begin(unsigned slot, unsigned group, unsigned card, void *work);
#else
int dotr_pilot_begin(unsigned slot, unsigned card, void *work);
#endif
int dotr_pilot_invoke(unsigned slot, int32_t mode, int32_t *result);
int dotr_pilot_publish(unsigned slot, void (*done)(int),
                       int arg, void (*trim)(unsigned, unsigned));
int dotr_pilot_close(unsigned slot, int deliver_completion);
void dotr_pilot_service_closes(void);
_Noreturn void dotr_pilot_fault(int group, int card, int status);

#endif
