#include "campaign_dialogue_media.h"
#include "ready_texture_read.h"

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
    uint16_t message;
    dialogue_plan_t texture;
} post_dialogue_plan_t;

typedef struct {
    uint16_t message, lines, name_line, first_word, fixed_width[3];
    const uint16_t *tokens;
    size_t count;
} live_dialogue_plan_t;

#include "campaign_postname.inc"

enum { LIVE_GLYPHS_PER_LINE = 53, LIVE_FULL_NAME = 0x8000, LIVE_NAME_WITH_INITIAL = 0x8001 };

typedef struct {
    uint16_t words[3][LIVE_GLYPHS_PER_LINE];
    unsigned used[3];
    dialogue_plan_t texture;
} live_layout_t;

typedef struct {
    pvr_txr_surface_t surface;
    pvr_ptr_t backing;
    pvr_poly_hdr_t header;
    unsigned message;
    uint16_t player_name[DOTR_DIALOGUE_NAME_WORDS];
    uint16_t width, height, text_width, text_height;
} page_t;

typedef struct {
    uint32_t id;
    unsigned page;
} frame_t;

typedef struct dotr_campaign_dialogue_state {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    dotr_model_verify_t verify;
    void *scratch;
    page_t pages[BANKS];
    frame_t frames[BANKS];
    uint32_t palette[16], medium, transfer;
    unsigned bank, request, target;
    int failure;
    bool palette_ready, palette_active, read_lease, closing, cancelled;
} dialogue_state_t;

_Static_assert(sizeof(dialogue_state_t) % 32u == 0, "dialogue allocation alignment");
_Static_assert(sizeof(pvr_vertex_t) == 32u && sizeof(pvr_poly_hdr_t) == 32u, "TA packet ABI");

static const dialogue_plan_t *find(unsigned message, bool *postname) {
    *postname = false;
    if (message >= FIRST_PAGE && message - FIRST_PAGE < COUNT(dialogue_plan))
        return &dialogue_plan[message - FIRST_PAGE];
    unsigned lo = 0, hi = COUNT(post_plan);
    while (lo < hi) {
        const unsigned mid = lo + (hi - lo) / 2;
        if (post_plan[mid].message < message)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo == COUNT(post_plan) || post_plan[lo].message != message)
        return NULL;
    *postname = true;
    return &post_plan[lo].texture;
}

static const dialogue_plan_t *find_label(unsigned message) {
    bool postname;
    return message < FIRST_PAGE ? find(message, &postname) : NULL;
}

int dotr_campaign_label_shape(unsigned message, dotr_campaign_label_shape_t *shape) {
    if (!shape)
        return -EINVAL;
    const dialogue_plan_t *plan = find_label(message);
    if (!plan)
        return -ENOENT;
    *shape = (dotr_campaign_label_shape_t){plan->width, plan->height, plan->text_width, plan->text_height};
    return 0;
}

int dotr_campaign_label_read(dotr_vram_read_t *read, unsigned message,
                             pvr_txr_surface_t *surface, pvr_ptr_t *backing) {
    const dialogue_plan_t *plan = find_label(message);
    if(!plan)
        return -ENOENT;
    if(!surface->vram) {
        const int status = dotr_ready_texture_alloc(surface, backing, plan->width, plan->height,
                                                    PVR_TXR_SURFACE_PAL4BPP, &plan->range);
        if(status < 0)
            return status;
    }
    return dotr_ready_texture_step(read, "/cd/UI/POSTDIAL.AFS", POST_BYTES, &plan->range, surface, 0);
}

static const live_dialogue_plan_t *find_live(unsigned message) {
    for (unsigned i = 0; i < COUNT(live_plan); ++i)
        if (live_plan[i].message == message)
            return &live_plan[i];
    return NULL;
}

static unsigned advance(unsigned token) {
    return token & 0x2000 ? 12 : 22;
}

