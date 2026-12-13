#ifndef DOTR_PRACTICE_MODEL_GROUPS_H
#define DOTR_PRACTICE_MODEL_GROUPS_H

#include "dreamcast/model_pose.h"

/* This reports the kind-5 packed admission and retirement profile
 * compiled into SzModel, which the practice mode install depends on. */
int dotr_szmodel_practice_actor_hooks(void);

/* Run the original field/stage group housekeeping and reserve the selected
 * leader slots for one admitted cooked practice scene. The caller has
 * retired outgoing model users and claimed the matching Graphics owner.
 * Leave the slots hidden for that owner's publication and keep the main
 * loop's ordinary per-slot loader from starting a second read. */
int dotr_szmodel_prepare_practice_groups(const int leaders[2]);
/* Map Edit reserves the stage and terrain only; no leader presets. */
int dotr_szmodel_prepare_editor_groups(void);

/* Entries 0..6 are board and leaders, 7..16 are terrain slots 74..83.
 * Map Edit must leave 5 and 6 empty. Only copied metadata is published;
 * the scene retains all Compact data. */
enum { DOTR_PRACTICE_BOARD_COUNT = 17 };
typedef struct {
    const dotr_model_node_sphere_t *root;
    unsigned nodes;
    uint32_t frames[8];
} dotr_board_slot_t;

static inline unsigned dotr_board_slot_number(unsigned i) {
    return i < 7 ? i : 74 + (i - 7);
}

int dotr_szmodel_publish_board(const dotr_board_slot_t board[DOTR_PRACTICE_BOARD_COUNT]);
void dotr_szmodel_retire_board(void);

/* Reset the reserved model numbers after the matching native owner has
 * stopped publication and retired its draws. A later ordinary setup can
 * then reload groups 6/0 with the original force-zero calls. */
void dotr_szmodel_retire_practice_groups(void);

#endif
