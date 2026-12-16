#include "screen_quad.h"
#include <stdint.h>
#include <string.h>

volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static unsigned calls, used, refuse;
static unsigned char bytes[160];
static _Alignas(32) dotr_screen_fade_t fade;

void pvr_poly_compile(pvr_poly_hdr_t *dst, const pvr_poly_cxt_t *src) {
    memset(dst, src->depth.comparison | (src->depth.write << 4), sizeof(*dst));
}

int pvr_prim(const void *data, size_t size) {
    ++calls;
    if(refuse) return -1;
    if(size > sizeof(bytes)-used) return -1;
    memcpy(bytes+used,data,size);
    used+=size;
    return 0;
}

__attribute__((noinline)) void fade_done(void) { __asm__ volatile(""); }

int main(void) {
    for(unsigned popup=0;popup<2;++popup) {
        pvr_poly_cxt_t c={0};
        c.depth.comparison=popup ? PVR_DEPTHCMP_GEQUAL : PVR_DEPTHCMP_ALWAYS;
        c.depth.write=popup ? PVR_DEPTHWRITE_ENABLE : PVR_DEPTHWRITE_DISABLE;
        pvr_poly_hdr_t header;
        pvr_poly_compile(&header,&c);
        dotr_prepare_screen_fade(&fade,&c);
        for(unsigned alpha=0;alpha<=255;++alpha) {
            unsigned char reference[sizeof(bytes)];
            uint32_t color=(alpha<<24) | (popup ? 0x254381 : 0);
            calls=used=0;
            CHECK(dotr_submit_screen_quad_uv(&header,color,640.f/1024,448.f/512)==0);
            CHECK(calls==2 && used==sizeof(bytes));
            memcpy(reference,bytes,sizeof(bytes));
            calls=used=0;
            CHECK(dotr_submit_screen_quad(&fade,color)==0);
            CHECK(calls==1 && used==sizeof(bytes));
            CHECK(!memcmp(reference,bytes,sizeof(bytes)));
        }
    }
    refuse=1;
    calls=used=0;
    CHECK(dotr_submit_screen_quad(&fade,0)==-1 && calls==1 && !used);
    fade_done();
    return 0;
}
