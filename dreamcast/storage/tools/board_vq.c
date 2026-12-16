/* Board-only full-resolution ARGB1555. Train independent codebooks for
 * each 2x2 coverage mask so a rare alpha edge can never disappear. */
#include <stdint.h>
#include <stdlib.h>
#include <vq.h>

static unsigned mask(const uint16_t *p) {
    unsigned m = 0;
    for(unsigned j = 0; j < 4; ++j)
        m |= (p[j] >> 15) << j;
    return m;
}

int board_vq(const uint16_t *src, unsigned blocks, uint16_t *book,
             unsigned *sse, unsigned *peak) {
    if(!src || !book || !blocks || blocks > 262144) return -1;
    unsigned counts[16] = {0}, slots[16] = {0}, used = 0;
    for(unsigned i = 0; i < blocks; ++i)
        if(!counts[mask(src+4*i)]++) ++used;
    for(unsigned i = 0; i < 16; ++i) slots[i] = !!counts[i];
    /* Distribute the remaining budget in decreasing order of population
     * per squared slot count. Exact integer ties favor the first mask. */
    for(; used < 256; ++used) {
        unsigned best = 16;
        for(unsigned i = 0; i < 16; ++i) {
            if(slots[i] >= counts[i]) continue;
            if(best == 16 || (uint64_t)counts[i]*slots[best]*slots[best] >
                              (uint64_t)counts[best]*slots[i]*slots[i]) best = i;
        }
        if(best == 16) break;
        ++slots[best];
    }
    uint8_t *data = malloc(blocks*13);
    if(!data) return -1;
    uint8_t trained[256*12], *ids = data+blocks*12, *out = (uint8_t *)(book+1024);
    unsigned base = 0;
    for(unsigned m = 0; m < 16; ++m) {
        if(!slots[m]) continue;
        unsigned n = 0;
        for(unsigned i = 0; i < blocks; ++i) {
            if(mask(src+4*i) != m) continue;
            for(unsigned j = 0; j < 12; ++j)
                data[12*n+j] = (src[4*i+j/3] >> (5*(j%3))) & 31;
            ++n;
        }
        if(vq_train_u8(data,n,12,slots[m],trained,ids)) { free(data); return -1; }
        for(unsigned j = 0; j < 4*slots[m]; ++j) {
            const uint8_t *v = trained+3*j;
            book[4*base+j] = v[0] | v[1]<<5 | v[2]<<10 | ((m>>(j%4))&1)<<15;
        }
        n = 0;
        for(unsigned i = 0; i < blocks; ++i)
            if(mask(src+4*i) == m) out[i] = base + ids[n++];
        base += slots[m];
    }
    free(data);
    *sse = *peak = 0;
    for(unsigned i = 0; i < blocks*4; ++i) {
        unsigned value = book[4*out[i/4]+i%4];
        if((src[i]^value) & 0x8000) return -1;
        for(unsigned j = 0; j < 15; j+=5) {
            int d = (int)((src[i]>>j)&31) - (int)((value>>j)&31);
            *sse += d*d;
            if((unsigned)abs(d) > *peak) *peak = abs(d);
        }
    }
    return 0;
}
