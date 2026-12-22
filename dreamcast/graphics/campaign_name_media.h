#ifndef DOTR_CAMPAIGN_NAME_MEDIA_H
#define DOTR_CAMPAIGN_NAME_MEDIA_H

#include "campaign_name_font.h"
#ifdef DOTR_SCENE_BANKS
#include "scene_bank.h"
#endif
#include "campaign_name_tiles.h"
#include "vram_read.h"

typedef struct {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
#ifdef DOTR_SCENE_BANKS
    dotr_scene_writer_t writer;
#endif
    pvr_txr_surface_t font, tiles;
    pvr_poly_hdr_t font_header, tile_header;
    uint32_t font_palette[16], tile_palette[256];
    uint32_t medium, request, leases[3], last_lease;
    void *scratch;
    int failure;
    unsigned step;
    uint8_t font_bank, tile_bank;
    bool ready, held, closing, cancel_requested, active;
} dotr_campaign_name_media_t;

/* The scene holds the two banks and aligned 16 KiB scratch until close.
 * Other scene materials must use disjoint entries in ARGB8888 mode. */
int dotr_campaign_name_media_begin(dotr_campaign_name_media_t *owner, uint32_t medium,
                                   unsigned font_bank, unsigned tile_bank, void *scratch);
int dotr_campaign_name_media_poll(dotr_campaign_name_media_t *owner, uint32_t medium,
                                   dotr_model_verify_t verify);
int dotr_campaign_name_media_acquire(dotr_campaign_name_media_t *owner, uint32_t medium, uint32_t *lease);
int dotr_campaign_name_media_activate(dotr_campaign_name_media_t *owner, uint32_t lease);
int dotr_campaign_name_media_release(dotr_campaign_name_media_t *owner, uint32_t lease);
int dotr_campaign_name_media_close(dotr_campaign_name_media_t *owner);

#endif
