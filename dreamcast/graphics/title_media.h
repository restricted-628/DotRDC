#ifndef DOTR_TITLE_MEDIA_H
#define DOTR_TITLE_MEDIA_H

#include "title_assets.h"
#include "title_rose_layers.h"
#include "title_io.h"

/* The scene thread owns this object and supplies the current media sequence.
 * The named title and model reads serially reuse the same 32 KiB staging span. */
typedef struct {
    dotr_title_assets_t assets;
    dotr_title_io_t io;
    dotr_rose_pair_t pair;
    dotr_rose_layers_t roses;
    pvr_txr_surface_t texture;
    _Alignas(32) uint8_t staging[DOTR_MODEL_READ_BYTES];
    uint64_t generation;
    uint32_t medium, read_generation;
    unsigned phase;
    bool closing;
    int failure;
} dotr_title_media_t;

/* Zero-initialize once. Pass the two-bank title reservation on admission.
 * EAGAIN leaves the owner live for another service tick after SzFile progress.
 * Supply need_roses when this bank actually samples a visible rose. */
int dotr_title_media_poll(dotr_title_media_t *owner, uint32_t medium, unsigned first_bank,
                          bool need_roses, dotr_model_verify_t verify);
/* May require subsequent SzFile progress or retirement of the display ticket. */
int dotr_title_media_close(dotr_title_media_t *owner);
#endif
