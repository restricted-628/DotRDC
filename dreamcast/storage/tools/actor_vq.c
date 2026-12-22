/* Offline only. A twiddled 1555 stream already contains contiguous
 * TL, BL, TR, BR vectors, including at rectangular tile boundaries. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vq.h>

/* Host-only. Compare a complete twiddled 2x2 block, including transparent
 * RGB. A single illegal component rules out the entire codeword. */
static unsigned distance1555(const uint16_t *a, const uint16_t *b) {
    unsigned error = 0;
    for(unsigned i=0; i<4; ++i) {
        if((a[i] ^ b[i]) & 0x8000) return UINT32_MAX;
        for(unsigned shift=0; shift<15; shift+=5) {
            int d = ((a[i] >> shift) & 31) - ((b[i] >> shift) & 31);
            if(abs(d) > 6) return UINT32_MAX;
            error += d*d;
        }
    }
    return error;
}

/* Mean-square training can sacrifice a few rare edges. Reuse only the
 * least referenced entries and remap displaced blocks to legal neighbors.
 * Leave successful first-pass books untouched. Failure keeps the raw AFS
 * member; no secondary codebook or palette is needed at runtime. */
static int repair(const uint16_t *src, unsigned pixels, uint16_t *book, uint8_t *indices) {
    enum { LIMIT = 32 };
    uint16_t edges[LIMIT][4];
    unsigned hits[256] = {0}, count = 0;
    for(unsigned i=0; i<pixels; i+=4) {
        unsigned code = indices[i/4];
        if(distance1555(src+i, book+4*code) != UINT32_MAX) {
            ++hits[code];
            continue;
        }
        unsigned j = 0;
        while(j<count && distance1555(src+i, edges[j]) == UINT32_MAX) ++j;
        if(j == count) {
            if(count == LIMIT) return 0;
            memcpy(edges[count++], src+i, sizeof(edges[0]));
        }
    }
    for(unsigned i=0; i<count; ++i) {
        unsigned code = 0;
        for(unsigned j=1; j<256; ++j)
            if(hits[j] < hits[code]) code = j;
        memcpy(book+4*code, edges[i], sizeof(edges[i]));
        hits[code] = UINT32_MAX;
    }
    for(unsigned i=0; i<pixels; i+=4) {
        unsigned code = indices[i/4];
        if(hits[code] != UINT32_MAX && distance1555(src+i, book+4*code) != UINT32_MAX)
            continue;
        unsigned best = UINT32_MAX;
        for(unsigned j=0; j<256 && best; ++j) {
            unsigned d = distance1555(src+i, book+4*j);
            if(d < best) { best = d; code = j; }
        }
        if(best == UINT32_MAX) return 0;
        indices[i/4] = code;
    }
    return 1;
}

static int accepted(const uint16_t *src, unsigned pixels, const uint16_t *book,
                    const uint8_t *indices, unsigned *square_error, unsigned *peak) {
    *square_error = *peak = 0;
    for(unsigned i=0; i<pixels; ++i) {
        uint16_t q = book[indices[i/4]*4+(i%4)];
        if((q ^ src[i]) & 0x8000)
            return 0;
        for(unsigned j=0; j<3; ++j) {
            unsigned d = abs(((src[i] >> (5*j)) & 31) - ((q >> (5*j)) & 31));
            *square_error += d*d;
            if(d > *peak) *peak = d;
        }
    }
    return *peak <= 6 && *square_error <= 3*pixels;
}

int actor_vq(const uint16_t *src, unsigned pixels, uint16_t *book,
             unsigned *square_error, unsigned *peak) {
    if(!pixels || pixels > 1024*1024 || pixels % 4)
        return -1;
    uint8_t *input = malloc(pixels*4);
    if(!input)
        return -1;
    uint8_t trained[256 * 16];
    uint8_t *indices = (uint8_t *)(book + 1024);
    for(unsigned i=0; i<pixels; ++i) {
        for(unsigned j=0; j<3; ++j)
            input[4*i+j] = (src[i] >> (5*j)) & 31;
        input[4*i+3] = src[i] & 0x8000 ? 255 : 0;
    }
    int status = vq_train_u8(input, pixels/4, 16, 256, trained, indices);
    free(input);
    if(status)
        return -1;
    for(unsigned i=0; i<1024; ++i) {
        const uint8_t *v = trained + 4*i;
        book[i] = v[0] | v[1]<<5 | v[2]<<10 | (v[3]>=128 ? 0x8000 : 0);
    }
    if(accepted(src, pixels, book, indices, square_error, peak)) return 1;
    return repair(src, pixels, book, indices) &&
           accepted(src, pixels, book, indices, square_error, peak);
}
