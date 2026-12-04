#ifndef DOTR_DC_PROJECTED_XYZ_H
#define DOTR_DC_PROJECTED_XYZ_H

#include <stdint.h>

/* EE packet layout: X16/Y16/Z24/flags8, little endian. Some native
 * callers provide halfword arrays; do not require a uint64_t-aligned packet. */
static inline void dotr_store_projected_xyz(void *destination, uint16_t x,
                                           uint16_t y, uint32_t z) {
    uint8_t *p = destination;
    p[0] = x; p[1] = x >> 8;
    p[2] = y; p[3] = y >> 8;
    p[4] = z; p[5] = z >> 8; p[6] = z >> 16;
}
#endif
