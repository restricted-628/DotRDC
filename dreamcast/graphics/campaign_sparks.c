#include "campaign_sparks.h"

#include <errno.h>
#include <string.h>

enum { SPARK_WIDTH = 128, SPARK_HEIGHT = 64, SPARK_TEXELS = SPARK_WIDTH * SPARK_HEIGHT };

_Static_assert(sizeof(pvr_vertex_t) == 32 && sizeof(pvr_poly_hdr_t) == 32, "TA packet size");
_Static_assert(sizeof(dotr_c400_quad_t) == 20, "fixed member quad ABI");

static dotr_campaign_spark_capture_t *active;

int dotr_campaign_sparks_open(dotr_campaign_sparks_t *asset, const void *payload,
                               size_t bytes, unsigned palette_bank) {
    if(!asset || !payload || bytes != DOTR_CAMPAIGN_SPARK_BYTES || palette_bank >= 4 ||
       ((uintptr_t)payload & 31u))
        return -EINVAL;
    if(asset->surface.vram)
        return -EBUSY;
    if(pvr_txr_surface_alloc(&asset->surface, SPARK_WIDTH, SPARK_HEIGHT,
           PVR_TXR_SURFACE_PAL8BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return -errno;
    if(pvr_txr_surface_upload(&asset->surface, payload, SPARK_TEXELS, PVR_TXR_TRANSFER_DMA) < 0) {
        const int status = -errno;
        pvr_txr_surface_release(&asset->surface);
        return status;
    }
    return dotr_campaign_sparks_bind_palette(asset, (const uint8_t *)payload + SPARK_TEXELS,
                                               sizeof(asset->palette), palette_bank);
}

int dotr_campaign_sparks_bind_palette(dotr_campaign_sparks_t *asset, const void *palette,
                                        size_t bytes, unsigned palette_bank) {
    if(!asset || !palette || bytes != sizeof(asset->palette) || palette_bank >= 4 ||
       !asset->surface.vram || asset->surface.width != 128 || asset->surface.height != 64 ||
       asset->surface.format != PVR_TXR_SURFACE_PAL8BPP ||
       asset->surface.layout != PVR_TXR_SURFACE_TWIDDLED || asset->surface.mipmapped)
        return -EINVAL;
    memcpy(asset->palette, palette, bytes);
    asset->bank = palette_bank;

    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY,
                    pvr_txr_surface_pvr_format(&asset->surface) | PVR_TXRFMT_8BPP_PAL(palette_bank),
                    SPARK_WIDTH, SPARK_HEIGHT, asset->surface.vram, PVR_FILTER_BILINEAR);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.alpha = PVR_ALPHA_ENABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.blend.src = PVR_BLEND_SRCALPHA;
    context.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(&asset->header, &context);
    return 0;
}

int dotr_campaign_sparks_activate(const dotr_campaign_sparks_t *asset) {
    if(!asset || !asset->surface.vram)
        return -EINVAL;
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    return pvr_set_pal_entries(asset->bank * 256, asset->palette, 256) < 0 ? -errno : 0;
}

void dotr_campaign_sparks_close(dotr_campaign_sparks_t *asset) {
    if(asset && asset->surface.vram)
        pvr_txr_surface_release(&asset->surface);
}

int dotr_campaign_spark_capture_begin(dotr_campaign_spark_capture_t *capture,
    const dotr_campaign_sparks_t *asset, void *packets, size_t capacity) {
    if(!capture || !asset || !asset->surface.vram || !packets ||
       (((uintptr_t)packets | capacity) & 31u) || capacity > UINTPTR_MAX - (uintptr_t)packets)
        return -EINVAL;
    if(active)
        return -EBUSY;
    if(capacity < sizeof(asset->header))
        return -ENOSPC;
    uint8_t *end = (uint8_t *)packets + capacity;
    *capture = (dotr_campaign_spark_capture_t){
        .asset = asset, .end = end, .next = end, .remaining = capacity - sizeof(asset->header),
    };
    active = capture;
    return 0;
}

void dotr_campaign_c400_append_quad(const dotr_c400_quad_t *quad) {
    dotr_campaign_spark_capture_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!quad || quad->cell >= 8 || quad->opacity > 128) {
        capture->error = -EBADMSG;
        return;
    }
    if(!quad->opacity)
        return;

    const size_t bytes = 4 * sizeof(pvr_vertex_t);
    if(capture->remaining < bytes) {
        capture->error = -ENOSPC;
        return;
    }
    /* The original C400 prepends all its quads to one OT slot. Building
     * toward the front of the range preserves that translucent order. */
    capture->next -= bytes;
    capture->remaining -= bytes;
    const unsigned sx = (quad->cell & 3u) * 32, sy = (quad->cell >> 2) * 32;
    const uint32_t argb = ((quad->opacity * 255u + 64u) >> 7) << 24 |
                           0x00010101u * quad->brightness;
    pvr_vertex_t *vertices = (void *)capture->next;
    for(unsigned i = 0; i < 4; ++i) {
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = quad->x[i] + 320.0f, .y = quad->y[i] + 240.0f, .z = 0xfffff7 * 0x1p-24f,
            .u = (sx + (i & 1u ? 32 : 0)) * (1.0f / SPARK_WIDTH),
            .v = (sy + (i & 2u ? 32 : 0)) * (1.0f / SPARK_HEIGHT),
            .argb = argb,
        };
    }
}

int dotr_campaign_spark_capture_finish(dotr_campaign_spark_capture_t *capture, dotr_world_span_t *out) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    if(!out)
        return -EINVAL;
    if(capture->error)
        return capture->error;
    if(capture->end == capture->next) {
        *out = (dotr_world_span_t){0};
        return 0;
    }
    const pvr_poly_hdr_t *header = &capture->asset->header;
    capture->next -= sizeof(*header);
    memcpy(capture->next, header, sizeof(*header));
    *out = (dotr_world_span_t){capture->next, capture->end - capture->next};
    return 0;
}
