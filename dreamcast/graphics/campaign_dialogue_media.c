#include "campaign_dialogue_media.h"

#include <dc/pvr/pvr_txr.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { BANKS = 3 };
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef struct {
    dotr_model_extent_t range;
    uint16_t width, height, text_width, text_height;
} dialogue_plan_t;

#include "campaign_dialogue.inc"

typedef struct {
    pvr_txr_surface_t surface;
    pvr_poly_hdr_t header;
    unsigned message;
} page_t;

typedef struct {
    uint32_t id;
    unsigned page;
} frame_t;

typedef struct dotr_campaign_dialogue_state {
    dotr_model_reader_t reader;
    dotr_model_verify_t verify;
    void *scratch;
    page_t pages[BANKS];
    frame_t frames[BANKS];
    uint32_t palette[16], medium, transfer;
    unsigned bank, request;
    int failure;
    bool palette_ready, palette_active, read_lease, closing, cancelled;
} dialogue_state_t;

_Static_assert(sizeof(dialogue_state_t) % 32u == 0, "dialogue allocation alignment");
_Static_assert(sizeof(pvr_vertex_t) == 32u && sizeof(pvr_poly_hdr_t) == 32u, "TA packet ABI");

static const dialogue_plan_t *find(unsigned message) {
    return message >= FIRST_PAGE && message - FIRST_PAGE < COUNT(dialogue_plan)
           ? &dialogue_plan[message - FIRST_PAGE] : NULL;
}

int dotr_campaign_dialogue_measure(unsigned message, unsigned *width, unsigned *height) {
    if(!width || !height)
        return -EINVAL;
    const dialogue_plan_t *plan = find(message);
    if(!plan)
        return -ENOENT;
    *width = plan->text_width;
    *height = plan->text_height;
    return 0;
}

int dotr_campaign_dialogue_begin(dotr_campaign_dialogue_media_t *owner, uint32_t medium,
    unsigned bank, void *scratch, size_t capacity, dotr_model_verify_t verify) {
    if(!owner || !medium || bank >= 64 || !scratch || ((uintptr_t)scratch & 31u) ||
       capacity < DOTR_MODEL_READ_BYTES || !verify)
        return -EINVAL;
    if(owner->state)
        return -EBUSY;
    dialogue_state_t *state = aligned_alloc(32, sizeof(*state));
    if(!state)
        return -ENOMEM;
    memset(state, 0, sizeof(*state));
    state->verify = verify;
    state->scratch = scratch;
    state->medium = medium;
    state->bank = bank;
    owner->state = state;
    return 0;
}

static int upload(dialogue_state_t *state, page_t *page, const dialogue_plan_t *plan,
                  const void *data, size_t bytes) {
    pvr_txr_surface_release(&page->surface);
    page->message = 0;
    if(pvr_txr_surface_alloc(&page->surface, plan->width, plan->height,
          PVR_TXR_SURFACE_PAL4BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    if(pvr_txr_surface_upload(&page->surface, data, bytes, PVR_TXR_TRANSFER_CPU) < 0)
        return errno ? -errno : -EIO;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY,
                    pvr_txr_surface_pvr_format(&page->surface) | PVR_TXRFMT_4BPP_PAL(state->bank),
                    plan->width, plan->height, page->surface.vram, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    /* A zero text sample fails the original alpha test before depth write.
     * An ordered text layer uses no depth writes to retain that coverage. */
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&page->header, &context);
    return 0;
}

static int transfer(dialogue_state_t *state, unsigned message, page_t *page) {
    const dialogue_plan_t *plan = find(message);
    const dotr_model_extent_t *extent = plan ? &plan->range : &palette_range;
    if(state->transfer && state->request != message)
        return -EBUSY;
    if(!state->transfer) {
        int status = dotr_model_begin(&state->reader, "UI/CAMDIAL.AFS", package_bytes, extent,
            state->scratch, DOTR_MODEL_READ_BYTES, state->verify, &state->transfer);
        if(status < 0)
            return status;
        state->request = message;
    }
    int status = dotr_model_poll(&state->reader, state->transfer);
    if(status)
        return status;

    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&state->reader, state->transfer, &data, &bytes);
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    state->read_lease = true;
    if(page)
        status = upload(state, page, plan, data, bytes);
    else
        memcpy(state->palette, data, sizeof(state->palette));
    const int release = dotr_model_release(&state->reader, state->transfer);
    if(release < 0)
        return release == -EAGAIN ? -EIO : release;
    state->read_lease = false;
    state->transfer = 0;
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    if(page)
        page->message = message;
    else
        state->palette_ready = true;
    return 0;
}

static bool in_use(const dialogue_state_t *state, unsigned page) {
    for(unsigned i = 0; i < BANKS; ++i)
        if(state->frames[i].id && state->frames[i].page == page)
            return true;
    return false;
}

static int prepare(dialogue_state_t *state, unsigned message, unsigned *index) {
    int status;
    if(!state->palette_ready) {
        status = transfer(state, 0, NULL);
        if(status < 0)
            return status;
    }
    unsigned replace = BANKS;
    for(unsigned i = 0; i < BANKS; ++i) {
        if(state->pages[i].message == message) {
            *index = i;
            return 0;
        }
        if(!in_use(state, i) && (replace == BANKS || !state->pages[i].message))
            replace = i;
    }
    if(replace == BANKS)
        return -ENOSPC;
    status = transfer(state, message, &state->pages[replace]);
    if(status == 0)
        *index = replace;
    return status;
}

