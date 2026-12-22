#include "monster_viewer.h"

#include <errno.h>

#ifdef DOTR_AFS_VIEWER_RECIPE
/* Use the admitted archive version, not the earlier checkout-local fixture. */
#include <monster_viewer_ranges.inc>
#else
#include "monster_viewer_ranges.inc"
#endif

size_t dotr_monster_viewer_member_bytes(unsigned physical_id,
                                        dotr_monster_viewer_member_t member) {
    if(physical_id != 0 || (unsigned)member >= DOTR_MONSTER_VIEWER_MEMBER_COUNT)
        return 0;
    return viewer_extents[member].logical_bytes;
}

uint32_t dotr_monster_viewer_idle_frames(unsigned physical_id) {
    return physical_id == 0 ? viewer_idle_frames : 0;
}

const dotr_model_extent_t *dotr_monster_viewer_surface(unsigned physical_id,
        dotr_monster_viewer_member_t member, uint32_t *package_bytes) {
    if(!package_bytes || physical_id != 0 || member < DOTR_MONSTER_VIEWER_SURFACE0 ||
       (unsigned)member >= DOTR_MONSTER_VIEWER_MEMBER_COUNT)
        return NULL;
    *package_bytes = viewer_package_bytes;
    return &viewer_extents[member];
}

int dotr_monster_viewer_begin(dotr_model_reader_t *reader, unsigned physical_id,
                              dotr_monster_viewer_member_t member, void *destination,
                              size_t capacity, dotr_model_verify_t verify, uint32_t *generation) {
    if(physical_id != 0)
        return -ENOENT;
    if((unsigned)member >= DOTR_MONSTER_VIEWER_MEMBER_COUNT)
        return -EINVAL;
    return dotr_model_begin(reader, "DATA/MONSTER.AFS", viewer_package_bytes,
                            &viewer_extents[member], destination, capacity, verify, generation);
}
