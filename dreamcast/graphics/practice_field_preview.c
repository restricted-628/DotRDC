#include "practice_field_preview.h"
#include "effect_packet_move.h"
#include "dreamcast/duel_field_preview.h"
#include "native_pvr.h"

#include <errno.h>
#include <string.h>

enum { PREVIEW_IDLE, PREVIEW_CAPTURED, PREVIEW_UNKNOWN, PREVIEW_IN_FLIGHT, PREVIEW_COMPLETE };
enum { PREVIEW_WAIT_MS = 100 };
enum { PREVIEW_WIDTH = 90, PREVIEW_HEIGHT = 61, PREVIEW_STRIDE = 128, PREVIEW_ROWS = 64 };

typedef struct {
    const dotr_practice_opaque_stage_t *stage;
    dotr_practice_model_work_t *work;
    dotr_field_packet_buffer_t opaque, cutout;
    dotr_practice_preview_capture_t capture;
} preview_recorder_t;

static void remap_preview(const dotr_field_packet_buffer_t *span) {
    /* The source blits the entire 640×448 scene to this sprite. Keep the
     * same projection, clipping, depth and fog before the viewport remap. */
    _Static_assert(sizeof(pvr_poly_hdr_t) == sizeof(pvr_vertex_t), "uniform TA records");
    for(size_t at = 0; at < span->bytes; at += sizeof(pvr_vertex_t)) {
        uint8_t *packet = (uint8_t *)span->packets + at;
        uint32_t command;
        memcpy(&command, packet, sizeof(command));
        if(command != PVR_CMD_VERTEX && command != PVR_CMD_VERTEX_EOL)
            continue;
        pvr_vertex_t vertex;
        memcpy(&vertex, packet, sizeof(vertex));
        vertex.x *= PREVIEW_WIDTH / 640.0f;
        vertex.y *= PREVIEW_HEIGHT / 448.0f;
        memcpy(packet, &vertex, sizeof(vertex));
    }
}

static int capture_piece(unsigned slot, const int rotation[3], uint32_t background, void *context) {
    preview_recorder_t *r = context;
    if(r->capture.slide >= 110)
        return 0;
    const dotr_practice_model_draw_t *model = r->stage->terrain[slot - 74];
    if(!model || model->asset->slot != slot)
        return -ENODATA;

    dotr_practice_draw_view_t view;
    int status = dotr_practice_draw_capture_view(&view);
    if(status < 0)
        return status;
    if(view.view.width != 640 || view.view.height != 448)
        return -ENOTSUP;
    dotr_practice_model_state_t state;
    status = dotr_practice_model_capture(&state, model, &view, r->work);
    if(status < 0)
        return status;

    status = dotr_practice_opaque_append_split(&state, &view, NULL, rotation, r->work, 0,
                                                &r->opaque, r->cutout.packets ? &r->cutout : NULL);
    if(status < 0)
        return status;
    remap_preview(&r->opaque);
    remap_preview(&r->cutout);
    r->capture.background = background;
    memcpy(r->capture.fog_rgba, state.lighting.light.fog_rgba, sizeof(r->capture.fog_rgba));
    r->capture.packets = r->opaque.packets;
    r->capture.bytes = r->opaque.bytes;
    r->capture.cutout = r->cutout.packets;
    r->capture.cutout_bytes = r->cutout.bytes;
    return 0;
}

int dotr_practice_preview_capture(dotr_practice_preview_t *preview,
                                   const dotr_practice_scene_frame_t *stage,
                                   const dotr_duel_player_panels_t *hud,
                                   dotr_practice_model_work_t *work, void *packets,
                                   size_t capacity, void *cutout, size_t cutout_capacity,
                                   dotr_practice_preview_capture_t *out) {
    if(!preview || !stage || !stage->stage || !stage->generation || !hud || !work || !packets || !out ||
       (((uintptr_t)packets | (uintptr_t)cutout) & 31u) || (!cutout && cutout_capacity))
        return -EINVAL;
    if(cutout) {
        const uintptr_t a = (uintptr_t)packets, b = (uintptr_t)cutout;
        if(a <= b ? b - a < capacity : a - b < cutout_capacity)
            return -EINVAL;
    }
    if(preview->state != PREVIEW_IDLE)
        return -EBUSY;
    preview_recorder_t recorder = {
        .stage = stage->stage, .work = work,
        .opaque = {packets, capacity, 0}, .cutout = {cutout, cutout_capacity, 0},
        .capture = {.left = hud->side != 0, .slide = hud->slide, .stage_generation = stage->generation},
    };
    const int status = dotr_duel_capture_field_preview(hud, capture_piece, &recorder);
    if(status < 0)
        return status;
    if(recorder.capture.bytes || recorder.capture.cutout_bytes) {
        preview->stage_generation = stage->generation;
        preview->state = PREVIEW_CAPTURED;
    }
    *out = recorder.capture;
    return 0;
}

