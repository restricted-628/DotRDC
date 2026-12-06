#ifndef DOTR_CAMPAIGN_RIBBON_H
#define DOTR_CAMPAIGN_RIBBON_H

#include <dc/pvr/pvr_txr.h>
#include "dreamcast/c401_draw.h"
#include "native_world.h"

enum {
    DOTR_CAMPAIGN_RIBBON_BYTES = 18432,
    /* 32x32 segments, two new vertices each, plus the first pair of
     * each UV run. Four ribbons have four runs and the rest have five.
     * A rejected segment costs at least the extra pair its gap adds. */
    DOTR_CAMPAIGN_RIBBON_PACKETS =
        2 * 32 + (32 * 32 + 4 * 4 + 28 * 5) * 2 * 32 + 4 * 32,
};

typedef struct {
    pvr_txr_surface_t surface;
    pvr_poly_hdr_t ribbon_header, flash_header;
    uint32_t palette[256];
    unsigned bank;
} dotr_campaign_ribbon_t;

typedef struct {
    const dotr_campaign_ribbon_t *asset;
    uint8_t *start, *next;
    size_t remaining;
    float origin_x, origin_y;
    unsigned flash_gain;
    unsigned last_ribbon, next_edge;
    bool flash_seen;
    int error;
} dotr_campaign_ribbon_capture_t;

/* Caller owns the palette bank, verified payload and last-sampling ticket.
 * The surface upload and palette copy retire before open returns. */
int dotr_campaign_ribbon_open(dotr_campaign_ribbon_t *asset, const void *payload,
                              size_t bytes, unsigned palette_bank);
int dotr_campaign_ribbon_bind_palette(dotr_campaign_ribbon_t *asset, const void *palette,
                                        size_t bytes, unsigned palette_bank);
int dotr_campaign_ribbon_activate(const dotr_campaign_ribbon_t *asset);
void dotr_campaign_ribbon_close(dotr_campaign_ribbon_t *asset);

/* Supply the current applied RhView GS origin in pixels. The returned span
 * is one ordered additive effect; retain the asset and bytes through replay
 * and matching render retirement. Submit before later authored UI/fades. */
int dotr_campaign_ribbon_begin(dotr_campaign_ribbon_capture_t *capture,
    const dotr_campaign_ribbon_t *asset, void *packets, size_t capacity,
    float gs_origin_x, float gs_origin_y);
int dotr_campaign_ribbon_finish(dotr_campaign_ribbon_capture_t *capture, dotr_world_span_t *out);

#endif
