#include "card_commands.h"
#include <errno.h>
#include <string.h>

int dotr_card_emit(dotr_card_commands_t *commands, const pvr_poly_hdr_t *header,
                   const pvr_vertex_t vertices[4]) {
    size_t strip = 4 * sizeof(*vertices);
    if(!commands) {
        if(pvr_prim(header, sizeof(*header)) < 0 || pvr_prim(vertices, strip) < 0)
            return errno ? -errno : -EIO;
        return 0;
    }
    bool changed = !commands->bytes ||
                   memcmp(header, commands->data + commands->header_offset, sizeof(*header));
    size_t needed = strip + (changed ? sizeof(*header) : 0);
    if(needed > sizeof(commands->data) - commands->bytes) return -ENOSPC;
    if(changed) {
        commands->header_offset = commands->bytes;
        memcpy(commands->data + commands->bytes, header, sizeof(*header));
        commands->bytes += sizeof(*header);
    }
    memcpy(commands->data + commands->bytes, vertices, strip);
    commands->bytes += strip;
    return 0;
}
