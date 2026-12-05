#ifndef DOTR_PRACTICE_MODEL_GROUPS_H
#define DOTR_PRACTICE_MODEL_GROUPS_H

/* This reports the kind-5 packed admission and retirement profile
 * compiled into SzModel, which the practice mode install depends on. */
int dotr_szmodel_practice_actor_hooks(void);

/* Run the original field/stage group housekeeping and reserve the selected
 * leader slots for one admitted cooked practice scene. The caller has
 * retired outgoing model users and claimed the matching Graphics owner.
 * Leave the slots hidden for that owner's publication and keep the main
 * loop's ordinary per-slot loader from starting a second read. */
int dotr_szmodel_prepare_practice_groups(const int leaders[2]);

/* Reset the reserved model numbers after the matching native owner has
 * stopped publication and retired its draws. A later ordinary setup can
 * then reload groups 6/0 with the original force-zero calls. */
void dotr_szmodel_retire_practice_groups(void);

#endif
