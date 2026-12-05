#include "campaign_cinema_bars.h"
#include "dreamcast/campaign_cinema.h"

#include <errno.h>

int dotr_campaign_cinema_append_captured(const dotr_campaign_cinema_bar_t bars[2],
                                         dotr_field_packet_buffer_t *ordered) {
    if(!ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
       (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if(ordered->capacity - ordered->bytes < DOTR_CAMPAIGN_CINEMA_BYTES)
        return -ENOSPC;

    uint8_t *packets = (uint8_t *)ordered->packets + ordered->bytes;
    pvr_vertex_t *vertices = (void *)(packets + sizeof(pvr_poly_hdr_t));
    unsigned used = 0;
    for(unsigned bar = 0; bar < 2; ++bar) {
        const int16_t *xy = bars[bar].xy;
        if(xy[1] == xy[5] && xy[3] == xy[7])
            continue;
        const unsigned depth = (0xfffff8 + bars[bar].depth) & 0xffffffu;
        for(unsigned corner = 0; corner < 4; ++corner) {
            vertices[used++] = (pvr_vertex_t){
                .flags = corner == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = xy[corner * 2],
                .y = xy[corner * 2 + 1] + 16.0f,
                .z = depth * 0x1p-24f,
                .argb = 0xff000000u,
            };
        }
    }
    if(!used)
        return 0;

    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile((pvr_poly_hdr_t *)packets, &context);
    ordered->bytes += sizeof(pvr_poly_hdr_t) + used * sizeof(*vertices);
    return 0;
}


int dotr_campaign_cinema_append(dotr_field_packet_buffer_t *ordered) {
    if(!ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
       (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if(ordered->capacity - ordered->bytes < DOTR_CAMPAIGN_CINEMA_BYTES)
        return -ENOSPC;
    dotr_campaign_cinema_bar_t bars[2];
    dotr_campaign_cinema_capture(bars);
    return dotr_campaign_cinema_append_captured(bars, ordered);
}
