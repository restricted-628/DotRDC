#include "viewer_room.h"
#include "native_world.h"
#include "practice_projection.h"

#include <errno.h>
#include <string.h>

typedef struct {
    pvr_poly_hdr_t header;
    pvr_vertex_t strip[4];
} mask_t;

void dotr_viewer_fade_materials(dotr_viewer_fade_materials_t *out) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.blend.src = PVR_BLEND_INVDESTCOLOR;
    c.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&out->invert, &c);
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.blend.src = PVR_BLEND_ONE;
    c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&out->add, &c);
}

int dotr_viewer_append_fades(const dotr_viewer_fade_materials_t *materials,
                             const dotr_model_view_t *view, dotr_viewer_frame_t *frame) {
    if(!materials || !view || !frame)
        return -EINVAL;
    dotr_field_packet_buffer_t *span = &frame->translucent;
    if(!span->packets || span->bytes > span->capacity ||
       span->capacity > UINTPTR_MAX - (uintptr_t)span->packets ||
       (((uintptr_t)span->packets | span->bytes) & 31u))
        return -EINVAL;

    matrix_t camera;
    memcpy(camera, view->world_to_view, sizeof(camera));
    pvr_frustum_t frustum;
    if(dotr_practice_projection(&frustum, &camera,
                                view->view_to_screen[0][0], view->view_to_screen[1][1],
                                view->view_to_screen[2][0], view->view_to_screen[2][1] + 16.0f,
                                0, 16, view->width, view->height + 16.0f,
                                view->near_depth, view->far_depth) < 0)
        return -errno;

    /* The ten parallel boards all subtract, with no intervening material.
     * Invert just their screen bounds, add all depth-tested contributions
     * with saturation, then invert back. Reserve both masks up front. */
    const size_t available = span->capacity - span->bytes;
    const size_t overhead = 2*sizeof(mask_t) + sizeof(pvr_poly_hdr_t);
    const size_t capacity = available < overhead ? 0 : (available - overhead)/sizeof(pvr_vertex_t);
    uint8_t *dst = (uint8_t *)span->packets + span->bytes;
    _Alignas(32) pvr_vertex_t empty;
    pvr_vertex_t *vertices = capacity ? (void *)(dst + sizeof(mask_t) + sizeof(pvr_poly_hdr_t)) : &empty;
    size_t count = 0;
    for(unsigned i = 0; i < DOTR_VIEWER_FADE_BOARDS; ++i) {
        const dotr_viewer_fade_t *board = &frame->fades[i];
        if(!board->alpha)
            continue;
        if(board->alpha > 128 || !(board->width > 0) || !(board->depth > 0))
            return -EINVAL;
        /* Authored RGB 128 times alpha/128, not a black source-over. */
        const uint32_t color = 0xff000000u | board->alpha * 0x010101u;
        _Alignas(32) pvr_vertex_t corners[4];
        for(unsigned j = 0; j < 4; ++j)
            corners[j] = (pvr_vertex_t){
                .flags=PVR_CMD_VERTEX, .argb=color,
                .x=board->position[0] + (j == 1 || j == 2 ? board->width : -board->width),
                .y=board->position[1],
                .z=board->position[2] + (j >= 2 ? board->depth : -board->depth),
            };
        for(unsigned j = 1; j <= 2; ++j) {
            _Alignas(32) const pvr_vertex_t tri[] = {corners[0], corners[j], corners[j+1]};
            pvr_frustum_clip_result_t clip;
            if(pvr_frustum_clip_triangle(vertices + count, capacity - count, tri, &frustum, 0, &clip) < 0)
                return -errno;
            count += clip.output_vertices;
        }
    }
    if(!count)
        return 0;

    float x0 = view->width, x1 = 0, y0 = view->height + 16.0f, y1 = 16.0f;
    for(size_t i = 0; i < count; ++i) {
        const pvr_vertex_t *p = &vertices[i];
        if(p->x < x0) x0 = p->x;
        if(p->x > x1) x1 = p->x;
        if(p->y < y0) y0 = p->y;
        if(p->y > y1) y1 = p->y;
    }
    if(x0 >= x1 || y0 >= y1)
        return 0;

    /* Cover boundary samples even when opposite triangle edges round
     * differently. Both masks must have exactly the same coverage. */
    x0 = x0 > 1 ? x0 - 1 : 0;
    x1 = x1 + 1 < view->width ? x1 + 1 : view->width;
    y0 = y0 > 17 ? y0 - 1 : 16;
    y1 = y1 + 1 < view->height + 16 ? y1 + 1 : view->height + 16;
    mask_t *mask = (void *)dst;
    mask->header = materials->invert;
    for(unsigned i = 0; i < 4; ++i)
        mask->strip[i] = (pvr_vertex_t){
            .flags=i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=(i & 1) ? x1 : x0, .y=(i & 2) ? y1 : y0, .z=1, .argb=0xffffffffu,
        };
    memcpy(dst + sizeof(*mask), &materials->add, sizeof(materials->add));
    memcpy(vertices + count, mask, sizeof(*mask));
    span->bytes += overhead + count*sizeof(*vertices);
    return 0;
}

int dotr_viewer_bank_submit(const dotr_viewer_bank_t *bank, const dotr_fade_color_t *fades,
                            size_t fade_count, pvr_render_ticket_t *ticket) {
    if(!bank || !ticket || (fade_count && !fades) || fade_count > 2)
        return -EINVAL;
    const dotr_viewer_frame_t *f = &bank->frame;
    if(!bank->view.lease || !f->lease || f->lease != bank->monster_lease)
        return -ESTALE;
    const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT] = {
        [DOTR_WORLD_OPAQUE] = {f->opaque.packets, f->opaque.bytes},
        [DOTR_WORLD_CUTOUT] = {f->cutout.packets, f->cutout.bytes},
        [DOTR_WORLD_ORDERED_FIELD] = {f->translucent.packets, f->translucent.bytes},
    };
    return dotr_native_world_submit_letterboxed(spans, fades, fade_count, ticket);
}
