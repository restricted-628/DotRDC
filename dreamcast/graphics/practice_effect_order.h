#ifndef DOTR_PRACTICE_EFFECT_ORDER_H
#define DOTR_PRACTICE_EFFECT_ORDER_H

#include "retained_field.h"

#include <errno.h>
#include <string.h>
#if defined(__sh__) || __has_include(<sh4zam/shz_mem.h>)
#include <sh4zam/shz_mem.h>
#endif

enum {
    DOTR_EFFECT_LAST_OT_KEY = (1u << 12) - 2,
    DOTR_EFFECT_QUAD_BYTES = 4 * sizeof(pvr_vertex_t),
};

static inline uint16_t dotr_effect_ot_key(uint32_t key) {
    return key > DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : key;
}

static inline void dotr_effect_order(const uint16_t *keys, unsigned count, uint16_t *order) {
    /* Small spans are cheap to insert. Long particle runs often have
     * monotone depth. Never lose the newest-first tie break, even across
     * different materials or the gaps of the mixed-depth Shell sort. */
    if(count >= 32) {
        unsigned i=1;
        while(i<count && keys[i-1]<=keys[i]) ++i;
        if(i==count) {
            for(i=0;i<count;++i) order[i]=count-1-i;
            return;
        }
        i=1;
        while(i<count && keys[i-1]>=keys[i]) ++i;
        if(i==count) {
            for(unsigned start=0;start<count;) {
                unsigned end=start+1;
                while(end<count && keys[start]==keys[end]) ++end;
                for(unsigned j=end;j>start;--j) order[start+end-j]=j-1;
                start=end;
            }
            return;
        }
        for(i=0;i<count;++i) order[i]=count-1-i;
        static const uint16_t gaps[]={301,132,57,23,10,4,1};
        for(unsigned k=0;k<sizeof gaps/sizeof *gaps;++k) {
            unsigned gap=gaps[k];
            for(i=gap;i<count;++i) {
                unsigned draw=order[i], j=i;
                while(j>=gap) {
                    unsigned prev=order[j-gap];
                    if(keys[prev]>keys[draw] || (keys[prev]==keys[draw] && prev>draw)) break;
                    order[j]=prev;
                    j-=gap;
                }
                order[j]=draw;
            }
        }
        return;
    }
    for(unsigned i = count, used = 0; i; ++used) {
        const unsigned draw = --i;
        unsigned j = used;
        for(; j && keys[order[j - 1]] < keys[draw]; --j)
            order[j] = order[j - 1];
        order[j] = draw;
    }
}

#if defined(__sh__) || __has_include(<sh4zam/shz_mem.h>)
/* Keep a single copy of each inner loop. At -Os duplicating these sites
 * makes GCC call out to the SH4ZAM leaf once for every vertex. */
#if defined(DOTR_SHARED_PACKET_HELPERS) && !defined(DOTR_DEFINE_PACKET_HELPERS)
void dotr_quad_swap(void *, void *);
void dotr_quad_expand(void *, const void *);
#else
#ifdef DOTR_DEFINE_PACKET_HELPERS
#define DOTR_QUAD_HELPER
#else
#define DOTR_QUAD_HELPER static __attribute__((noinline,unused))
#endif
DOTR_QUAD_HELPER void dotr_quad_swap(void *a,void *b) {
    #pragma GCC unroll 4
    for(unsigned v=0;v<DOTR_EFFECT_QUAD_BYTES;v+=32)
        shz_memswap32_1((uint8_t *)a+v,(uint8_t *)b+v);
}

DOTR_QUAD_HELPER void dotr_quad_expand(void *dst,const void *src) {
    #pragma GCC unroll 4
    for(unsigned j=4;j--;)
        shz_memcpy32_1((uint8_t *)dst+32*j,(const uint8_t *)src+32*j);
}
#undef DOTR_QUAD_HELPER
#endif
#endif

/* Disjoint, aligned TA records in the CPU packet buffer. */
static inline void dotr_effect_swap_record(uint8_t *a,uint8_t *b) {
#ifdef __sh__
    shz_memswap32_1(a,b);
#else
    uint8_t tmp[32];
    memcpy(tmp,a,32);
    memcpy(a,b,32);
    memcpy(b,tmp,32);
#endif
}

