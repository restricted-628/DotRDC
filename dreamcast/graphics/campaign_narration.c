#include "campaign_narration.h"

#include <errno.h>
#include <string.h>

enum { HEIGHT = 256, SPLIT_V = 184 };
typedef struct { uint16_t width, x; uint8_t plate; } narration_surface_plan_t;
typedef struct { dotr_model_extent_t extent; uint32_t offset; uint8_t surface; } narration_read_plan_t;

#include "campaign_narration_ranges.inc"

#define COUNT(array) (sizeof(array) / sizeof(*(array)))
_Static_assert(COUNT(surfaces) == DOTR_NARRATION_SURFACES, "narration surface count");

static int device_error(void) { return errno ? -errno : -EIO; }

static int upload(dotr_campaign_narration_t *owner, const narration_read_plan_t *read,
                  const void *data, size_t bytes) {
    pvr_txr_surface_t *surface = &owner->surfaces[read->surface];
    if(!read->offset) {
        const unsigned width = surfaces[read->surface].width;
        if(pvr_txr_surface_alloc(surface, width, HEIGHT, PVR_TXR_SURFACE_ARGB1555,
                                 PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return device_error();
    }
    return pvr_txr_surface_upload_part(surface, read->offset, data, bytes,
                                       PVR_TXR_TRANSFER_CPU) < 0 ? device_error() : 0;
}

static void bind(dotr_campaign_narration_t *owner) {
    for(unsigned i = 0; i < COUNT(surfaces); ++i) {
        const pvr_txr_surface_t *surface = &owner->surfaces[i];
        pvr_poly_cxt_t context;
        pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface),
                         surfaces[i].width, HEIGHT, surface->vram, PVR_FILTER_NONE);
        context.gen.culling = PVR_CULLING_NONE;
        context.gen.alpha = PVR_ALPHA_ENABLE;
        context.gen.fog_type = PVR_FOG_DISABLE;
        context.depth.comparison = PVR_DEPTHCMP_ALWAYS;
        context.depth.write = PVR_DEPTHWRITE_DISABLE;
        context.txr.alpha = PVR_TXRALPHA_ENABLE;
        context.txr.env = PVR_TXRENV_MODULATEALPHA;
        context.txr.uv_clamp = PVR_UVCLAMP_UV;
        context.blend.src = PVR_BLEND_SRCALPHA;
        context.blend.dst = PVR_BLEND_INVSRCALPHA;
        pvr_poly_compile(&owner->headers[i], &context);
    }
}

static int read_band(dotr_campaign_narration_t *owner, const narration_read_plan_t *read,
                     void *scratch, dotr_model_verify_t verify) {
    if(!owner->generation) {
        const int status = dotr_model_begin(&owner->reader, "UI/CAMNARR.PVR", NARRATION_PACKAGE_BYTES,
            &read->extent, scratch, DOTR_MODEL_READ_BYTES, verify, &owner->generation);
        if(status < 0)
            return status;
    }
    int status = dotr_model_poll(&owner->reader, owner->generation);
    if(status < 0)
        return status;
    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&owner->reader, owner->generation, &data, &bytes);
    if(status < 0)
        return status;
    owner->acquired = true;
    status = upload(owner, read, data, bytes);
    const int released = dotr_model_release(&owner->reader, owner->generation);
    if(released < 0)
        return released == -EAGAIN ? -EIO : released;
    owner->acquired = false;
    owner->generation = 0;
    return status == -EAGAIN ? -EIO : status;
}

int dotr_campaign_narration_poll(dotr_campaign_narration_t *owner, uint32_t medium,
                                 void *scratch, dotr_model_verify_t verify) {
    if(!owner || !medium || !scratch || ((uintptr_t)scratch & 31u) || !verify)
        return -EINVAL;
    if(!owner->medium)
        owner->medium = medium;
    if(owner->medium != medium)
        return -ESTALE;
    if(owner->failure || owner->next_read == COUNT(reads))
        return owner->failure;
    const int status = read_band(owner, &reads[owner->next_read], scratch, verify);
    if(status < 0)
        return status == -EAGAIN ? status : (owner->failure = status);
    if(++owner->next_read < COUNT(reads))
        return -EAGAIN;
    bind(owner);
    return 0;
}

