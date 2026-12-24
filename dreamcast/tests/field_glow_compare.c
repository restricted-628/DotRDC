#include "practice_field_glow.h"
#include <errno.h>
#include <string.h>
extern void ref_frame(void *,void *),native_frame(void *,void *),ref_flash(void *),native_flash(void *);
typedef struct { int unused,flags; uint8_t bgra[4]; float height,points[4][4]; } body;
typedef struct { uint8_t pad[48]; float matrix[16]; } camera;
static unsigned checks,errors,rng,draws,refmode,mode[9],key[9],full,clipped;
static uint32_t expected[9][4],xy[9][4];
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
int func_0019A5C8(void) { rng=rng*1664525u+1013904223u; return rng>>1; }
int LkCheckFlag(int flags,int bit) { return ((unsigned)flags>>bit)&1; }
void RhView_GetWorldScreenMatrix(void *m) { (void)m; ++errors; }
int ExAssignAlpha(void *p,int64_t alpha) {
    (void)p; refmode=(uint8_t)alpha==0x88?2:(uint8_t)alpha==0x42?1:0; return 0;
}
void ExSortPrim(void *raw,int ot,int order) {
    (void)ot;
    if(draws>=9) { ++errors; return; }
    uint8_t *p=raw;
    unsigned i=draws++; mode[i]=refmode; key[i]=order;
    for(unsigned j=0;j<4;++j) {
        uint8_t *rgba=p+16+(p[0]==5?0:j*16);
        unsigned a=rgba[3]; uint32_t c=0xff000000;
        for(unsigned k=0;k<3;++k) {
            unsigned v=rgba[k]*a/128; c|=(v>255?255:v)<<(16-k*8);
        }
        expected[i][j]=c;
        memcpy(&xy[i][j],p+24+(p[0]==5?8:16)*j,4);
    }
}
static _Alignas(32) uint8_t output[2304];
static pvr_poly_hdr_t materials[3];
__attribute__((noinline)) void glow_result(void) { __asm__ volatile(""); }
int main(void) {
    camera cam={0}; float *m=cam.matrix; m[0]=m[5]=m[10]=m[15]=1;
    m[3]=1.0f/128; m[13]=80; m[14]=30;
    dotr_field_glow_t s;
    dotr_field_packet_buffer_t span={.packets=output};
    for(unsigned t=0;t<192;++t) {
        body r={.flags=(t%3==1?0x400:t%3==2?0x800:0)|(t&8?0x1000:0),
            .bgra={96,80,64,(t&1)?255:128},.height=-8,
            .points={{-24,8,-24,0},{24,8,-24,0},{24,8,24,0},{-24,8,24,0}}};
        m[12]=(t&16)?16:80; m[14]=(t&32)?-32:64;
        body n=r;
        draws=0; rng=t; ref_frame(&r,&cam); ref_flash(r.bgra); unsigned end=rng;
        span.bytes=32; span.capacity=sizeof(output); rng=t;
        CHECK(!dotr_field_glow_begin(&s,&span,3,5,materials,materials+1,materials+2));
        native_frame(&n,&cam); native_flash(n.bgra);
        CHECK(s.used==draws && draws<=9 && !s.error && r.flags==n.flags && rng==end);
        if(draws>1) ++full; else ++clipped;
        for(unsigned i=0;i<draws && i<s.used;++i) {
            CHECK(mode[i]==s.mode[i] && key[i]==s.keys[i]);
            for(unsigned j=0;j<4;++j) {
                /* The reference truncated each positive coordinate to 12.4. */
                float dx=s.v[i][j].x-((uint16_t)xy[i][j]*0x1p-4f-3);
                float dy=s.v[i][j].y-((xy[i][j]>>16)*0x1p-4f-5);
                CHECK(dx>=0 && dx<0x1p-4f);
                CHECK(dy>=0 && dy<0x1p-4f);
                CHECK(s.v[i][j].color==expected[i][j]);
            }
        }
        CHECK(!dotr_field_glow_finish(&s,0) && span.bytes>32);
        size_t required=span.bytes; span.bytes=32; span.capacity=required-1; rng=t;
        CHECK(!dotr_field_glow_begin(&s,&span,3,5,materials,materials+1,materials+2));
        native_frame(&n,&cam); native_flash(n.bgra);
        CHECK(dotr_field_glow_finish(&s,0)==-ENOSPC && span.bytes==32);
    }
    glow_result(); return errors!=0;
}
