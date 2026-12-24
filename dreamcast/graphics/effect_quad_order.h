#ifndef DOTR_EFFECT_QUAD_ORDER_H
#define DOTR_EFFECT_QUAD_ORDER_H

#include "practice_effect_order.h"
#include <sh4zam/shz_mem.h>

_Static_assert(sizeof(pvr_vertex_t)==32 && sizeof(pvr_poly_hdr_t)==32,
               "one aligned TA block per vertex or header");

typedef struct { pvr_vertex_t v[4]; } orbit_quad_t;

/* Descending 12-bit key, newest first on ties. The low pass writes an
 * index vector; the high pass assigns each source its final destination. */
static void orbit_radix(orbit_quad_t *q,unsigned n,unsigned indexed) {
    for(unsigned shift=0;shift<12;shift+=6) {
        unsigned bins[64]={0};
        for(unsigned i=0;i<n;++i) ++bins[(q[i].v[0].oargb>>shift)&63];
        for(unsigned i=64,start=0;i;) {
            unsigned size=bins[--i];
            bins[i]=start;
            start+=size;
        }
        for(unsigned i=0;i<n;++i) {
            unsigned src=shift ? q[i].v[2].oargb : n-1-i;
            /* The first pass consumes the optional trail permutation in
             * v3. Only the second pass reuses v3 for final destinations. */
            if(!shift && src<indexed) src=q[src].v[3].oargb;
            unsigned dst=bins[(q[src].v[0].oargb>>shift)&63]++;
            if(shift) q[src].v[3].oargb=dst;
            else q[dst].v[2].oargb=src;
        }
    }
    for(unsigned i=0;i<n;++i) {
        /* Each swap commits one record to its final slot, carrying
         * the next destination in the displaced record. */
        while(q[i].v[3].oargb!=i)
            dotr_quad_swap(q+i,q+q[i].v[3].oargb);
    }
}

static inline void orbit_order(orbit_quad_t *q,unsigned n) {
    if(n<2) return;
    /* Newest first on ties. Monotonic trails need no radix passes. */
    unsigned i=1;
    while(i<n && q[i-1].v[0].oargb<=q[i].v[0].oargb) ++i;
    if(i==n) {
        for(unsigned lo=0;lo<n/2;++lo)
            dotr_quad_swap(q+lo,q+n-1-lo);
        return;
    }
    if(q[0].v[0].oargb==q[i-1].v[0].oargb) {
        unsigned first_tie=i>1 ? 0 : n;
        while(++i<n && q[i-1].v[0].oargb>=q[i].v[0].oargb)
            if(first_tie==n && q[i-1].v[0].oargb==q[i].v[0].oargb)
                first_tie=i-1;
        if(i==n) {
            for(unsigned lo=first_tie,hi;lo<n;lo=hi) {
                hi=lo+1;
                while(hi<n && q[hi].v[0].oargb==q[lo].v[0].oargb) ++hi;
                for(unsigned a=lo,b=hi-1;a<b;++a,--b)
                    dotr_quad_swap(q+a,q+b);
            }
            return;
        }
    }
    orbit_radix(q,n,0);
}

/* Offset colors are scratch until publication. Headers must have
 * specular disabled. A failed expansion leaves the span unpublished. */
static inline int effect_quad_finish_indexed(dotr_field_packet_buffer_t *out, void *packets,
                                     unsigned count, const pvr_poly_hdr_t *const *materials,
                                     unsigned indexed) {
    if(!count) return 0;
    orbit_quad_t *q=(void *)packets;
    if(!indexed) orbit_order(q,count);
    else {
        /* One complete trail is commonly already in submission order. */
        unsigned i=0;
        while(indexed==count && i<count && q[count-1-i].v[3].oargb==i &&
              (!i || q[i-1].v[0].oargb>=q[i].v[0].oargb)) ++i;
        if(i!=count) orbit_radix(q,count,indexed);
    }
    unsigned runs=1;
    for(unsigned i=1;i<count;++i)
        runs+=q[i].v[1].oargb!=q[i-1].v[1].oargb;
    size_t bytes=count*sizeof(*q)+runs*sizeof(pvr_poly_hdr_t);
    if(bytes>out->capacity-out->bytes) return -ENOSPC;
    uint8_t *next=(uint8_t *)q+bytes;
    for(unsigned i=count;i;) {
        --i;
        unsigned kind=q[i].v[1].oargb;
        /* Expansion shifts by at least one whole header. Copy backwards
         * so each SH4ZAM transfer is disjoint even for a one-block gap. */
        q[i].v[0].oargb=q[i].v[1].oargb=q[i].v[2].oargb=q[i].v[3].oargb=0;
        next-=sizeof(*q);
        dotr_quad_expand(next,q+i);
        if(!i || kind!=q[i-1].v[1].oargb) {
            next-=sizeof(pvr_poly_hdr_t);
            memcpy(next,materials[kind],sizeof(pvr_poly_hdr_t));
        }
    }
    out->bytes+=bytes;
    return 0;
}

static inline int effect_quad_finish(dotr_field_packet_buffer_t *out, void *packets,
                                     unsigned count, const pvr_poly_hdr_t *const *materials) {
    return effect_quad_finish_indexed(out,packets,count,materials,0);
}
#endif
