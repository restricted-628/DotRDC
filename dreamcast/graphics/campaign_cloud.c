#include "campaign_cloud.h"

#include <errno.h>
#include <string.h>

int dotr_campaign_cloud_append(const dotr_campaign_cloud_t *cloud,
                               dotr_field_packet_buffer_t *field) {
    if(!cloud || !field || !field->packets || field->bytes > field->capacity ||
       (((uintptr_t)field->packets | field->bytes) & 31u))
        return -EINVAL;
    if(!(cloud->rgba[0][3] | cloud->rgba[1][3] | cloud->rgba[2][3] | cloud->rgba[3][3]))
        return 0;
    struct {
        pvr_poly_hdr_t header;
        pvr_vertex_t vertices[4];
    } packets;
    if(cloud->depth > 0xffffffu || !cloud->depth)
        return -ERANGE;
    if(field->capacity - field->bytes < sizeof(packets))
        return -ENOSPC;

    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.shading = PVR_SHADE_GOURAUD;
    context.gen.alpha = PVR_ALPHA_ENABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_ENABLE;
    context.blend.src = PVR_BLEND_SRCALPHA;
    context.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(&packets.header, &context);
    for(unsigned i = 0; i < 4; ++i) {
        const uint8_t *rgba = cloud->rgba[i];
        const uint32_t alpha = rgba[3] >= 128 ? 255 : (rgba[3] * 255u + 64u) >> 7;
        packets.vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = i & 1 ? 640.0f : 0,
            .y = i & 2 ? 464.0f : 16.0f,
            .z = (int)cloud->depth * 0x1p-24f,
            .argb = alpha << 24 | (uint32_t)rgba[0] << 16 | (uint32_t)rgba[1] << 8 | rgba[2],
        };
    }
    memcpy((uint8_t *)field->packets + field->bytes, &packets, sizeof(packets));
    field->bytes += sizeof(packets);
    return 0;
}
