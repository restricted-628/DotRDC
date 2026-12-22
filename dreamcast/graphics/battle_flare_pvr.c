#include "battle_flare_pvr.h"
#include <errno.h>
#include <sh4der/sh4der_guard.h>
#include <string.h>

int dotr_practice_flare_begin(dotr_flare_capture_t *frame, dotr_flare_fan_t *fans,
                              size_t capacity, dotr_practice_shot_source_t *source) {
    if(!source || !source->shot)
        return -EINVAL;
    if(source->shot->key.serial)
        return -EBUSY;
    const dotr_model_shot_sink_t sink = {source, dotr_practice_shot_record};
    return dotr_flare_begin(frame, fans, capacity, &sink);
}

typedef struct {
    float x, y, uv[2], weight;
} corner_t;

/* The model is rendered into a crop, not a full-screen texture. Trim
 * against its four UV planes, carrying position and the center color
 * weight. Each plane adds at most one vertex to a convex polygon. */
static unsigned clip(const corner_t *src, unsigned count, corner_t *dst,
                     unsigned axis, float edge, float sign) {
    unsigned n = 0;
    corner_t a = src[count-1];
    float da = sign * (a.uv[axis] - edge);
    for(unsigned i = 0; i < count; ++i) {
        const corner_t b = src[i];
        const float db = sign * (b.uv[axis] - edge);
        if((da < 0 && db > 0) || (da > 0 && db < 0)) {
            const float t = da / (da - db);
            corner_t p = {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y),
                          {edge, edge}, a.weight + t * (b.weight - a.weight)};
            const unsigned other = axis ^ 1;
            p.uv[other] = a.uv[other] + t * (b.uv[other] - a.uv[other]);
            dst[n++] = p;
        }
        if(db >= 0)
            dst[n++] = b;
        a = b;
        da = db;
    }
    return n;
}

static uint32_t color(const dotr_flare_fan_t *fan, float weight) {
    uint32_t rgba = 0;
    for(unsigned i = 0; i < 4; ++i) {
        const float c = fan->rim[i] + weight * (fan->center[i] - fan->rim[i]);
        rgba = (rgba << 8) | (uint32_t)(c * (255.0f / 128.0f) + 0.5f);
    }
    return (rgba >> 8) | (rgba << 24);
}

static corner_t corner(dotr_flare_point_t p, const dotr_practice_tint_t *image) {
    return (corner_t){p.x * 0x1p-4f, p.y * 0x1p-4f + 16,
                      {p.u * 0x1p-4f - (int)image->x, p.v * 0x1p-4f + 16 - (int)image->y}, 0};
}

static int wedge(const dotr_flare_fan_t *fan, corner_t a, corner_t b, corner_t center,
                 const dotr_practice_tint_t *image, float u, float v, dotr_field_packet_buffer_t *out) {
    /* The source uses 1/16 pixel coordinates. Reject collapsed spokes
     * before clipping; intersections need not lie on this grid. */
    if(!sh4der_tri_area_px_ok(a.x,a.y,b.x,b.y,center.x,center.y,1.f/256))
        return 0;
    corner_t p[7] = {a,b,center}, q[7];
    unsigned n = clip(p, 3, q, 0, 0, 1);
    if(n >= 3) n = clip(q, n, p, 0, (int)image->width, -1);
    if(n >= 3) n = clip(p, n, q, 1, 0, 1);
    if(n >= 3) n = clip(q, n, p, 1, (int)image->height, -1);
    if(n < 3)
        return 0;
    if(n * sizeof(pvr_vertex_t) > out->capacity - out->bytes)
        return -ENOSPC;
    pvr_vertex_t *dst=(void *)((uint8_t *)out->packets+out->bytes);
    for(unsigned i = 0; i < n; ++i) {
        /* Alternate ends of the perimeter to make one convex strip. */
        const corner_t c = p[i == 0 ? 0 : i & 1 ? (i+1)/2 : n-i/2];
        dst[i] = (pvr_vertex_t){
            .flags = i+1 == n ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = c.x, .y = c.y, .z = (int)fan->depth * 0x1p-24f,
            .u = c.uv[0] * u, .v = c.uv[1] * v, .argb = color(fan, c.weight),
        };
    }
    out->bytes += n * sizeof(*dst);
    return 0;
}