static int pvr_error(void) {
    return errno ? -errno : -EIO;
}

static int prepare_target(dotr_practice_preview_t *preview) {
    if(preview->surface.vram)
        return 0;
    if(pvr_txr_surface_alloc(&preview->surface, PREVIEW_STRIDE, PREVIEW_ROWS, PVR_TXR_SURFACE_RGB565,
                             PVR_TXR_SURFACE_LINEAR, false) < 0)
        return pvr_error();
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(&preview->surface),
                     PREVIEW_STRIDE, PREVIEW_ROWS, preview->surface.vram, PVR_FILTER_NONE);
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    context.txr.env = PVR_TXRENV_REPLACE;
    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&preview->composite, &context);
    return 0;
}

static int preview_poll(dotr_practice_preview_t *preview) {
    if(preview->state == PREVIEW_UNKNOWN)
        return preview->failure;
    if(preview->state == PREVIEW_IN_FLIGHT) {
        pvr_render_stage_t stage;
        if(pvr_render_ticket_get_stage(&preview->ticket, &stage) < 0)
            return pvr_error();
        if(stage < PVR_RENDER_STAGE_COMPLETE)
            return -EAGAIN;
        preview->state = PREVIEW_COMPLETE;
    }
    return preview->failure;
}

static bool span_valid(const void *packets, size_t bytes) {
    return !bytes || (packets && !(((uintptr_t)packets | bytes) & 31u));
}

static int submit_preview_span(pvr_list_t list, const void *packets, size_t bytes) {
    if(!bytes)
        return 0;
    if(pvr_list_begin(list) < 0)
        return pvr_error();
    const int status = pvr_prim(packets, bytes) < 0 ? pvr_error() : 0;
    if(pvr_list_finish() < 0 && !status)
        return pvr_error();
    return status;
}

int dotr_practice_preview_render(dotr_practice_preview_t *preview,
                                  const dotr_practice_preview_capture_t *capture,
                                  const pvr_render_ticket_t *preceding) {
    if(!preview || !capture || !capture->stage_generation ||
       !span_valid(capture->packets, capture->bytes) ||
       !span_valid(capture->cutout, capture->cutout_bytes))
        return -EINVAL;
    if(!capture->bytes && !capture->cutout_bytes)
        return preview->state == PREVIEW_IDLE ? 0 : -ESTALE;
    if(capture->stage_generation != preview->stage_generation)
        return -ESTALE;
    if(preview->state == PREVIEW_COMPLETE || preview->state == PREVIEW_UNKNOWN)
        return preview->failure;
    if(preview->state == PREVIEW_IN_FLIGHT) {
        if(pvr_render_ticket_wait(&preview->ticket, PVR_RENDER_STAGE_COMPLETE, PREVIEW_WAIT_MS) < 0)
            return pvr_error();
        return preview_poll(preview);
    }
    if(preview->state != PREVIEW_CAPTURED)
        return -EINVAL;
    const int prepared = prepare_target(preview);
    if(prepared < 0)
        return prepared;
    if(preceding && pvr_render_ticket_wait(preceding, PVR_RENDER_STAGE_COMPLETE, PREVIEW_WAIT_MS) < 0)
        return pvr_error();
    if(pvr_wait_ready() < 0)
        return pvr_error();
    if(pvr_scene_begin_rtt(preview->surface.vram, PREVIEW_WIDTH, PREVIEW_HEIGHT, PREVIEW_STRIDE) < 0)
        return pvr_error();
    preview->state = PREVIEW_UNKNOWN;
    preview->failure = -EIO;

    /* Background planes take RGB, unlike the ARGB used by TA vertices. */
    const uint32_t ink = capture->background & 0x00ffffffu;
    const pvr_background_plane_t bg = {
        .depth = 0.00001f,
        .vertices = {{0, 0, 0.00001f, ink}, {2 * PREVIEW_WIDTH, 0, 0.00001f, ink},
                     {0, 2 * PREVIEW_HEIGHT, 0.00001f, ink}},
    };
    int status = pvr_scene_set_background_plane(&bg) < 0 ? pvr_error() : 0;
    if(!status) {
        pvr_fog_vertex_color(capture->fog_rgba[0] / 255.0f, capture->fog_rgba[1] / 255.0f,
                             capture->fog_rgba[2] / 255.0f);
        status = submit_preview_span(PVR_LIST_OP_POLY, capture->packets, capture->bytes);
        if(!status)
            status = submit_preview_span(PVR_LIST_PT_POLY, capture->cutout, capture->cutout_bytes);
    }
    if(dotr_pvr_enter_ordered_pass() < 0 || pvr_scene_finish_tracked(&preview->ticket) < 0)
        return preview->failure = pvr_error();
    const pvr_render_ticket_t *ticket = &preview->ticket;
    if(!ticket->id || !ticket->to_texture || ticket->target != preview->surface.vram ||
       ticket->width != PREVIEW_WIDTH || ticket->height != PREVIEW_HEIGHT || ticket->stride != PREVIEW_STRIDE)
        return preview->failure;
    preview->state = PREVIEW_IN_FLIGHT;
    preview->failure = status;
    if(pvr_render_ticket_wait(&preview->ticket, PVR_RENDER_STAGE_COMPLETE, PREVIEW_WAIT_MS) < 0)
        return pvr_error();
    return preview_poll(preview);
}

