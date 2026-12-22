#ifndef DOTR_CAMPAIGN_OPENING_WORLD_H
#define DOTR_CAMPAIGN_OPENING_WORLD_H

/* Register the retained opening with the display before PVR init. */
int dotr_campaign_opening_world_install(void);

/* Reattach after the outgoing Practice renderer and its leases retire.
 * Retry -EAGAIN on the same scene thread without a second mode tick.
 * Book the native stones only after the switch succeeds. */
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
int dotr_campaign_opening_world_resume(void);
#endif

#endif