static int append(const dotr_flare_capture_t *frame, bool deferred,
    dotr_practice_model_shot_t *shot, const pvr_render_ticket_t *preceding,
    dotr_field_packet_buffer_t *out) {
    if(!frame || !shot || !out || !out->packets || out->bytes > out->capacity ||
       (((uintptr_t)out->packets | out->bytes) & 31u) || frame->count > frame->capacity ||
       (frame->count && !frame->fans))
        return -EINVAL;
    if(frame->sink.record)
        return -EBUSY;
    if(frame->error || !frame->count)
        return frame->error;
    for(size_t i = 0; i < frame->count; ++i) {
        const dotr_flare_fan_t *fan = &frame->fans[i];
        if((fan->blend != 1 && fan->blend != 2) || fan->blend!=frame->fans[0].blend)
            return -ENOTSUP;
    }
    const dotr_practice_tint_t *image;
    if(deferred) {
        if(!shot->key.serial || memcmp(&frame->key,&shot->key,sizeof shot->key))
            return -ESTALE;
        image=&shot->image;
        if(!image->bytes) return 0;
    } else {
        const int status=dotr_practice_shot_resolve(shot,&frame->key,&frame->key.filter,
                                                    preceding,&image);
        if(status<=0) return status;
    }
    dotr_field_packet_buffer_t next = *out;
    if(sizeof(pvr_poly_hdr_t) > next.capacity - next.bytes)
        return -ENOSPC;
    next.bytes += sizeof(pvr_poly_hdr_t);
    const float u = 1.0f / (int)image->target.width, v = 1.0f / (int)image->target.height;
    for(size_t i = 0; i < frame->count; ++i) {
        /* The authored additive product is color * alpha. Scale both
         * endpoints by the same reciprocal factors before interpolation. */
        dotr_flare_fan_t scaled=frame->fans[i];
        unsigned peak=128;
        for(unsigned j=0;j<3;j++) {
            if(scaled.rim[j]>peak) peak=scaled.rim[j];
            if(scaled.center[j]>peak) peak=scaled.center[j];
        }
        for(unsigned j=0;j<2;j++) {
            uint8_t *rgba=j ? scaled.rim : scaled.center;
            if(rgba[3]*peak>128*128 || (scaled.blend==1 && peak>128)) return -ENOTSUP;
            if(peak==128) continue;
            rgba[3]=(rgba[3]*peak+64)>>7;
            for(unsigned c=0;c<3;c++) rgba[c]=(128*rgba[c]+peak/2)/peak;
        }
        const dotr_flare_fan_t *fan=&scaled;
        corner_t center = corner((dotr_flare_point_t){fan->x,fan->y,fan->x,fan->y}, image);
        center.weight = 1;
        for(unsigned k = 0; k < fan->rings; ++k) {
            dotr_flare_point_t rim[8];
            dotr_flare_ring(fan, k, rim);
            for(unsigned j = 0; j < 8; ++j) {
                if(!(fan->mask & (1u << j)))
                    continue;
                const int rc = wedge(fan, corner(rim[j], image), corner(rim[(j+1)&7], image),
                                     center, image, u, v, &next);
                if(rc < 0)
                    return rc;
            }
        }
    }
    if(next.bytes == out->bytes + sizeof(pvr_poly_hdr_t))
        return 0;

    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(&image->target),
                     image->target.width, image->target.height, image->target.vram, PVR_FILTER_NONE);
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = frame->fans[0].blend==1 ? PVR_BLEND_INVSRCALPHA : PVR_BLEND_ONE;
    pvr_poly_hdr_t header;
    pvr_poly_compile(&header, &c);
    memcpy((uint8_t *)out->packets + out->bytes, &header, sizeof(header));
    out->bytes = next.bytes;
    return 0;
}

int dotr_practice_flare_record(const dotr_flare_capture_t *frame,
    dotr_practice_model_shot_t *shot, dotr_field_packet_buffer_t *out) {
    return append(frame,true,shot,NULL,out);
}

int dotr_practice_flare_append(const dotr_flare_capture_t *frame,
    dotr_practice_model_shot_t *shot, const pvr_render_ticket_t *preceding,
    dotr_field_packet_buffer_t *out) {
    return append(frame,false,shot,preceding,out);
}
