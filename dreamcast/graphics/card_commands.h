#ifndef DOTR_CARD_COMMANDS_H
#define DOTR_CARD_COMMANDS_H

#include <dc/pvr.h>

/* At most three fill strips, eight border strips, a message and five label
 * glyphs. One complete polygon header and four vertices per strip. */
typedef struct {
    size_t bytes, header_offset;
    _Alignas(32) unsigned char data[17 * (sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t))];
} dotr_card_commands_t;

int dotr_card_emit(dotr_card_commands_t *commands, const pvr_poly_hdr_t *header,
                   const pvr_vertex_t vertices[4]);

#endif
