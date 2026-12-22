#ifndef DOTR_EFFECT_PACKET_MOVE_H
#define DOTR_EFFECT_PACKET_MOVE_H

#include <stdint.h>
#include <string.h>
#ifdef __sh__
#include <sh4zam/shz_mem.h>
#endif

/* CPU packet arenas only, before submission. A whole-line displacement
 * keeps each individual SH4ZAM transfer disjoint, even when the two
 * spans overlap. Never issue MOVCA.L for a partial cache line. */
static inline void dotr_packet_move(void *to,const void *from,size_t bytes) {
    if(to==from || !bytes) return;
#ifdef __sh__
    /* Keep short packet shifts local. At 256 bytes SH4ZAM's memmove
     * switches to a whole-span line loop; the game link binds memmove
     * to that provider, including for unaligned spans. */
    if(bytes < 256 && !(((uintptr_t)to|(uintptr_t)from|bytes)&31u)) {
        uint8_t *dst=to;
        const uint8_t *src=from;
        if((uintptr_t)to<(uintptr_t)from) {
            for(size_t i=0;i<bytes;i+=32) shz_memcpy32_1(dst+i,src+i);
        } else {
            do {
                bytes-=32;
                shz_memcpy32_1(dst+bytes,src+bytes);
            } while(bytes);
        }
        return;
    }
#endif
    memmove(to,from,bytes);
}

#endif
