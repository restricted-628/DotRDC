/* Run with the FTRV-capable SH simulator. Use exact dyadic operands for
 * matrix tests; FSCA is approximate, so compare it to independent libm. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <sh4zam/shz_xmtrx.h>
#include "dreamcast/geom_transform.h"
#include "dreamcast/native_math.h"

volatile unsigned cases, failures, first_line;
#define CHECK(v) do { ++cases; if (!(v)) { if (!failures) first_line=__LINE__; ++failures; } } while (0)

static void batches(void) {
    const float m[16]={1,2,3,4, -5,6,7,8, 9,10,-11,12, 13,14,15,-16};
    _Alignas(16) unsigned char matrix[72], bytes[34*16+24], ref[sizeof bytes];
    shz_mat4x4_t saved, after;
    const float sentinel[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    memcpy(&saved,sentinel,sizeof saved);
    shz_xmtrx_load_4x4(&saved);
    dotr_geom_draw_points(NULL,NULL,NULL,0);
    dotr_geom_draw_vectors(NULL,NULL,NULL,-1);
    for (unsigned mode=0;mode<2;mode++) {
        void (*draw)(void *,const void *,const void *,int)=mode ?
            dotr_geom_draw_points : dotr_geom_draw_vectors;
        void (*ordered)(void *,const void *,const void *,int)=mode ?
            dotr_geom_transform_points : dotr_geom_transform_batch;
        for (unsigned a=0;a<8;a++) for (unsigned b=0;b<8;b++) {
            memcpy(matrix+a,m,64);
            for (unsigned shift=0;shift<=16;shift+=16) {
                memset(bytes,0xa5,sizeof bytes);
                for (int i=0;i<34;i++) {
                    float p[4]={i-17,3-i,i*2,mode ? NAN : (float)(i&3)};
                    memcpy(bytes+b+16*i,p,16);
                }
                memcpy(ref,bytes,sizeof ref);
                /* Forward overlap feeds results back: keep them exact. */
                int n=shift ? 3 : 34;
                ordered(ref+b+shift,matrix+a,ref+b,n);
                draw(bytes+b+shift,matrix+a,bytes+b,n);
                shz_xmtrx_store_4x4(&after);
                CHECK(!memcmp(bytes,ref,sizeof bytes));
                CHECK(!memcmp(&saved,&after,sizeof saved));
            }
        }
    }
}

__attribute__((noinline)) int draw_result(void) { return failures!=0; }

int main(void) {
    batches();
    for (int i=-8192;i<=8192;i++) {
        float x=i*(0x1.921fb6p+2f/8192.0f);
        CHECK(fabsf(dotr_fx_sin(x)-sinf(x)) < 0.000001f);
        CHECK(fabsf(dotr_fx_cos(x)-cosf(x)) < 0.000001f);
        CHECK(dotr_sinf(x)==dotr_fx_sin(x));
        CHECK(dotr_cosf(x)==dotr_fx_cos(x));
        float y=i*(1.26f/8192.0f);
        /* The fade normalizes by tan(2pi/5); even before normalization
         * this bound is under 0.003 of an 8-bit alpha step. */
        CHECK(fabsf(dotr_tanf(y)-tanf(y)) < 0.000008f);
    }
    volatile float large=100000.0f, pole=0x1.921fb6p+0f;
    CHECK(dotr_sinf(large)==sinf(large));
    CHECK(dotr_cosf(-large)==cosf(-large));
    CHECK(dotr_tanf(pole)==tanf(pole));
    for (unsigned i=0;i<=1024;i++) {
        float v=(float)i;
        CHECK(dotr_sqrtf(v*v)==v);
        CHECK(dotr_fabsf(-v)==v);
    }
    return draw_result();
}
