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

int dotr_card_text_cancel(dotr_card_text_io_t *io) {
    if(!io)
        return -EINVAL;
    if(!io->pending)
        return 0;
    int status = dotr_model_cancel(&io->reader, io->generation);
    if(status < 0 && status != -EALREADY)
        return status;
    status = dotr_model_discard(&io->reader, io->generation);
    if(status < 0)
        return status == -EBUSY ? -EAGAIN : status;
    io->pending = NULL;
    return 0;
}

static int poll_text(dotr_card_text_io_t *io, dotr_card_text_scene_t *scene) {
    int status = dotr_model_poll(&io->reader, io->generation);
    if(status == -EAGAIN)
        return status;
    if(!status)
        status = dotr_card_text_upload(scene, io->slot, io->pending, &io->reader, io->generation);
    /* Upload releases its acquired source. A read or admission failure can
     * leave an unleased terminal source, which still belongs to this owner. */
    if(status < 0 && io->reader.destination) {
        int dropped = dotr_model_discard(&io->reader, io->generation);
        if(dropped < 0)
            return dropped;
    }
    io->pending = NULL;
    return status;
}

int dotr_card_text_prepare(dotr_card_text_io_t *io, dotr_card_text_scene_t *scene,
    const dotr_card_text_source_t *source, const dotr_card_popups_t *popups) {
    if(!io || !scene || !source || !source->assets || !popups || popups->count > 4)
        return -EINVAL;

    const dotr_card_text_asset_t *needed[4] = {0};
    unsigned mentioned = 0;
    for(unsigned i = 0; i < popups->count; ++i) {
        const dotr_card_popup_t *popup = &popups->dialogs[i];
        unsigned slot = popup->slot;
        if(slot >= 4 || (mentioned & (1u << slot)))
            return -EINVAL;
        mentioned |= 1u << slot;
        const dotr_card_text_asset_t *asset = find_asset(source, popup->message);
        if(!asset) {
            int status = dotr_card_text_cancel(io);
            return status < 0 ? status : -ENOENT;
        }
        int resident = dotr_card_text_resident(scene, slot, asset);
        if(resident < 0)
            return resident;
        if(!resident)
            needed[slot] = asset;
    }

    if(io->pending) {
        unsigned slot = io->slot;
        if(needed[slot] != io->pending) {
            int status = dotr_card_text_cancel(io);
            if(status < 0)
                return status;
        } else {
            int status = poll_text(io, scene);
            if(status < 0)
                return status;
            needed[slot] = NULL;
        }
    }

    for(unsigned i = 0; i < popups->count; ++i) {
        unsigned slot = popups->dialogs[i].slot;
        const dotr_card_text_asset_t *asset = needed[slot];
        if(!asset)
            continue;
        int status = dotr_model_begin(&io->reader, source->path, source->package_bytes,
            &asset->extent, source->staging, source->staging_bytes, source->verify, &io->generation);
        if(status < 0)
            return status;
        io->slot = slot;
        io->pending = asset;
        return poll_text(io, scene);
    }
    return 0;
}