static int measure_live(const live_dialogue_plan_t *plan, const uint16_t *name, dialogue_plan_t *texture) {
    unsigned name_width = 0;
    for (unsigned i = plan->first_word; i < DOTR_DIALOGUE_NAME_WORDS; ++i) {
        const unsigned word = name[i], glyph = word & 0x1fffu;
        if (!glyph || glyph >= 369 || (word & 0x4000u))
            return -EBADMSG;
        name_width += advance(word);
        if (word & 0x8000u)
            break;
    }

    unsigned max_width = 0;
    for (unsigned i = 0; i < plan->lines; ++i) {
        const unsigned width = plan->fixed_width[i] + (i == plan->name_line ? name_width : 0);
        if (width > max_width)
            max_width = width;
    }
    unsigned tex_width = 16, tex_height = 16, height = plan->lines * 22;
    while (tex_width < max_width)
        tex_width *= 2;
    while (tex_height < height)
        tex_height *= 2;
    if (tex_width > 1024 || tex_width * tex_height / 2 > 2 * DOTR_MODEL_READ_BYTES)
        return -ENOSPC;
    texture->width = tex_width;
    texture->height = tex_height;
    texture->text_width = max_width;
    texture->text_height = height;
    return 0;
}

static int layout_insert(live_layout_t *layout, unsigned row, unsigned token) {
    if (row >= COUNT(layout->words) || layout->used[row] == LIVE_GLYPHS_PER_LINE)
        return -EBADMSG;
    layout->words[row][layout->used[row]++] = token;
    return 0;
}

static int compile_live(const live_dialogue_plan_t *plan, const uint16_t *name, live_layout_t *layout) {
    *layout = (live_layout_t){0};
    int status = measure_live(plan, name, &layout->texture);
    if (status < 0)
        return status;
    unsigned row = 0;
    for (size_t i = 0; i < plan->count; ++i) {
        const unsigned word = plan->tokens[i];
        if (!word) {
            ++row;
        } else if (word == LIVE_FULL_NAME || word == LIVE_NAME_WITH_INITIAL) {
            for (unsigned n = plan->first_word; n < DOTR_DIALOGUE_NAME_WORDS; ++n) {
                status = layout_insert(layout, row, name[n]);
                if (status < 0)
                    return status;
                if (name[n] & 0x8000u)
                    break;
            }
        } else {
            status = layout_insert(layout, row, word);
            if (status < 0)
                return status;
        }
    }
    return row == plan->lines ? 0 : -EBADMSG;
}

static unsigned spread_bits(unsigned v) {
    v = (v | v << 8) & 0x00ff00ff;
    v = (v | v << 4) & 0x0f0f0f0f;
    v = (v | v << 2) & 0x33333333;
    return (v | v << 1) & 0x55555555;
}

static void raster_live(const live_layout_t *layout, uint8_t *dst, unsigned start, unsigned count) {
    extern const uint8_t gSzMsgImage[];
    const unsigned width = layout->texture.width, height = layout->texture.height;
    const unsigned side = width < height ? width : height;
    const unsigned limit = start + count;
    memset(dst, 0, count);
    for (unsigned row = 0; row < layout->texture.text_height / 22; ++row) {
        unsigned left = 0;
        for (unsigned i = 0; i < layout->used[row]; ++i) {
            const unsigned word = layout->words[row][i], span = advance(word);
            const uint8_t *glyph = gSzMsgImage + (word & 0x1fffu) * 242;
            for (unsigned y = 0; y < 22; ++y) {
                const unsigned scan = row * 22 + y;
                const unsigned v = spread_bits(scan & (side - 1));
                const unsigned block_y = scan / side;
                for (unsigned x = 0; x < span; ++x) {
                    const unsigned column = left + x;
                    const unsigned morton = (spread_bits(column & (side - 1)) << 1) | v;
                    const unsigned pixel = (column / side + block_y) * side * side + morton;
                    const unsigned address = pixel / 2;
                    if (address >= start && address < limit) {
                        const unsigned shade = (glyph[y * 11 + x / 2] >> ((x & 1) * 4)) & 15;
                        dst[address - start] |= shade << ((pixel & 1) * 4);
                    }
                }
            }
            left += span;
        }
    }
}

