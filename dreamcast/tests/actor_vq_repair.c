/* Force the host cooker's edge cases independently of libVQ's choice of
 * centers. The archive check separately decodes the real trainer's result. */
#include <assert.h>
#include <stdint.h>
#include <vq.h>

enum { BLOCKS = 512, PIXELS = 4 * BLOCKS };
static int duplicate, rms;

int actor_vq(const uint16_t *, unsigned, uint16_t *, unsigned *, unsigned *);

static unsigned blue(unsigned code, unsigned pixel) {
    if(duplicate && code == 255) code = 254;
    return (code >> (2 * pixel) & 3u) * 8;
}

int vq_train_u8(const uint8_t *points, size_t n, unsigned dim, unsigned k,
                uint8_t *book, uint8_t *indices) {
    assert(points && n == BLOCKS && dim == 16 && k == 256);
    for(unsigned i = 0; i < k; ++i) {
        for(unsigned j = 0; j < 4; ++j) {
            uint8_t *v = book + i*16 + j*4;
            v[0] = blue(i,j);
            v[1] = v[2] = 0;
            v[3] = 255;
        }
        indices[i] = indices[i+256] = i;
    }
    return 0;
}

static void check(unsigned edges, int expect) {
    uint16_t src[PIXELS], packed[1024 + BLOCKS/2];
    uint8_t *indices = (uint8_t *)(packed+1024);
    unsigned sse, peak;
    for(unsigned i = 0; i < BLOCKS; ++i)
        for(unsigned j = 0; j < 4; ++j)
            src[i*4+j] = 0x8000 | (blue(i%256,j) + rms);
    for(unsigned i = 0; i < edges; ++i)
        src[(BLOCKS-1-i)*4] ^= 0x8000;
    assert(actor_vq(src, PIXELS, packed, &sse, &peak) == expect);
    if(!expect) return;
    assert(!sse && !peak);
    for(unsigned i = 0; i < PIXELS; ++i)
        assert(src[i] == packed[4*indices[i/4] + i%4]);
    if(!edges)
        for(unsigned i = 0; i < BLOCKS; ++i)
            assert(indices[i] == i%256);
}

int main(void) {
    check(0, 1); /* first pass stays byte-identical */
    check(1, 0); /* displaced block has no legal alternative */
    check(33, 0); /* too many distinct edge blocks */
    duplicate = 1;
    check(1, 1); /* exact alpha edge and legal displaced block */
    rms = 3;
    check(1, 0); /* legal individual errors, unacceptable aggregate */
    return 0;
}
