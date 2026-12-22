#include "campaign_face_draw.h"

#include <errno.h>
#include <string.h>

#define FACE_EDGE 256

int dotr_campaign_face_bind(dotr_campaign_face_binding_t *out, unsigned resource,
                            const pvr_txr_surface_t *surface) {
    if(!out || resource >= 22 || !surface || !surface->vram ||
       surface->width != FACE_EDGE || surface->height != FACE_EDGE ||
       surface->layout != PVR_TXR_SURFACE_TWIDDLED || surface->format != PVR_TXR_SURFACE_ARGB1555)
        return -EINVAL;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface),
                    FACE_EDGE, FACE_EDGE, surface->vram, PVR_FILTER_BILINEAR);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.blend.src = PVR_BLEND_SRCALPHA;
    context.blend.dst = PVR_BLEND_INVSRCALPHA;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&out->header, &context);
    out->resource = resource;
    return 0;
}

int dotr_campaign_face_append_set(const dotr_campaign_face_part_t *parts, size_t count,
    const dotr_campaign_face_binding_t *bindings, unsigned first, unsigned length,
    dotr_field_packet_buffer_t *ordered) {
    if((count && !parts) || !bindings || !ordered || !ordered->packets ||
       ordered->bytes > ordered->capacity || (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;

    size_t used = ordered->bytes;
    unsigned previous = 22;
    for(size_t i = 0; i < count; ++i) {
        const dotr_campaign_face_part_t *part = &parts[i];
        if(part->resource < first || part->resource-first >= length || part->resource >= 22)
            return -ENOTSUP;
        if(part->u1 <= part->u0 || part->v1 <= part->v0 ||
           part->u1 > FACE_EDGE || part->v1 > FACE_EDGE)
            return -EBADMSG;
        const dotr_campaign_face_binding_t *binding = &bindings[part->resource - first];
        if(binding->resource != part->resource)
            return -ESTALE;

        const int left = part->x, right = left + part->u1 - part->u0;
        const int top = part->y, bottom = top + part->v1 - part->v0;
        if(right <= 0 || bottom <= 0 || left >= 640 || top >= 448)
            continue;
        const size_t header_bytes = previous == part->resource ? 0 : sizeof(binding->header);
        _Alignas(32) pvr_vertex_t vertices[4];
        if(header_bytes + sizeof(vertices) > ordered->capacity - used)
            return -ENOSPC;

        for(unsigned corner = 0; corner < 4; ++corner) {
            const bool far_x = corner & 1u, far_y = corner & 2u;
            vertices[corner] = (pvr_vertex_t){
                .flags = corner == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = far_x ? right : left,
                .y = (far_y ? bottom : top) + 16,
                .z = 0xfffff9 * 0x1p-24f,
                .u = (far_x ? part->u1 : part->u0) * 0x1p-8f,
                .v = (far_y ? part->v1 : part->v0) * 0x1p-8f,
                .argb = 0xffffffffu,
            };
        }

        uint8_t *out = (uint8_t *)ordered->packets + used;
        if(header_bytes)
            memcpy(out, &binding->header, header_bytes);
        memcpy(out + header_bytes, vertices, sizeof(vertices));
        used += header_bytes + sizeof(vertices);
        previous = part->resource;
    }
    ordered->bytes = used;
    return 0;
}

int dotr_campaign_face_append(const dotr_campaign_face_part_t *parts, size_t count,
    const dotr_campaign_face_binding_t bindings[2], dotr_field_packet_buffer_t *ordered) {
    return dotr_campaign_face_append_set(parts,count,bindings,1,2,ordered);
}
