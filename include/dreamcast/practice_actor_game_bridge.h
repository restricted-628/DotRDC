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
/* Omission belongs to one booking, never to the next occupant of a slot. */
bool dotr_practice_actor_omitted(int slot);
int dotr_practice_actor_omit(int slot, int physical, int error);
void dotr_practice_actor_report(void);
void dotr_practice_actor_draw_error(unsigned slot, int error);
void dotr_practice_actor_effect_missing(int slot, int card);
int dotr_szmodel_actor_priority(int slot);
unsigned dotr_szmodel_reveal_mode(int slot);
bool dotr_campaign_leader_active(void);
bool dotr_practice_actor_game_owns(int slot);
bool dotr_practice_actor_game_loading(int slot);
int dotr_practice_actor_game_status(int slot);
int dotr_practice_actor_game_release(int slot);
/* Read-only preflight, before drawing or advancing saved battle trails. */
enum { DOTR_ACTOR_SKIP_SAMPLE = 1u << 8 }; /* outside the eight-clip mask */
unsigned dotr_szmodel_actor_clips(int slot, bool trails);

/* Publish native bounds, animation and game readiness without binding an
 * RH0 pointer. The actor owner owns the verification and lease. */
int dotr_szmodel_publish_practice_actor(int slot, unsigned xax,
                                        const dotr_model_node_sphere_t *root,
                                        size_t nodes, const float pivot[3],
                                        const uint32_t frame_counts[8]);
/* Borrow the live, unprojected node transforms only for this call. A rest
 * draw has no animated bookings and supplies only its placed root. */
size_t dotr_szmodel_actor_coordinate_nodes(int slot, size_t nodes);
int dotr_szmodel_actor_coordinates(int slot, const dotr_model_pose_t *pose,
                                   size_t nodes, const float root_view[4], const float inverse[16]);
void dotr_szmodel_retire_practice_actor(int slot);

#endif