int dotr_campaign_dialogue_acquire(dotr_campaign_dialogue_media_t *owner, uint32_t medium,
    const dotr_campaign_dialogue_frame_t *frame, uint32_t *lease) {
    if(!owner || !frame || !lease || frame->count > COUNT(frame->quads))
        return -EINVAL;
    dialogue_state_t *state = owner->state;
    if(!state || state->closing)
        return -ENOENT;
    if(state->medium != medium)
        return -ESTALE;
    if(state->failure)
        return state->failure;
    if(!frame->count) {
        *lease = 0;
        return 0;
    }
    if(!find(frame->message))
        return -ENOENT;
    if(owner->last_lease == UINT32_MAX)
        return -EOVERFLOW;
    unsigned bank = 0;
    while(bank < BANKS && state->frames[bank].id)
        ++bank;
    if(bank == BANKS)
        return -ENOSPC;
    unsigned index = 0;
    int status = prepare(state, frame->message, &index);
    if(status < 0) {
        if(status != -EAGAIN && status != -EBUSY)
            state->failure = status;
        return status;
    }
    *lease = ++owner->last_lease;
    state->frames[bank] = (frame_t){*lease, index};
    return 0;
}

static frame_t *find_lease(const dotr_campaign_dialogue_media_t *owner, uint32_t lease) {
    dialogue_state_t *state = owner ? owner->state : NULL;
    if(state && lease) {
        for(unsigned i = 0; i < BANKS; ++i)
            if(state->frames[i].id == lease)
                return &state->frames[i];
    }
    return NULL;
}

int dotr_campaign_dialogue_append(const dotr_campaign_dialogue_media_t *owner,
    uint32_t lease, const dotr_campaign_dialogue_frame_t *frame, dotr_field_packet_buffer_t *ordered) {
    if(!frame || !ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
       (((uintptr_t)ordered->packets | ordered->bytes) & 31u) || frame->count > COUNT(frame->quads))
        return -EINVAL;
    if(!frame->count)
        return lease ? -EINVAL : 0;
    const frame_t *ref = find_lease(owner, lease);
    if(!ref)
        return -ESTALE;
    const page_t *page = &owner->state->pages[ref->page];
    if(page->message != frame->message)
        return -ESTALE;
    const dialogue_plan_t *plan = find(page->message);
    const size_t bytes = sizeof(pvr_poly_hdr_t) + frame->count * 4 * sizeof(pvr_vertex_t);
    if(bytes > ordered->capacity - ordered->bytes)
        return -ENOSPC;
    uint8_t *dest = (uint8_t *)ordered->packets + ordered->bytes;
    pvr_vertex_t *vertices = (void *)(dest + sizeof(pvr_poly_hdr_t));
    for(unsigned q = 0; q < frame->count; ++q) {
        const dotr_campaign_dialogue_quad_t *quad = &frame->quads[q];
        if(!quad->rows || quad->first_row + quad->rows > plan->text_height)
            return -EINVAL;
        for(unsigned i = 0; i < 4; ++i) {
            const bool right = i & 1u, bottom = i & 2u;
            const unsigned a = quad->opacity[i];
            if(a > 128)
                return -EINVAL;
            vertices[q * 4 + i] = (pvr_vertex_t){
                .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = quad->x + (right ? plan->text_width : 0),
                .y = quad->y + 16 + (bottom ? quad->rows : 0),
                .z = 0xfffffb * 0x1p-24f,
                .u = (right ? plan->text_width : 0) / (float)plan->width,
                .v = (quad->first_row + (bottom ? quad->rows : 0)) / (float)plan->height,
                .argb = (((a * 255 + 64) >> 7) << 24) | 0xffffffu,
            };
        }
    }
    memcpy(dest, &page->header, sizeof(page->header));
    ordered->bytes += bytes;
    return 0;
}

int dotr_campaign_dialogue_activate(const dotr_campaign_dialogue_media_t *owner, uint32_t lease) {
    if(!find_lease(owner, lease))
        return -ESTALE;
    dialogue_state_t *state = owner->state;
    if(state->palette_active)
        return 0;
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    if(pvr_set_pal_entries(state->bank * 16, state->palette, 16) < 0)
        return errno ? -errno : -EIO;
    state->palette_active = true;
    return 0;
}

int dotr_campaign_dialogue_release(dotr_campaign_dialogue_media_t *owner, uint32_t lease) {
    frame_t *frame = find_lease(owner, lease);
    if(!frame)
        return -ESTALE;
    frame->id = 0;
    return 0;
}

static int drain(dialogue_state_t *state) {
    if(!state->transfer)
        return 0;
    if(state->read_lease)
        return dotr_model_release(&state->reader, state->transfer);
    if(!state->cancelled) {
        const int status = dotr_model_cancel(&state->reader, state->transfer);
        if(status < 0 && status != -EALREADY)
            return status;
        state->cancelled = true;
    }
    const int status = dotr_model_discard(&state->reader, state->transfer);
    return status == -EBUSY ? -EAGAIN : status;
}

int dotr_campaign_dialogue_close(dotr_campaign_dialogue_media_t *owner) {
    if(!owner)
        return -EINVAL;
    dialogue_state_t *state = owner->state;
    if(!state)
        return 0;
    state->closing = true;
    const int status = drain(state);
    if(status < 0)
        return status;
    state->transfer = 0;
    for(unsigned i = 0; i < BANKS; ++i)
        if(state->frames[i].id)
            return -EAGAIN;
    for(unsigned i = 0; i < BANKS; ++i)
        pvr_txr_surface_release(&state->pages[i].surface);
    free(state);
    owner->state = NULL;
    return 0;
}