int dotr_practice_preview_append(const dotr_practice_preview_t *preview,
                                  const dotr_practice_preview_capture_t *capture,
                                  void *packets, size_t capacity, size_t *written) {
    if(!preview || !capture || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || capture->slide >= 128)
        return -EINVAL;
    if(!capture->bytes && !capture->cutout_bytes)
        return 0;
    if(capture->stage_generation != preview->stage_generation)
        return -ESTALE;
    if(!preview->surface.vram ||
       (preview->state != PREVIEW_CAPTURED && preview->state != PREVIEW_COMPLETE))
        return -EBUSY;
    if(preview->failure)
        return preview->failure;

    const float x = (capture->left ? 6 : 538) + 2.5f;
    const float y = 338.5f + capture->slide;
    if(y >= 448)
        return 0;
    const float bottom = y + PREVIEW_HEIGHT > 448 ? 448 : y + PREVIEW_HEIGHT;
    _Alignas(32) pvr_vertex_t vertices[4];
    for(unsigned i = 0; i < 4; ++i) {
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = x + (i & 1 ? PREVIEW_WIDTH : 0), .y = (i & 2 ? bottom : y) + 16,
            .z = (0xfffff8u + 1u) * 0x1p-24f, .argb = 0xffffffffu,
            .u = i & 1 ? PREVIEW_WIDTH / (float)PREVIEW_STRIDE : 0,
            .v = i & 2 ? (bottom - y) / PREVIEW_ROWS : 0,
        };
    }

    const size_t bytes = sizeof(preview->composite) + sizeof(vertices);
    if(bytes > capacity - *written)
        return -ENOSPC;
    uint8_t *out = (uint8_t *)packets + *written;
    memcpy(out, &preview->composite, sizeof(preview->composite));
    memcpy(out + sizeof(preview->composite), vertices, sizeof(vertices));
    *written += bytes;
    return 0;
}

enum { PANEL_QUAD = sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t) };

/* Only the opaque, fully contained subset can share the presorted UI
 * pass. Never turn a punch-through draw into a blended polygon. */
static bool fits_panel(const dotr_practice_preview_capture_t *c, const uint8_t fog[4]) {
    if(!c->bytes || c->cutout_bytes || 338.5f + c->slide + PREVIEW_HEIGHT > 448)
        return false;
    bool have_header = false, open = false, vertex_fog = false;
    for(size_t i = 0; i < c->bytes; i += sizeof(pvr_vertex_t)) {
        const uint8_t *p = (const uint8_t *)c->packets + i;
        pvr_vertex_t v;
        memcpy(&v, p, sizeof(v));
        if(v.flags == PVR_CMD_VERTEX || v.flags == PVR_CMD_VERTEX_EOL) {
            if(!have_header || !(v.x >= 0 && v.x <= PREVIEW_WIDTH &&
               v.y >= 0 && v.y <= PREVIEW_HEIGHT && v.z > 0 && v.z < 0.5f))
                return false;
            if(vertex_fog && (v.oargb >> 24) && memcmp(c->fog_rgba, fog, 3))
                return false;
            open = v.flags != PVR_CMD_VERTEX_EOL;
        } else {
            pvr_poly_hdr_t h;
            memcpy(&h, p, sizeof(h));
            if(open || h.m0.hdr_type != PVR_HDR_POLY || h.m0.list_type != PVR_LIST_OP_POLY ||
               (h.m2.fog_type != PVR_FOG_DISABLE && h.m2.fog_type != PVR_FOG_VERTEX))
                return false;
            vertex_fog = h.m2.fog_type == PVR_FOG_VERTEX;
            have_header = true;
            open = true;
        }
    }
    return have_header && !open;
}

