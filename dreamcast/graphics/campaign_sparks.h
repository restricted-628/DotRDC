#ifndef DOTR_CAMPAIGN_SPARKS_H
#define DOTR_CAMPAIGN_SPARKS_H

#include <dc/pvr.h>
#include <dc/pvr/pvr_txr.h>
#include "dreamcast/c400_draw.h"
#include "native_world.h"

enum {
    DOTR_CAMPAIGN_SPARK_BYTES = 10240,
    DOTR_CAMPAIGN_SPARK_PACKETS = 32 + 6 * 128 * 4 * 32,
};

typedef struct {
    pvr_txr_surface_t surface;
    pvr_poly_hdr_t header;
    uint32_t palette[256];
    unsigned bank;
} dotr_campaign_sparks_t;

typedef struct {
    const dotr_campaign_sparks_t *asset;
    uint8_t *end, *next;
    size_t remaining;
    int error;
} dotr_campaign_spark_capture_t;

/* The scene supplies a zeroed owner, verified named payload and owned PAL8 bank.
 * Upload is synchronous, so the file loan can retire on return. */
int dotr_campaign_sparks_open(dotr_campaign_sparks_t *asset, const void *payload,
                               size_t bytes, unsigned palette_bank);
/* Restore the bank before sampling, after conflicting palette users retire. */
int dotr_campaign_sparks_bind_palette(dotr_campaign_sparks_t *asset, const void *palette,
                                        size_t bytes, unsigned palette_bank);
int dotr_campaign_sparks_activate(const dotr_campaign_sparks_t *asset);
/* Call after the last matching render retires and every bank drops the asset. */
void dotr_campaign_sparks_close(dotr_campaign_sparks_t *asset);

/* Scope around the one authored C400 draw. The owner appends the returned
 * span in the ordered translucent pass and holds its storage and asset.
 * A renderer retry may resubmit the span without calling the member again. */
int dotr_campaign_spark_capture_begin(dotr_campaign_spark_capture_t *capture,
    const dotr_campaign_sparks_t *asset, void *packets, size_t capacity);
int dotr_campaign_spark_capture_finish(dotr_campaign_spark_capture_t *capture,
                                         dotr_world_span_t *out);

#endif
