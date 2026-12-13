#ifndef DOTR_CARD_TEXT_IO_H
#define DOTR_CARD_TEXT_IO_H

#include "../graphics/card_text.h"

typedef struct {
    uint32_t package_bytes;
    const dotr_card_text_asset_t *assets;
    size_t asset_count;
} dotr_card_text_source_t;

/* Keep the source and scene stable. Retry on -EAGAIN after yielding to
 * the drive, or call dotr_card_text_cancel before abandoning preparation. */
int dotr_card_text_prepare(dotr_card_text_scene_t *scene,
    const dotr_card_text_source_t *source, const dotr_card_popups_t *popups);

#endif
