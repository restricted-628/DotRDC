#include "campaign_narration.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <string.h>

enum { HEIGHT = 256, SPLIT_V = 184 };
typedef struct { uint16_t width, x; uint8_t plate; } narration_surface_plan_t;
typedef struct { dotr_model_extent_t extent; uint32_t offset; uint8_t surface; } narration_read_plan_t;

#include "campaign_narration_ranges.inc"

#define COUNT(array) (sizeof(array) / sizeof(*(array)))
_Static_assert(COUNT(surfaces) == DOTR_NARRATION_SURFACES, "narration surface count");

typedef struct {
    const char *path;
    size_t bytes;
    const narration_surface_plan_t *surfaces;
    const narration_read_plan_t *reads;
    unsigned surface_count, read_count;
} media_plan_t;

static const media_plan_t narration = {
    "/cd/UI/CAMNARR.PVR", NARRATION_PACKAGE_BYTES, surfaces, reads, COUNT(surfaces), COUNT(reads),
};

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
#include "campaign_departure_ranges.inc"
_Static_assert(COUNT(departure_surfaces) == 2, "departure panel count");
static const media_plan_t departure = {
    "/cd/UI/CAMDEPT.PVR", DEPARTURE_PACKAGE_BYTES, departure_surfaces, departure_reads,
    COUNT(departure_surfaces), COUNT(departure_reads),
};
#endif

static int device_error(void) { return errno ? -errno : -EIO; }

static void bind(dotr_campaign_narration_t *owner, const media_plan_t *plan) {
    for(unsigned i = 0; i < plan->surface_count; ++i) {
        const pvr_txr_surface_t *surface = &owner->surfaces[i];
        pvr_poly_cxt_t context;
        pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface),
                         plan->surfaces[i].width, HEIGHT, surface->vram, PVR_FILTER_NONE);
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

#ifdef DOTR_NARRATION_BANK
#include "narration_bank.h"
_Static_assert(COUNT(narration_bank_assets) == COUNT(surfaces), "bank layout");

/* Bind the existing stable surfaces directly. A compiled header may be
   replayed until the world drops the last frame referencing these plates. */
