#ifndef DOTR_CAMPAIGN_OPENING_SLOTS_H
#define DOTR_CAMPAIGN_OPENING_SLOTS_H

#include "dreamcast/model_pose.h"

enum { DOTR_OPENING_STONE_SLOTS = 8 };

/* Called by the selected group 3/set 4 scene owner. Run the original group
 * housekeeping and bookings, then begin the named native asset request.
 * Returns the begin result. A claimed request has no other file owner. */
int dotr_szmodel_opening_request(int (*begin)(void *context), void *context);

/* Publish all eight live slot records on the game thread after verified
 * asset admission. Keep the actual model set in the scene owner. */
int dotr_szmodel_opening_publish(const dotr_model_node_sphere_t *const roots[DOTR_OPENING_STONE_SLOTS],
                                 uint32_t motion_frames);
void dotr_szmodel_opening_retire(void);

#endif
