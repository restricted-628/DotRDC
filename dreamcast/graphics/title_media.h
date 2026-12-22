#ifndef DOTR_TITLE_MEDIA_H
#define DOTR_TITLE_MEDIA_H

#include "title_assets.h"
#ifdef DOTR_SCENE_BANKS
#include "scene_bank.h"
#endif
#include "title_rose_layers.h"
#include "model_range.h"
#include "vram_read.h"

/* The scene thread owns this object and supplies the current media sequence.
 * Only the title palette and rose mesh require CPU reads. */
typedef struct {
    dotr_title_assets_t assets;
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
#ifdef DOTR_SCENE_BANKS
    dotr_scene_writer_t writer;
#endif
    dotr_rose_pair_t pair;
    dotr_rose_layers_t roses;
    pvr_txr_surface_t texture;
    uint64_t generation;
    uint32_t medium, read_generation;
    unsigned phase, next_chunk;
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
