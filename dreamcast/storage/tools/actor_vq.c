/* Offline only. A twiddled 1555 stream already contains contiguous
 * TL, BL, TR, BR vectors, including at rectangular tile boundaries. */
#include <stdint.h>
#include <stdlib.h>
#include <vq.h>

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
    *square_error = *peak = 0;
    for(unsigned i=0; i<pixels; ++i) {
        uint16_t q = book[indices[i/4]*4+(i%4)];
        if((q ^ src[i]) & 0x8000)
            return 0;
        for(unsigned j=0; j<3; ++j) {
            unsigned d = abs(((src[i] >> (5*j)) & 31) - ((q >> (5*j)) & 31));
            *square_error += d*d;
            if(d > *peak)
                *peak = d;
        }
    }
    /* RGB channels are in 5-bit units, including transparent texels. */
    return *peak <= 6 && *square_error <= 3*pixels;
}
