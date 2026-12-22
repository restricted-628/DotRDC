#ifndef DOTR_MONSTER_VIEWER_H
#define DOTR_MONSTER_VIEWER_H

#include "model_range.h"

typedef enum {
    DOTR_MONSTER_VIEWER_VERTEX,
    DOTR_MONSTER_VIEWER_POLYGON,
    DOTR_MONSTER_VIEWER_SKIN,
    DOTR_MONSTER_VIEWER_MATERIAL,
    DOTR_MONSTER_VIEWER_SKELETON,
    DOTR_MONSTER_VIEWER_MOT0,
    DOTR_MONSTER_VIEWER_BOUNDS,
    DOTR_MONSTER_VIEWER_SURFACE0,
    DOTR_MONSTER_VIEWER_SURFACE1,
    DOTR_MONSTER_VIEWER_SURFACE2,
    DOTR_MONSTER_VIEWER_SURFACE3,
    DOTR_MONSTER_VIEWER_MEMBER_COUNT
} dotr_monster_viewer_member_t;

/* Takes the physical ID resolved by SzModel_Load. The first enrolled body is
 * ID 0. A zero size means the ID or member is outside this package binding. */
size_t dotr_monster_viewer_member_bytes(unsigned physical_id,
                                        dotr_monster_viewer_member_t member);

/* Authored MOT0 length for the enrolled physical ID, or zero if absent.
 * Use only with the matching verified MOT0 lease. */
uint32_t dotr_monster_viewer_idle_frames(unsigned physical_id);

/* Only the GPU-ready surface members are eligible for direct reads.
 * The extent retains its generated AFS reference until resolution. */
const dotr_model_extent_t *dotr_monster_viewer_surface(unsigned physical_id,
        dotr_monster_viewer_member_t member, uint32_t *package_bytes);

/* The slot owner supplies the destination and keeps the reader on the SzFile
 * thread. After acquire, release the reader once the owner has consumed or
 * taken custody of the destination. A borrowed range must remain immutable
 * in the slot owner's custody through the last view. */
int dotr_monster_viewer_begin(dotr_model_reader_t *reader, unsigned physical_id,
                              dotr_monster_viewer_member_t member, void *destination,
                              size_t capacity, dotr_model_verify_t verify, uint32_t *generation);

#endif
