#include "practice_assets.h"
#include "dreamcast/model_draw_inputs.h"
#include "dreamcast/model_motion_state.h"

#include <errno.h>

static const unsigned stage_slots[] = {
    0, 1, 2, 3, 4, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83,
    5, 6,
};

void dotr_practice_clear_slot_clocks(const dotr_practice_assets_t *owner, uint32_t lease) {
    for(unsigned i = 0; i < sizeof(stage_slots) / sizeof(stage_slots[0]); ++i) {
        const unsigned slot = stage_slots[i];
        if(dotr_practice_assets_model(owner, lease, slot))
            dotr_szmodel_set_retained_motion(slot, NULL);
    }
}

int dotr_practice_prepare_slots(const dotr_practice_assets_t *owner, uint32_t lease) {
    if(!dotr_practice_assets_model(owner, lease, 0))
        return -ENODATA;
    unsigned prepared[sizeof(stage_slots) / sizeof(stage_slots[0])];
    size_t used = 0;
    for(unsigned i = 0; i < sizeof(stage_slots) / sizeof(stage_slots[0]); ++i) {
        const unsigned slot = stage_slots[i];
        const dotr_practice_model_asset_t *asset = dotr_practice_assets_model(owner, lease, slot);
        if(!asset)
            continue;
        if(!dotr_szmodel_publish_retained_bounds(slot, asset->root))
            goto fail;

        uint32_t frame_counts[8];
        bool has_motion = false;
        for(unsigned j = 0; j < sizeof(frame_counts) / sizeof(frame_counts[0]); ++j) {
            frame_counts[j] = asset->motion[j].frames;
            has_motion |= frame_counts[j] != 0;
        }
        if(!dotr_szmodel_set_retained_motion(slot, has_motion ? frame_counts : NULL))
            goto fail;
        prepared[used++] = slot;
    }
    return 0;

fail:
    for(size_t i = 0; i < used; ++i)
        dotr_szmodel_set_retained_motion(prepared[i], NULL);
    return -EBUSY;
}
