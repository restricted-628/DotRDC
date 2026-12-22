#include "practice_c500_tail.h"

#include <errno.h>
#include <float.h>
#include <math.h>

static dotr_practice_c500_tail_t *active;

int dotr_practice_c500_tail_open(dotr_practice_c500_tail_t *out) {
    if(!out)
        return -EINVAL;
    if(active)
        return -EBUSY;
    out->count = 0;
    out->error = 0;
    active = out;
    return 0;
}

void dotr_practice_c500_tail_face(const dotr_c500_tail_face_t *face) {
    dotr_practice_c500_tail_t *out = active;
    if(!out || out->error)
        return;
    if(!face || (face->vertices != 3 && face->vertices != 4) || out->count == DOTR_C500_TAIL_FACES) {
        out->error = -ENOTSUP;
        return;
    }
    for(unsigned i = 0; i < face->vertices; ++i) {
        const float w = face->corners[i].raw_w;
        if(!(w >= FLT_MIN) || !isfinite(w) || face->gain[i] > 128) {
            out->error = -EBADMSG;
            return;
        }
    }
    out->faces[out->count++] = *face;
}

int dotr_practice_c500_tail_close(dotr_practice_c500_tail_t *out, int invocation) {
    if(!out || out != active)
        return -ESTALE;
    active = NULL;
    if(invocation < 0 || out->error) {
        out->count = 0;
        return invocation < 0 ? invocation : out->error;
    }
    return 0;
}

void dotr_practice_c500_tail_bind(pvr_poly_hdr_t *out) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(out, &c);
}

void dotr_practice_c500_tail_vertices(pvr_vertex_t out[4], const dotr_c500_tail_face_t *face,
                                       float origin_x, float origin_y) {
    const uint32_t color = (uint32_t)face->r << 16 | (uint32_t)face->g << 8 | face->b;
    for(unsigned i = 0; i < face->vertices; ++i) {
        const dotr_c500_strip_corner_t *pos = &face->corners[i];
        const unsigned a = (face->gain[i] * 255 + 64) >> 7;
        out[i] = (pvr_vertex_t){
            .flags = i + 1 == face->vertices ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = pos->x * 0x1p-4f - origin_x,
            .y = pos->y * 0x1p-4f - origin_y,
            .z = 1.0f / pos->raw_w,
            .argb = a << 24 | color,
        };
    }
}