/* Each sprite is one 32-byte material and two 32-byte vertex lines.
 * The battle pool admits only aligned spans. Walk each permutation cycle
 * once, trading adjacent cycle entries instead of spilling a whole sprite. */
static inline void dotr_effect_permute_sprites(uint8_t *base, uint16_t *order, unsigned count) {
    for(unsigned i=0;i<count;++i) {
        unsigned j=i;
        while(order[j]!=i) {
            unsigned src=order[j];
            #pragma GCC unroll 3
            for(unsigned off=0;off<96;off+=32) {
                uint8_t *a=base+96*j+off, *b=base+96*src+off;
                dotr_effect_swap_record(a,b);
            }
            order[j]=j;
            j=src;
        }
        order[j]=j;
    }
}

static inline void dotr_effect_permute_quads(uint8_t *base, uint16_t *order, unsigned count) {
#ifdef __sh__
    /* The selected TA spans are aligned, and each index names a
     * disjoint quad. A cycle of length k takes k-1 packet swaps. */
    if(!((uintptr_t)base&7)) {
        for(unsigned i=0;i<count;++i) {
            unsigned j=i;
            while(order[j]!=i) {
                unsigned src=order[j];
                dotr_quad_swap(base+j*DOTR_EFFECT_QUAD_BYTES,base+src*DOTR_EFFECT_QUAD_BYTES);
                order[j]=j;
                j=src;
            }
            order[j]=j;
        }
        return;
    }
#endif
    uint8_t saved[DOTR_EFFECT_QUAD_BYTES];
    for(unsigned i = 0; i < count; ++i) {
        if(order[i] == i)
            continue;
        memcpy(saved, base + i * DOTR_EFFECT_QUAD_BYTES, sizeof(saved));
        unsigned j = i;
        while(order[j] != i) {
            const unsigned source = order[j];
            memcpy(base + j * DOTR_EFFECT_QUAD_BYTES, base + source * DOTR_EFFECT_QUAD_BYTES, sizeof(saved));
            order[j] = j;
            j = source;
        }
        memcpy(base + j * DOTR_EFFECT_QUAD_BYTES, saved, sizeof(saved));
        order[j] = j;
    }
}

/* The span already contains contiguous raw vertices above bytes. Reorder
 * those in place and insert one header per adjacent material run. */
static inline int dotr_effect_finish_quads(dotr_field_packet_buffer_t *span, const uint16_t *keys,
                                            const uint8_t *kinds, unsigned count,
                                            const pvr_poly_hdr_t *const *materials,
                                            uint16_t *order, uint8_t *sorted_kinds) {
    dotr_effect_order(keys, count, order);
    unsigned runs = 0;
    for(unsigned i = 0; i < count; ++i) {
        sorted_kinds[i] = kinds[order[i]];
        runs += !i || sorted_kinds[i] != sorted_kinds[i - 1];
    }

    const size_t end = span->bytes + count * DOTR_EFFECT_QUAD_BYTES + runs * sizeof(pvr_poly_hdr_t);
    if(end > span->capacity)
        return -ENOSPC;
    uint8_t *base = (uint8_t *)span->packets + span->bytes;
    dotr_effect_permute_quads(base, order, count);
    uint8_t *next = (uint8_t *)span->packets + end;
    for(unsigned i = count; i; --i) {
        const unsigned entry = i - 1;
        next -= DOTR_EFFECT_QUAD_BYTES;
        uint8_t *src=base + entry * DOTR_EFFECT_QUAD_BYTES;
#ifdef __sh__
        if(!((uintptr_t)next&31)) {
            /* Even a one-header displacement is safe back to front. */
            dotr_quad_expand(next,src);
        } else
#endif
            memmove(next, src, DOTR_EFFECT_QUAD_BYTES);
        if(!entry || sorted_kinds[entry - 1] != sorted_kinds[entry]) {
            next -= sizeof(pvr_poly_hdr_t);
            memcpy(next, materials[sorted_kinds[entry]], sizeof(pvr_poly_hdr_t));
        }
    }
    span->bytes = end;
    return 0;
}

#endif