int dotr_campaign_dialogue_capture_page(dotr_campaign_dialogue_frame_t *frame, unsigned message,
                                        unsigned *width, unsigned *height) {
    extern const int32_t playerNameOffset;
    extern const uint16_t StringBlob[];
    if (!frame || !width || !height)
        return -EINVAL;
    bool postname;
    const dialogue_plan_t *plan = find(message, &postname);
    if (plan) {
        memset(frame->player_name, 0, sizeof(frame->player_name));
        *width = plan->text_width;
        *height = plan->text_height;
    } else {
        const live_dialogue_plan_t *dynamic = find_live(message);
        if (!dynamic)
            return -ENOENT;
        /* The matching symbol is the authenticated table entry for ID 2. */
        if (playerNameOffset != 2)
            return -EBADMSG;
        uint16_t name[DOTR_DIALOGUE_NAME_WORDS];
        memcpy(name, StringBlob + playerNameOffset, sizeof(name));
        dialogue_plan_t texture;
        const int status = measure_live(dynamic, name, &texture);
        if (status < 0)
            return status;
        memcpy(frame->player_name, name, sizeof(name));
        *width = texture.text_width;
        *height = texture.text_height;
    }
    frame->message = message;
    return 0;
}

int dotr_campaign_dialogue_measure(unsigned message, unsigned *width, unsigned *height) {
    dotr_campaign_dialogue_frame_t frame;
    return dotr_campaign_dialogue_capture_page(&frame, message, width, height);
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

static int reset_page(page_t *page, const dialogue_plan_t *plan) {
    dotr_ready_texture_release(&page->surface, &page->backing);
    page->message = 0;
    if(pvr_txr_surface_alloc(&page->surface, plan->width, plan->height,
          PVR_TXR_SURFACE_PAL4BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    return 0;
}

static void bind_page(const dialogue_state_t *state, page_t *page, const dialogue_plan_t *plan) {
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
    page->width = plan->width;
    page->height = plan->height;
    page->text_width = plan->text_width;
    page->text_height = plan->text_height;
}

static int upload_live(dialogue_state_t *state, page_t *page, const live_layout_t *layout) {
    const dialogue_plan_t *plan = &layout->texture;
    const int status = reset_page(page, plan);
    if (status < 0)
        return status;
    const unsigned bytes = plan->width * plan->height / 2u;
    for (unsigned offset = 0; offset < bytes; offset += DOTR_MODEL_READ_BYTES) {
        const unsigned remaining = bytes - offset;
        const unsigned count = remaining < DOTR_MODEL_READ_BYTES ? remaining : DOTR_MODEL_READ_BYTES;
        raster_live(layout, state->scratch, offset, count);
        if (pvr_txr_surface_upload_part(&page->surface, offset, state->scratch, count,
                                        PVR_TXR_TRANSFER_DMA) < 0)
            return errno ? -errno : -EIO;
    }
    bind_page(state, page, plan);
    return 0;
}

static int transfer_palette(dialogue_state_t *state) {
    if(!state->transfer) {
        const int status = dotr_model_begin(&state->reader, "UI/CAMDIAL.AFS",
            package_bytes, &palette_range, state->scratch, DOTR_MODEL_READ_BYTES, state->verify, &state->transfer);
        if(status < 0)
            return status;
    }
    int status = dotr_model_poll(&state->reader, state->transfer);
    if(status < 0)
        return status;
    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&state->reader, state->transfer, &data, &bytes);
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    state->read_lease = true;
    if(bytes == sizeof(state->palette))
        memcpy(state->palette, data, bytes);
    const int release = dotr_model_release(&state->reader, state->transfer);
    if(release < 0)
        return release == -EAGAIN ? -EIO : release;
    state->read_lease = false;
    state->transfer = 0;
    if(bytes != sizeof(state->palette))
        return -EBADMSG;
    state->palette_ready = true;
    return 0;
}

static int transfer_page(dialogue_state_t *state, unsigned message, unsigned index) {
    bool postname;
    const dialogue_plan_t *plan = find(message, &postname);
    page_t *page = &state->pages[index];
    if(!plan)
        return -ENOENT;
    if(!state->request) {
        dotr_ready_texture_release(&page->surface, &page->backing);
        page->message = 0;
        const int status = dotr_ready_texture_alloc(&page->surface, &page->backing, plan->width,
            plan->height, PVR_TXR_SURFACE_PAL4BPP, &plan->range);
        if(status < 0)
            return status;
        state->request = message;
        state->target = index;
    }
    const int status = dotr_ready_texture_step(&state->direct,
        postname ? "/cd/UI/POSTDIAL.AFS" : "/cd/UI/CAMDIAL.AFS",
        postname ? POST_BYTES : package_bytes, &plan->range, &page->surface, 0);
    if(status < 0)
        return status;
    bind_page(state, page, plan);
    page->message = message;
    memset(page->player_name, 0, sizeof(page->player_name));
    state->request = 0;
    return 0;
}

static bool in_use(const dialogue_state_t *state, unsigned page) {
    for(unsigned i = 0; i < BANKS; ++i)
        if(state->frames[i].id && state->frames[i].page == page)
            return true;
    return false;
}

static bool same_page(const page_t *page, const dotr_campaign_dialogue_frame_t *frame, bool live) {
    return page->message == frame->message &&
           (!live || !memcmp(page->player_name, frame->player_name, sizeof(page->player_name)));
}

static int prepare(dialogue_state_t *state, const dotr_campaign_dialogue_frame_t *frame, unsigned *index) {
    int status;
    if(!state->palette_ready) {
        status = transfer_palette(state);
        if(status < 0)
            return status;
    }
    if(state->request) {
        if(state->request == frame->message) {
            status = transfer_page(state, frame->message, state->target);
            if(status == 0)
                *index = state->target;
            return status;
        }
        status = dotr_ready_texture_drain(&state->direct);
        if(status < 0)
            return status;
        state->request = 0;
    }
    const live_dialogue_plan_t *live = find_live(frame->message);
    unsigned replace = BANKS;
    for(unsigned i = 0; i < BANKS; ++i) {
        if(same_page(&state->pages[i], frame, live != NULL)) {
            *index = i;
            return 0;
        }
        if(!in_use(state, i) && (replace == BANKS || !state->pages[i].message))
            replace = i;
    }
    if(replace == BANKS)
        return -ENOSPC;
    page_t *page = &state->pages[replace];
    if(live) {
        if(state->transfer)
            return -EBUSY;
        live_layout_t layout;
        status = compile_live(live, frame->player_name, &layout);
        if(status < 0)
            return status;
        status = upload_live(state, page, &layout);
        if(status == 0) {
            page->message = frame->message;
            memcpy(page->player_name, frame->player_name, sizeof(page->player_name));
        }
    } else {
        status = transfer_page(state, frame->message, replace);
    }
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
    bool postname;
    if(!find(frame->message, &postname) && !find_live(frame->message))
        return -ENOENT;
    if(owner->last_lease == UINT32_MAX)
        return -EOVERFLOW;
    unsigned bank = 0;
    while(bank < BANKS && state->frames[bank].id)
        ++bank;
    if(bank == BANKS)
        return -ENOSPC;
    unsigned index = 0;
    int status = prepare(state, frame, &index);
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
    if(!same_page(page, frame, find_live(frame->message) != NULL))
        return -ESTALE;
    const size_t bytes = sizeof(pvr_poly_hdr_t) + frame->count * 4 * sizeof(pvr_vertex_t);
    if(bytes > ordered->capacity - ordered->bytes)
        return -ENOSPC;
    uint8_t *dest = (uint8_t *)ordered->packets + ordered->bytes;
    pvr_vertex_t *vertices = (void *)(dest + sizeof(pvr_poly_hdr_t));
    for(unsigned q = 0; q < frame->count; ++q) {
        const dotr_campaign_dialogue_quad_t *quad = &frame->quads[q];
        if(!quad->rows || quad->first_row + quad->rows > page->text_height)
            return -EINVAL;
        for(unsigned i = 0; i < 4; ++i) {
            const bool right = i & 1u, bottom = i & 2u;
            const unsigned a = quad->opacity[i];
            if(a > 128)
                return -EINVAL;
            vertices[q * 4 + i] = (pvr_vertex_t){
                .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = quad->x + (right ? page->text_width : 0),
                .y = quad->y + 16 + (bottom ? quad->rows : 0),
                .z = 0xfffffb * 0x1p-24f,
                .u = (right ? page->text_width : 0) / (float)page->width,
                .v = (quad->first_row + (bottom ? quad->rows : 0)) / (float)page->height,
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
    int status = dotr_ready_texture_drain(&state->direct);
    if(status == 0)
        status = drain(state);
    if(status < 0)
        return status;
    state->transfer = 0;
    for(unsigned i = 0; i < BANKS; ++i)
        if(state->frames[i].id)
            return -EAGAIN;
    for(unsigned i = 0; i < BANKS; ++i)
        dotr_ready_texture_release(&state->pages[i].surface, &state->pages[i].backing);
    free(state);
    owner->state = NULL;
    return 0;
}
