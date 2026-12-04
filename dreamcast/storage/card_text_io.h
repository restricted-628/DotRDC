#ifndef DOTR_CARD_TEXT_IO_H
#define DOTR_CARD_TEXT_IO_H

#include "../graphics/card_text.h"

typedef struct {
    const char *path;
    uint32_t package_bytes;
    const dotr_card_text_asset_t *assets;
    size_t asset_count;
    void *staging;
    size_t staging_bytes;
    dotr_model_verify_t verify;
} dotr_card_text_source_t;

typedef struct {
    dotr_model_reader_t reader;
    const dotr_card_text_asset_t *pending;
    uint32_t generation;
    unsigned slot;
} dotr_card_text_io_t;

/* Use one zero-initialized owner and immutable source for this lifetime.
 * Call in scene preparation, and advance SzFile in the ordinary game pump.
 * Zero means every active text surface is ready for this popup snapshot.
 * -EAGAIN means queue progress is required before composing that snapshot. */
int dotr_card_text_prepare(dotr_card_text_io_t *io, dotr_card_text_scene_t *scene,
    const dotr_card_text_source_t *source, const dotr_card_popups_t *popups);

/* Cancel and retire only this owner's file read. Keep its staging and
 * source alive while -EAGAIN is returned. The Graphics owner separately
 * retires any already uploaded texture and palette use. */
int dotr_card_text_cancel(dotr_card_text_io_t *io);

#endif