int dotr_campaign_narration_close(dotr_campaign_narration_t *owner) {
    if(owner->generation) {
        int status;
        if(owner->acquired) {
            status = dotr_model_release(&owner->reader, owner->generation);
        } else {
            if(!owner->cancel_requested) {
                status = dotr_model_cancel(&owner->reader, owner->generation);
                if(status < 0 && status != -EALREADY)
                    return status;
                owner->cancel_requested = true;
            }
            status = dotr_model_discard(&owner->reader, owner->generation);
        }
        if(status < 0)
            return status == -EBUSY ? -EAGAIN : status;
    }
    for(unsigned i = 0; i < COUNT(surfaces); ++i)
        pvr_txr_surface_release(&owner->surfaces[i]);
    *owner = (dotr_campaign_narration_t){0};
    return 0;
}

typedef struct {
    int x, y;
} narration_position_t;

static narration_position_t position(unsigned plate, int tick) {
    switch(plate) {
    case 0: return (narration_position_t){640 - tick * 512 / 100, tick * 300 / 100 - 200};
    case 1: return (narration_position_t){tick * 448 / 100 - 256, tick * 200 / 100 - 100};
    case 2: return (narration_position_t){640 - tick * 448 / 100, 300 - tick * 200 / 100};
    case 3: return (narration_position_t){64, 100};
    default: return (narration_position_t){tick * 448 / 100 - 256, 300 - tick * 200 / 100};
    }
}

static int append_band(const dotr_campaign_narration_t *owner, unsigned surface,
                       unsigned band, int tick, dotr_field_packet_buffer_t *ui) {
    const narration_surface_plan_t *plan = &surfaces[surface];
    const narration_position_t origin = position(plan->plate, tick);
    const int v0 = band ? SPLIT_V : 0, v1 = band ? HEIGHT : SPLIT_V;
    int x0 = origin.x + plan->x, x1 = x0 + plan->width;
    int y0 = origin.y + v0, y1 = origin.y + v1;
    unsigned alpha = 64;
    if(plan->plate == 3) {
        x0 = origin.x + 256 - tick * 256 / 100;
        x1 = origin.x + 256 + tick * 256 / 100;
        y0 = origin.y + 128 + tick * (v0 - 128) / 100;
        y1 = origin.y + 128 + tick * (v1 - 128) / 100;
        if(tick > 100)
            alpha -= (tick - 100) * 64 / 100;
    }
    if(x0 == x1 || y0 == y1 || !alpha)
        return 0;

    _Alignas(32) pvr_vertex_t vertices[4];
    const size_t length = sizeof(pvr_poly_hdr_t) + sizeof(vertices);
    if(length > ui->capacity - ui->bytes)
        return -ENOSPC;
    const unsigned opacity = (alpha * 255 + 64) / 128;
    for(unsigned i = 0; i < 4; ++i) {
        const bool right = i & 1, bottom = i & 2;
        const unsigned a = band && bottom ? 0 : opacity;
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = right ? x1 : x0, .y = (bottom ? y1 : y0) + 16,
            .z = 0xfffff8 * 0x1p-24f,
            .u = ((right ? plan->width : 0) + 0.5f) / plan->width,
            .v = ((bottom ? v1 : v0) + 0.5f) * 0x1p-8f,
            .argb = (a << 24) | 0x00ffffff,
        };
    }
    uint8_t *packets = (uint8_t *)ui->packets + ui->bytes;
    memcpy(packets, &owner->headers[surface], sizeof(pvr_poly_hdr_t));
    memcpy(packets + sizeof(pvr_poly_hdr_t), vertices, sizeof(vertices));
    ui->bytes += length;
    return 0;
}

int dotr_campaign_narration_append(const dotr_campaign_narration_t *owner, uint32_t medium,
                                   const dotr_campaign_narration_frame_t *frame,
                                   dotr_field_packet_buffer_t *ui) {
    if(!frame->visible)
        return 0;
    if(owner->medium != medium || owner->next_read != COUNT(reads))
        return -ENODATA;
    if(!ui->packets || ui->bytes > ui->capacity || (((uintptr_t)ui->packets | ui->bytes) & 31u))
        return -EINVAL;
    dotr_field_packet_buffer_t result = *ui;
    for(unsigned i = 0; i < DOTR_NARRATION_PLATES; ++i) {
        const int tick = frame->tick[i];
        if(tick < 0 || tick > 200)
            return -ERANGE;
        for(unsigned band = 0; band < 2; ++band) {
            for(unsigned surface = 0; surface < COUNT(surfaces); ++surface) {
                if(surfaces[surface].plate != i)
                    continue;
                const int status = append_band(owner, surface, band, tick, &result);
                if(status < 0)
                    return status;
            }
        }
    }
    *ui = result;
    return 0;
}
