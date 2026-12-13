#include "card_text_io.h"

#include <errno.h>

static const dotr_card_text_asset_t *find_asset(const dotr_card_text_source_t *source,
                                                uint16_t message) {
    for(size_t i = 0; i < source->asset_count; ++i) {
        if(source->assets[i].message == message)
            return &source->assets[i];
    }
    return NULL;
}

int dotr_card_text_prepare(dotr_card_text_scene_t *scene,
    const dotr_card_text_source_t *source, const dotr_card_popups_t *popups) {
    if(!scene || !source || !source->assets || !popups || popups->count > 4)
        return -EINVAL;

    const dotr_card_text_asset_t *needed[4] = {0};
    int status = 0;
    for(unsigned i = 0; i < popups->count; ++i) {
        const dotr_card_popup_t *popup = &popups->dialogs[i];
        unsigned slot = popup->slot;
        if(slot >= 4 || needed[slot]) {
            status = -EINVAL;
            break;
        }
        needed[slot] = find_asset(source, popup->message);
        if(!needed[slot]) {
            status = -ENOENT;
            break;
        }
    }

    /* Finish the original writer even when the popup order changes. */
    if(scene->pending) {
        unsigned slot = scene->pending_slot;
        int rc = status || needed[slot] != scene->pending
            ? dotr_card_text_cancel(scene)
            : dotr_card_text_load(scene, slot, scene->pending, source->package_bytes);
        if(rc) return rc;
    }
    if(status) return status;
    for(unsigned i = 0; i < popups->count; ++i) {
        unsigned slot = popups->dialogs[i].slot;
        status = dotr_card_text_load(scene, slot, needed[slot], source->package_bytes);
        if(status) return status;
    }
    return 0;
}
