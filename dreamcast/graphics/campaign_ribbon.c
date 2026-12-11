#include "campaign_ribbon.h"

#include <errno.h>
#include <math.h>
#include <string.h>

enum { RIBBON_WIDTH = 128, RIBBON_TEXELS = RIBBON_WIDTH * RIBBON_WIDTH };

_Static_assert(sizeof(pvr_poly_hdr_t) == 32 && sizeof(pvr_vertex_t) == 32, "TA packet ABI");
_Static_assert(sizeof(dotr_c401_ribbon_quad_t) == 36, "fixed member quad ABI");

static dotr_campaign_ribbon_capture_t *active;

static void compile_additive(pvr_poly_hdr_t *header, pvr_poly_cxt_t *context, unsigned source) {
    context->gen.culling = PVR_CULLING_NONE;
    context->gen.alpha = PVR_ALPHA_ENABLE;
    context->depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context->depth.write = PVR_DEPTHWRITE_DISABLE;
    context->blend.src = source;
    context->blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(header, context);
}

int dotr_campaign_ribbon_open(dotr_campaign_ribbon_t *asset, const void *payload,
                              size_t bytes, unsigned palette_bank) {
    if(!asset || !payload || bytes != DOTR_CAMPAIGN_RIBBON_BYTES || palette_bank >= 4 ||
       ((uintptr_t)payload & 31u))
        return -EINVAL;
    if(asset->surface.vram)
        return -EBUSY;
    if(pvr_txr_surface_alloc(&asset->surface, RIBBON_WIDTH, RIBBON_WIDTH,
            PVR_TXR_SURFACE_PAL8BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return -errno;
    if(pvr_txr_surface_upload(&asset->surface, payload, RIBBON_TEXELS, PVR_TXR_TRANSFER_DMA) < 0) {
        const int status = -errno;
        pvr_txr_surface_release(&asset->surface);
        return status;
    }
    return dotr_campaign_ribbon_bind_palette(asset, (const uint8_t *)payload + RIBBON_TEXELS,
                                               sizeof(asset->palette), palette_bank);
}

int dotr_campaign_ribbon_bind_palette(dotr_campaign_ribbon_t *asset, const void *palette,
                                        size_t bytes, unsigned palette_bank) {
    if(!asset || !palette || bytes != sizeof(asset->palette) || palette_bank >= 4 ||
       !asset->surface.vram || asset->surface.width != 128 || asset->surface.height != 128 ||
       asset->surface.format != PVR_TXR_SURFACE_PAL8BPP ||
       asset->surface.layout != PVR_TXR_SURFACE_TWIDDLED || asset->surface.mipmapped)
        return -EINVAL;
    memcpy(asset->palette, palette, bytes);
    asset->bank = palette_bank;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY,
                    pvr_txr_surface_pvr_format(&asset->surface) | PVR_TXRFMT_8BPP_PAL(palette_bank),
                    RIBBON_WIDTH, RIBBON_WIDTH, asset->surface.vram, PVR_FILTER_BILINEAR);
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    compile_additive(&asset->ribbon_header, &context, PVR_BLEND_SRCALPHA);
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    compile_additive(&asset->flash_header, &context, PVR_BLEND_ONE);
    return 0;
}

int dotr_campaign_ribbon_activate(const dotr_campaign_ribbon_t *asset) {
    if(!asset || !asset->surface.vram)
        return -EINVAL;
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    return pvr_set_pal_entries(asset->bank * 256, asset->palette, 256) < 0 ? -errno : 0;
}

void dotr_campaign_ribbon_close(dotr_campaign_ribbon_t *asset) {
    if(asset && asset->surface.vram)
        pvr_txr_surface_release(&asset->surface);
}

int dotr_campaign_ribbon_begin(dotr_campaign_ribbon_capture_t *capture,
    const dotr_campaign_ribbon_t *asset, void *packets, size_t capacity,
    float gs_origin_x, float gs_origin_y) {
    if(!capture || !asset || !asset->surface.vram || !packets ||
       (((uintptr_t)packets | capacity) & 31u) || capacity > UINTPTR_MAX - (uintptr_t)packets ||
       !isfinite(gs_origin_x) || !isfinite(gs_origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    *capture = (dotr_campaign_ribbon_capture_t){
        .asset = asset, .start = packets, .next = packets, .remaining = capacity,
        .origin_x = gs_origin_x, .origin_y = gs_origin_y - 16.0f,
        .last_ribbon = 32,
    };
    active = capture;
    return 0;
}

void dotr_campaign_c401_flash(unsigned gain) {
    if(!active || active->error)
        return;
    if(gain > 128 || active->flash_seen) {
        active->error = -EBADMSG;
        return;
    }
    active->flash_gain = gain;
    active->flash_seen = true;
}

static pvr_vertex_t *vertex_space(dotr_campaign_ribbon_capture_t *capture,
                                 const pvr_poly_hdr_t *header, unsigned count) {
    const size_t bytes = count * sizeof(pvr_vertex_t) + (header ? sizeof(*header) : 0);
    if(capture->remaining < bytes) {
        capture->error = -ENOSPC;
        return NULL;
    }
    if(header) {
        memcpy(capture->next, header, sizeof(*header));
        capture->next += sizeof(*header);
    }
    pvr_vertex_t *vertices = (void *)capture->next;
    capture->next += sizeof(*vertices) * count;
    capture->remaining -= bytes;
    return vertices;
}

void dotr_campaign_c401_ribbon(const dotr_c401_ribbon_quad_t *quad) {
    dotr_campaign_ribbon_capture_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!quad || quad->ribbon >= 32 || quad->edge >= 32 ||
       quad->alpha_start > 128 || quad->alpha_end > 128) {
        capture->error = -EBADMSG;
        return;
    }
    for(unsigned i = 0; i < 4; ++i) {
        if(!(quad->reciprocal_w[i] > 0.0f) || !isfinite(quad->reciprocal_w[i])) {
            capture->error = -EBADMSG;
            return;
        }
    }
    if(!quad->alpha_start && !quad->alpha_end)
        return;
    const unsigned row = (quad->ribbon + quad->edge) & 7u;
    const unsigned column = quad->ribbon & 3u;
    const bool extend = row && capture->last_ribbon == quad->ribbon &&
                        capture->next_edge == quad->edge;
    const pvr_poly_hdr_t *header = capture->start == capture->next
                                   ? &capture->asset->ribbon_header : NULL;
    const unsigned first = extend ? 2 : 0;
    pvr_vertex_t *vertices = vertex_space(capture, header, 4 - first);
    if(!vertices)
        return;
    if(extend)
        vertices[-1].flags = PVR_CMD_VERTEX;
    capture->last_ribbon = quad->ribbon;
    capture->next_edge = quad->edge + 1u;
    for(unsigned i = first; i < 4; ++i) {
        const unsigned alpha = i & 2u ? quad->alpha_end : quad->alpha_start;
        vertices[i - first] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = quad->x[i] * (1.0f / 16.0f) - capture->origin_x,
            .y = quad->y[i] * (1.0f / 16.0f) - capture->origin_y,
            .z = quad->reciprocal_w[i],
            .u = (column + (i & 1u)) * 0.25f,
            .v = (row + (i >> 1)) * 0.125f,
            .argb = (((alpha * 255 + 64) >> 7) << 24) | 0xffffffu,
        };
    }
}

int dotr_campaign_ribbon_finish(dotr_campaign_ribbon_capture_t *capture, dotr_world_span_t *out) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    if(!out)
        return -EINVAL;
    if(capture->error)
        return capture->error;
    /* The screen flash is inserted into the frontmost legacy bucket.
     * The ribbons all add nonnegative color with depth writes disabled. */
    if(capture->flash_gain) {
        pvr_vertex_t *vertices = vertex_space(capture, &capture->asset->flash_header, 4);
        if(!vertices)
            return capture->error;
        const unsigned gain = capture->flash_gain;
        const uint32_t color = 0xff000000u | (200 * gain / 128) << 16 |
                               (220 * gain / 128) << 8 | (255 * gain / 128);
        for(unsigned i = 0; i < 4; ++i) {
            vertices[i] = (pvr_vertex_t){
                .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = (i & 1u ? 2368.0f : 1728.0f) - capture->origin_x,
                .y = (i & 2u ? 2272.0f : 1824.0f) - capture->origin_y,
                .z = 0xfffff7 * 0x1p-24f,
                .argb = color,
            };
        }
    }
    *out = (dotr_world_span_t){capture->start, capture->next - capture->start};
    if(!out->bytes)
        out->packets = NULL;
    return 0;
}
