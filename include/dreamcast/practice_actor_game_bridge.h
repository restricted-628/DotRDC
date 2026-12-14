#ifndef DOTR_PRACTICE_ACTOR_GAME_BRIDGE_H
#define DOTR_PRACTICE_ACTOR_GAME_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>
#include "dreamcast/model_pose.h"

/* Ta_Eff_109 owns the first extra board slot. Not a battle participant. */
enum { DOTR_SUMMON_SLOT = 32, DOTR_SUMMON_XAX = 737, DOTR_SUMMON_PHYSICAL = 671 };
const void *dotr_practice_summon_camera(void);

/* The authored SzModel_Load selector sends its already-resolved IDs. An
 * unclaimed request returns -ENOENT. Pending or failed claims remain
 * exclusive until their native owner has retired. */
int dotr_practice_actor_game_claim(int slot, int kind, int xax, int physical);
bool dotr_campaign_leader_active(void);
bool dotr_practice_actor_game_owns(int slot);
bool dotr_practice_actor_game_loading(int slot);
int dotr_practice_actor_game_status(int slot);
int dotr_practice_actor_game_release(int slot);

/* Publish native bounds, animation and game readiness without binding an
 * RH0 pointer. The actor owner owns the verification and lease. */
int dotr_szmodel_publish_practice_actor(int slot, unsigned xax,
                                        const dotr_model_node_sphere_t *root,
                                        const uint32_t frame_counts[8]);
void dotr_szmodel_retire_practice_actor(int slot);

#endif
