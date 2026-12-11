#include "practice_c513.h"
#include "practice_effect_order.h"
#include "dreamcast/effect_radial_cell.h"
#include <errno.h>
#include <string.h>

extern void ref_frame(void *,void *,void *), native_frame(void *,void *,void *);
typedef struct { int kind,flags,type; float scale,center[4],outline[8][4]; } fan_t;
typedef struct { uint8_t pad[48]; float view[16]; } camera_t;
static unsigned checks,errors,draws,full,partial,empty,alpha;
static uint16_t expected[4][4][2];
static _Alignas(32) uint8_t buffer[640];
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
void RhView_GetWorldScreenMatrix(void *p) { (void)p; ++errors; }
int ExAssignAlpha(void *p,int64_t mode) { (void)p; CHECK((uint8_t)mode==0x48); return 0; }
int ExAssignClamp(void *p,int64_t val) { (void)p; CHECK((val&15)==10); return 0; }
int ExAssignTexture(void *p,void *tex,int mode) { (void)p; CHECK(!tex && mode==1); return 0; }
void ExSortPrim(void *packet,int ot,int key) {
    uint8_t *v=(uint8_t *)packet+16;
    CHECK(draws<4 && ot==41 && !key);
    if(draws>=4) return;
    for(unsigned j=0;j<4;++j,v+=24) {
        uint16_t uv[2]; memcpy(uv,v+8,4);
        CHECK((uv[0]&0x3fff)==(176+((j&1)?59:0))*16 && (uv[1]&0x3fff)==((j&2)?512:0));
        CHECK(v[0]==128 && v[1]==128 && v[2]==128 && v[3]==alpha);
        memcpy(expected[draws][j],v+16,4);
    }
    ++draws;
}
__attribute__((noinline)) void crest_result(void) { __asm__ volatile(""); }
int main(void) {
    dotr_radial_model_t a={.r={0,0,59,32,176,0,256,256},.color={128,128,128,0},
                            .flags=0x80001,.h4A=1,.h4E=1,.h52=999},b=a;
    dotr_practice_c513_t sink;
    camera_t cam={0}; cam.view[0]=cam.view[5]=cam.view[10]=cam.view[15]=1;
    cam.view[3]=1.0f/128;
    fan_t f={.type=1,.center={0,0,20,1},
             .outline={{-6,0},{-6,8},{0,8},{6,8},{6,0},{6,-8},{0,-8},{-6,-8}}},n;
    for(unsigned t=0;t<80;++t) {
        cam.view[12]=t%4==0?0:t%4==1?-60:90;
        cam.view[13]=60; alpha=(t%9)*16;
        a.color.a=b.color.a=alpha; draws=0; n=f;
        ref_frame(&a,&f,&cam);
        dotr_field_packet_buffer_t span={.packets=buffer,.bytes=32,.capacity=sizeof(buffer)};
        dotr_practice_c513_begin(&sink,&span,1,2);
        CHECK(!dotr_practice_c513_open(&sink));
        native_frame(&b,&n,&cam);
        CHECK(!dotr_practice_c513_close(&sink,0));
        CHECK(!memcmp(&a,&b,sizeof(a)) && !memcmp(&f,&n,sizeof(f)));
        CHECK(sink.count==(alpha?draws:0));
        if(draws==4) ++full; else if(draws) ++partial; else ++empty;
        for(unsigned i=0;i<sink.count && i<4;++i) {
            const pvr_vertex_t *v=(const void *)(buffer+32+i*DOTR_EFFECT_QUAD_BYTES);
            CHECK(sink.keys[i]==0 && sink.kinds[i]==DOTR_C604_QUAD_CREST);
            for(unsigned j=0;j<4;++j) {
                CHECK(v[j].x==expected[i][j][0]*0x1p-4f-1 && v[j].y==expected[i][j][1]*0x1p-4f-2);
                CHECK(v[j].u==((j&1)?59.0f/64:0) && v[j].v==((j&2)?1:0));
                CHECK(v[j].argb==(0xffffff|(((alpha*255+64)>>7)<<24)));
                CHECK(v[j].z==0xffffff*0x1p-24f);
            }
        }
        pvr_poly_hdr_t hdr[DOTR_C604_QUAD_COUNT]={0};
        memset(&hdr[DOTR_C604_QUAD_CREST],0x5a,sizeof(*hdr));
        if(sink.count) {
            span.capacity=32+sink.count*DOTR_EFFECT_QUAD_BYTES;
            CHECK(dotr_practice_c513_finish(&sink,hdr,hdr)==-ENOSPC && span.bytes==32);
            span.capacity=sizeof(buffer);
        }
        CHECK(!dotr_practice_c513_finish(&sink,hdr,hdr));
        CHECK(span.bytes==32+sink.count*DOTR_EFFECT_QUAD_BYTES+(sink.count?sizeof(*hdr):0));
        if(sink.count) CHECK(!memcmp(buffer+32,&hdr[DOTR_C604_QUAD_CREST],sizeof(*hdr)));
        for(unsigned i=0;i<sink.count;++i) {
            const pvr_vertex_t *v=(const void *)(buffer+32+sizeof(*hdr)+i*DOTR_EFFECT_QUAD_BYTES);
            for(unsigned j=0;j<4;++j) {
                CHECK(v[j].x==expected[sink.count-1-i][j][0]*0x1p-4f-1);
                CHECK(v[j].y==expected[sink.count-1-i][j][1]*0x1p-4f-2);
            }
        }
    }
    CHECK(full && partial && empty);
    crest_result(); return errors!=0;
}
