#include "actor_block.h"
#include <string.h>

/* Independent VQ decode. Verify every channel including alpha. */
int check_texture(const uint16_t *original, unsigned bytes, const uint16_t *book,
                  unsigned count, unsigned *sse, unsigned *peak) {
    if(count != bytes/8+2048 || bytes%8)
        return -1;
    const unsigned char *ids = (const unsigned char *)(book+1024);
    *sse = *peak = 0;
    for(unsigned i=0; i<bytes/8; ++i) {
        for(unsigned j=0; j<4; ++j) {
            unsigned a = original[4*i+j], b = book[4*ids[i]+j];
            if((a^b)&32768)
                return -2;
            for(int shift=10; shift>=0; shift-=5) {
                unsigned x = (a>>shift)&31, y = (b>>shift)&31;
                unsigned d = x>y ? x-y : y-x;
                if(d>*peak) *peak=d;
                *sse += d*d;
            }
        }
    }
    return *peak>6 || *sse>3*(bytes/2) ? -3 : 0;
}

/* Feed original and on-disc blocks to the same in-place path as the game. */
int check_block(unsigned char *buf, size_t capacity, const unsigned char *original,
                unsigned size, const unsigned char *packed, unsigned count) {
    dotr_model_extent_t e = {.offset = 0x80000000, .logical_bytes = size,
                             .stored_bytes = DOTR_ACTOR_LZ4_TAG | count}, wire;
    size_t offset, bytes;
    if(dotr_actor_block_layout(&e, &wire, &offset, &bytes) || bytes+32 > capacity ||
       bytes < size || (bytes | offset) % 32 || wire.logical_bytes != count ||
       wire.stored_bytes != ((count+2047)&~2047u) || offset + count > bytes)
        return -1;
    memset(buf, 0xa7, bytes+32);
    memcpy(buf+offset, packed, count);
    if(dotr_actor_block_expand(buf, size, buf+offset, count) || memcmp(buf, original, size))
        return -2;
    for(unsigned i=0; i<32; ++i)
        if(buf[bytes+i] != 0xa7)
            return -3;
    return (int)(bytes - ((size+31)&~31u));
}

#ifdef __sh__
extern const unsigned char blocks[], blocks_end[];
static _Alignas(32) unsigned char arena[330000];
volatile unsigned checks, failures;
__attribute__((noinline)) void finished(void) { __asm__ volatile(""); }
int main(void) {
    const unsigned char *p = blocks;
    while(p < blocks_end) {
        unsigned n, count;
        memcpy(&n, p, 4);
        memcpy(&count, p+4, 4);
        p += 8;
        ++checks;
        failures += check_block(arena, sizeof(arena), p, n, p+n, count) < 0;
        p += count + n;
    }
    dotr_model_extent_t e = {.offset=0x80000000, .logical_bytes=4096}, wire;
    size_t offset, bytes;
    unsigned bad[] = {1, 0x80000000, 0x80000801, 0x80001000, 0xffffffff};
    for(unsigned i=0; i<sizeof(bad)/sizeof(*bad); ++i) {
        e.stored_bytes = bad[i];
        ++checks;
        failures += !dotr_actor_block_layout(&e, &wire, &offset, &bytes);
    }
    ++checks;
    failures += !dotr_actor_block_expand(arena, 4096, "x", 1);
    finished();
    return 0;
}
#endif