static void write_panel(uint8_t *dst, const dotr_practice_preview_capture_t *c,
                        const pvr_poly_hdr_t *solid) {
    const float x = (c->left ? 6 : 538) + 2.5f, y = 338.5f + c->slide + 16;
    /* Reset depth only under the panel. Keep the original reciprocal
     * depths for texture interpolation and terrain self-occlusion. */
    pvr_poly_hdr_t h = *solid;
    h.m1.depth_cmp = PVR_DEPTHCMP_ALWAYS;
    h.m1.depth_write_dis = false;
    memcpy(dst, &h, sizeof(h));
    dst += sizeof(h);
    for(unsigned i = 0; i < 4; ++i) {
        const pvr_vertex_t v = {
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = x + (i & 1 ? PREVIEW_WIDTH : 0), .y = y + (i & 2 ? PREVIEW_HEIGHT : 0),
            .z = 0.00001f, .argb = c->background | 0xff000000u,
        };
        memcpy(dst, &v, sizeof(v));
        dst += sizeof(v);
    }
    for(size_t i = 0; i < c->bytes; i += sizeof(pvr_vertex_t)) {
        const uint8_t *p = (const uint8_t *)c->packets + i;
        pvr_vertex_t v;
        memcpy(&v, p, sizeof(v));
        if(v.flags == PVR_CMD_VERTEX || v.flags == PVR_CMD_VERTEX_EOL) {
            v.x += x;
            v.y += y;
            memcpy(dst + i, &v, sizeof(v));
        } else {
            memcpy(&h, p, sizeof(h));
            h.m0.list_type = PVR_LIST_TR_POLY;
            h.m1.depth_cmp = PVR_DEPTHCMP_GEQUAL;
            h.m1.depth_write_dis = false;
            h.m2.blend_src = PVR_BLEND_ONE;
            h.m2.blend_dst = PVR_BLEND_ZERO;
            memcpy(dst + i, &h, sizeof(h));
        }
    }
}

int dotr_practice_preview_insert(dotr_practice_preview_t *preview,
                                 const dotr_practice_preview_capture_t *c,
                                 const uint8_t fog[4], const pvr_poly_hdr_t *solid,
                                 const pvr_render_ticket_t *preceding,
                                 dotr_field_packet_buffer_t *ui, size_t at) {
    if(!preview || !c || !fog || !solid || !ui || !ui->packets || at > ui->bytes ||
       ui->bytes > ui->capacity || (at & 31u) || !span_valid(ui->packets, ui->bytes) ||
       !span_valid(c->packets, c->bytes) || !span_valid(c->cutout, c->cutout_bytes))
        return -EINVAL;
    if(!c->bytes && !c->cutout_bytes)
        return preview->state == PREVIEW_IDLE ? 0 : -ESTALE;
    if(!c->stage_generation || c->stage_generation != preview->stage_generation)
        return -ESTALE;
    const size_t space = ui->capacity - ui->bytes;
    if(space < PANEL_QUAD)
        return -ENOSPC;
    uint8_t *p = (uint8_t *)ui->packets + at;
    if(preview->state == PREVIEW_CAPTURED && c->bytes <= space - PANEL_QUAD && fits_panel(c, fog)) {
        const size_t bytes = PANEL_QUAD + c->bytes;
        dotr_packet_move(p + bytes, p, ui->bytes - at);
        write_panel(p, c, solid);
        ui->bytes += bytes;
        return 0;
    }
    /* The RTT may be pending. Leave all recorded layers untouched until
     * its ticket completes, then insert the original composite. */
    int status = dotr_practice_preview_render(preview, c, preceding);
    if(status < 0)
        return status;
    _Alignas(32) uint8_t sprite[PANEL_QUAD];
    size_t bytes = 0;
    status = dotr_practice_preview_append(preview, c, sprite, sizeof(sprite), &bytes);
    if(status < 0)
        return status;
    dotr_packet_move(p + bytes, p, ui->bytes - at);
    memcpy(p, sprite, bytes);
    ui->bytes += bytes;
    return 0;
}

int dotr_practice_preview_retire(dotr_practice_preview_t *preview, bool close) {
    if(!preview)
        return -EINVAL;
    (void)preview_poll(preview);
    if(preview->state == PREVIEW_UNKNOWN)
        return preview->failure;
    if(preview->state == PREVIEW_IN_FLIGHT)
        return -EAGAIN;
    preview->state = PREVIEW_IDLE;
    preview->stage_generation = 0;
    preview->failure = 0;
    if(close)
        pvr_txr_surface_release(&preview->surface);
    return 0;
}