static int reserve_plate(void *context, const ovl_bank_catalog_t *catalog,
                         const ovl_bank_asset_t *asset, void **cookie,
                         void **destination, size_t *capacity) {
    dotr_campaign_narration_t *owner = context;
    const unsigned i = asset->id - 1;
    if(catalog != &narration_bank || i >= COUNT(surfaces) ||
       asset->layout != surfaces[i].width || asset->span != asset->bytes ||
       asset->bytes != surfaces[i].width * HEIGHT * 2u || asset->compressed) {
        errno = EINVAL;
        return -1;
    }
    pvr_txr_surface_t *surface = &owner->surfaces[i];
    if(pvr_txr_surface_alloc(surface, surfaces[i].width, HEIGHT, PVR_TXR_SURFACE_ARGB1555,
                             PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return -1;
    *cookie = surface;
    *destination = surface->vram;
    *capacity = surface->byte_size;
    return 0;
}

static int reject_staging(void *context, void *cookie, size_t offset,
                          const void *src, size_t bytes) {
    (void)context; (void)cookie; (void)offset; (void)src; (void)bytes;
    errno = ENOTSUP;
    return -1;
}

static int verify_plate(void *context, void *cookie) {
    (void)context; (void)cookie;
    return 0; /* All headers are published together after bank verification. */
}

static int release_plate(void *context, void *cookie) {
    (void)context;
    pvr_txr_surface_release(cookie);
    return 0;
}

static int retire_plates(dotr_campaign_narration_t *owner) {
    if(owner->token.bank && ovl_bank_release(&owner->token) < 0)
        return device_error();
    if(owner->group.active && ovl_bank_deactivate(&owner->group) < 0)
        return device_error();
    if(owner->bank && ovl_bank_retire(&owner->bank) < 0)
        return errno == EBUSY ? -EAGAIN : device_error();
    return 0;
}

static int poll_plates(dotr_campaign_narration_t *owner) {
    if(!owner->bank) {
        const ovl_bank_options_t options = {
            .ram_limit = 1024, .verify_bytes = 32768, .timeout_ms = 3000,
            .textures = {owner, reserve_plate, reject_staging, verify_plate, release_plate},
        };
        if(ovl_bank_prepare_async(&owner->bank, narration.path, &narration_bank, &options) < 0)
            return device_error();
    }
    const int result = ovl_bank_poll(owner->bank);
    if(result <= 0)
        return result < 0 ? device_error() : 0;
    if(ovl_bank_activate(&owner->group, owner->bank) < 0 ||
       ovl_bank_acquire(&owner->group, &owner->token) < 0)
        return device_error();
    bind(owner, &narration);
    owner->next_read = narration.read_count;
    return 1;
}
#endif

#if !defined(DOTR_NARRATION_BANK) || defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
static int read_band(dotr_campaign_narration_t *owner, const media_plan_t *plan,
                     const narration_read_plan_t *read) {
    pvr_txr_surface_t *surface=&owner->surfaces[read->surface];
    if(!surface->vram) {
        if(read->offset) return -ENODATA;
        const unsigned width=plan->surfaces[read->surface].width;
        if(pvr_txr_surface_alloc(surface,width,HEIGHT,PVR_TXR_SURFACE_ARGB1555,
                                 PVR_TXR_SURFACE_TWIDDLED,false)<0)
            return device_error();
    }
#ifdef DOTR_SCENE_BANKS
    return dotr_ready_texture_whole(&owner->reader,plan->path,plan->bytes,
                                    &read->extent,surface,read->offset);
#else
    const dotr_model_extent_t *next = NULL;
    if(owner->next_read+1 < plan->read_count && read[1].surface == read->surface &&
       read[1].offset == read->offset + read->extent.stored_bytes)
        next = &read[1].extent;
    return dotr_ready_texture_band(&owner->reader,plan->path,plan->bytes,
                                   &read->extent,surface,read->offset,next);
#endif
}

#endif

static int cancel_read(dotr_campaign_narration_t *owner) {
    if(!owner->reader.request)
        return 0;
    dotr_vram_read_cancel(&owner->reader);
    return dotr_vram_read_poll(&owner->reader,NULL)==-EAGAIN ? -EAGAIN : 0;
}

#if !defined(DOTR_NARRATION_BANK) || defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
static int poll(dotr_campaign_narration_t *owner, const media_plan_t *plan, uint32_t medium) {
    if(!owner || !medium)
        return -EINVAL;
    if(!owner->medium)
        owner->medium=medium;
    if(owner->medium!=medium) {
        const int status=cancel_read(owner);
        return status<0 ? status : -ESTALE;
    }
    if(owner->failure || owner->next_read>=plan->read_count)
        return owner->failure;
    const int status=read_band(owner,plan,&plan->reads[owner->next_read]);
    if(status<0)
        return status==-EAGAIN ? status : (owner->failure=status);
    if(++owner->next_read<plan->read_count)
        return -EAGAIN;
    bind(owner,plan);
    return 0;
}
#endif

int dotr_campaign_narration_poll(dotr_campaign_narration_t *owner, uint32_t medium) {
#ifdef DOTR_NARRATION_BANK
    if(!owner || !medium)
        return -EINVAL;
    if(owner->medium && owner->medium != medium) {
        /* The world still owns a published token through frame retirement. */
        if(owner->token.bank)
            return -ESTALE;
        owner->failure = -ESTALE;
        const int status = retire_plates(owner);
        return status < 0 ? status : -ESTALE;
    }
    owner->medium = medium;
    if(owner->failure || owner->token.bank)
        return owner->failure;
    const int status = poll_plates(owner);
    if(status < 0)
        return owner->failure = status == -EAGAIN ? -EBUSY : status;
    return status ? 0 : -EAGAIN;
#else
    return poll(owner,&narration,medium);
#endif
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
/* The first four bands are the 256x256 left portrait. Keep the same
   owner and continue through the 512x256 right portrait only on demand. */
enum { LEFT_BANDS = 4 };
_Static_assert(COUNT(departure_reads) == LEFT_BANDS * 3, "campaign portrait layout");

int dotr_campaign_departure_panels_poll(dotr_campaign_narration_t *owner, uint32_t medium, bool right) {
    media_plan_t plan = departure;
    if(!right) {
        plan.surface_count = 1;
        plan.read_count = LEFT_BANDS;
    }
    return poll(owner, &plan, medium);
}
#endif

int dotr_campaign_narration_close(dotr_campaign_narration_t *owner) {
#ifdef DOTR_NARRATION_BANK
    if(owner->bank) {
        const int status = retire_plates(owner);
        if(status < 0)
            return status;
        *owner = (dotr_campaign_narration_t){0};
        return 0;
    }
#endif
    const int status=cancel_read(owner);
    if(status<0)
        return status;
    for(unsigned i=0; i<COUNT(surfaces); ++i)
        pvr_txr_surface_release(&owner->surfaces[i]);
    *owner=(dotr_campaign_narration_t){0};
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

static int append_quad(const pvr_poly_hdr_t *header, const pvr_vertex_t vertices[4],
                       dotr_field_packet_buffer_t *ui) {
    const size_t length = sizeof(*header) + 4 * sizeof(*vertices);
    if(length > ui->capacity - ui->bytes)
        return -ENOSPC;
    uint8_t *packets = (uint8_t *)ui->packets + ui->bytes;
    memcpy(packets, header, sizeof(*header));
    memcpy(packets + sizeof(*header), vertices, 4 * sizeof(*vertices));
    ui->bytes += length;
    return 0;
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
    return append_quad(&owner->headers[surface], vertices, ui);
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
int dotr_campaign_departure_panels_append(const dotr_campaign_narration_t *owner, uint32_t medium,
                                          const dotr_campaign_opening_after_t *after,
                                          dotr_field_packet_buffer_t *ui) {
    if(!after->draw_portraits || !after->portrait_zoom)
        return 0;
    const bool right = after->portrait_zoom < 0;
    if(owner->medium != medium || owner->failure ||
       owner->next_read < (right ? departure.read_count : LEFT_BANDS))
        return -ENODATA;
    if(!ui->packets || ui->bytes > ui->capacity || (((uintptr_t)ui->packets | ui->bytes) & 31u))
        return -EINVAL;

    /* At positive zoom only the left picture intersects the viewport.
     * At negative zoom only the right picture can enter. */
    const unsigned width = departure.surfaces[right].width;
    const int x = right ? 640 + 576 * after->portrait_zoom / 100
                        : -256 + 448 * after->portrait_zoom / 100;
    const unsigned alpha = right ? 128 : after->left_portrait_alpha;
    if(!alpha)
        return 0;
    const unsigned opacity = (alpha * 255 + 64) / 128;
    _Alignas(32) pvr_vertex_t vertices[4];
    for(unsigned i = 0; i < 4; ++i) {
        vertices[i] = (pvr_vertex_t) {
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = (i & 1) ? x + (int)width : x,
            .y = (i & 2) ? 116 + HEIGHT : 116,
            .z = 0xfffff8 * 0x1p-24f,
            .u = ((i & 1 ? width : 0) + 0.5f) / width,
            .v = ((i & 2 ? HEIGHT : 0) + 0.5f) / HEIGHT,
            .argb = (opacity << 24) | 0x00ffffff,
        };
    }
    return append_quad(&owner->headers[right], vertices, ui);
}
#endif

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
