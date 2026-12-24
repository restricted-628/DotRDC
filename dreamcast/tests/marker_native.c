/* Actual member entries, native transform and retained TA encoder; controlled
 * camera and six distinguishable points per member, no display hardware. */
#include "practice_marker.h"
#include "../effects/marker_types.h"
#include <errno.h>
#include <string.h>

static unsigned checks, errors, tick;
#define CHECK(e) do { ++checks; if (!(e)) ++errors; } while (0)
Tri_c606_01E00080 D_01E00380_c606, D_01E00380_c607, D_01E00380_c608;
static dotr_marker_state *current;
Tri_c606_01E00080 D_01E00300_m000;
int dotr_play_m000(void *,int);
static int camera, ready;
static unsigned char opacity;
int SzEffect_IsModelStandby(void) { return ready; }
void SzEffect_GetModelRgba(unsigned char *color) { color[3]=opacity; }
static _Alignas(32) unsigned char buffer[32+32+6*32];
static pvr_poly_hdr_t hdr;
static dotr_practice_marker_t capture;
static dotr_field_packet_buffer_t span;
static void identity(float *m) {
    memset(m,0,16*sizeof(float)); m[0]=m[5]=m[10]=m[15]=1;
}
void SzEffect_GetPos(int i, void *p) { CHECK(i==camera); memset(p,0,16); }
void RhView_GetWorldScreenMatrix(void *m) { identity(m); }
void RhGeom_GetScaleRotXYZTransMatrix(void *m,void *scale,void *angles,void *pos) {
    CHECK(!scale && angles==current && pos && current->w4==0x800*(int)tick);
    identity(m);
}
void RhGeom_MulMatrix(void *dst,void *src) {
    (void)src; float *m=dst;
    /* w=z lets both submitted depths and screen-space inputs vary. */
    m[11]=1; m[15]=0;
}
static void begin(size_t capacity) {
    span=(dotr_field_packet_buffer_t){.packets=buffer,.capacity=capacity,.bytes=32};
    CHECK(dotr_practice_marker_begin(&capture,&span,&hdr,3,5)==0);
}
static void run(int (*step)(dotr_marker_state *,int), Tri_c606_01E00080 *tri, unsigned id) {
    dotr_marker_state s={0}; current=&s;
    begin(sizeof(buffer));
    CHECK(step(&s,0)==0 && s.timer==60 && !capture.invoked);
    CHECK(!dotr_practice_marker_finish(&capture,0) && span.bytes==32);
    for(tick=1;tick<=60;++tick) {
        unsigned depths[2]={2,1};
        if(tick%4==1) depths[0]=1;
        if(tick%4==2) depths[1]=4;
        if(tick%4==3) { depths[0]=8192; depths[1]=4096; }
        unsigned mask=tick%8;
        for(unsigned j=0;j<6;++j) {
            float w=depths[j/3];
            tri->v[j]=(dotr_marker_point_t){(40+id+j+0.09375f)*w,(80+j+(j%3==1))*w,w,0};
        }
        if(mask & 1) tri->v[tick%3].x=-100;
        if(mask & 2) tri->v[3+tick%3].y=-100;
        begin(sizeof(buffer));
        CHECK(step(&s,-1)==(tick==60?8:0) && s.timer==60-(int)tick);
        CHECK(capture.invoked && span.bytes==32);
        CHECK(!dotr_practice_marker_finish(&capture,0));
        unsigned order[2], n=0;
        if(!(mask&1)) order[n++]=0;
        if(!(mask&2)) order[n++]=1;
        if(n==2 && (depths[1]>=depths[0] || depths[1]>=4094)) { order[0]=1; order[1]=0; }
        CHECK(span.bytes==(n?64+96*n:32));
        if(n) CHECK(!memcmp(buffer+32,&hdr,32));
        const pvr_vertex_t *v=(void *)(buffer+64);
        for(unsigned i=0;i<n;++i) for(unsigned j=0;j<3;++j,++v) {
            unsigned k=order[i]*3+j;
            CHECK(v->x==37+id+k+0.09375f && v->y==75+k+(j==1) && v->z==1.0f/depths[order[i]]);
            CHECK(v->flags==(j==2?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
            CHECK(v->argb==(j==0?0xff802020u:j==1?0xff208020u:0xff202080u));
        }
    }
}
__attribute__((noinline)) void dotr_marker_result(void) { __asm__ volatile(""); }
int main(void) {
    memset(&hdr,0x5a,sizeof(hdr)); memset(buffer,0xa5,sizeof(buffer));
    run(dotr_c606_step,&D_01E00380_c606,6); run(dotr_c607_step,&D_01E00380_c607,7);
    run(dotr_c608_step,&D_01E00380_c608,8);
    float m[16]; identity(m);
    dotr_marker_point_t p[6];
    for(unsigned j=0;j<6;++j) p[j]=(dotr_marker_point_t){8,8,8,1};
    begin(sizeof(buffer));
    dotr_practice_marker_triangles(p,m);
    CHECK(!dotr_practice_marker_finish(&capture,0) && span.bytes==32);
    p[1].x+=0.0625f; p[2].y+=0.0625f;
    p[4].y+=0.0625f; p[5].x+=0.0625f;
    begin(sizeof(buffer)-1);
    CHECK(dotr_practice_marker_begin(&capture,&span,&hdr,0,0)==-EBUSY);
    dotr_practice_marker_triangles(p,m);
    CHECK(dotr_practice_marker_finish(&capture,0)==-ENOSPC && span.bytes==32);
    begin(sizeof(buffer)); dotr_practice_marker_triangles(p,m);
    CHECK(dotr_practice_marker_finish(&capture,-EIO)==-EIO && span.bytes==32);
    CHECK(dotr_practice_marker_finish(&capture,0)==-ESTALE);
    for(unsigned i=0;i<32;++i) CHECK(buffer[i]==0xa5);
    camera=1;
    dotr_marker_state s={1,2,3,4,5}; current=&s;
    begin(sizeof(buffer));
    CHECK(!dotr_play_m000(&s,0) && !(s.w0|s.w4|s.w8|s.wC) && s.timer==5);
    CHECK(!dotr_play_m000(&s,-1) && !s.w4 && !capture.invoked);
    CHECK(!dotr_practice_marker_finish(&capture,0) && span.bytes==32);
    ready=1;
    for(unsigned j=0;j<6;++j) {
        p[j].z=1;
        D_01E00300_m000.v[j]=p[j];
    }
    /* Both windings, exactly 1/256 pixel squared of doubled area. */
    const unsigned alphas[]={0,1,100,127,128,255};
    for(tick=1;tick<=sizeof alphas/sizeof *alphas;++tick) {
        opacity=alphas[tick-1];
        begin(sizeof(buffer));
        CHECK(!dotr_play_m000(&s,-1) && capture.invoked);
        CHECK(!dotr_practice_marker_finish(&capture,0) && span.bytes==sizeof(buffer));
        const pvr_vertex_t *v=(void *)(buffer+64);
        for(unsigned j=0;j<6;++j) {
            const dotr_marker_point_t *src=&p[(j+3)%6];
            CHECK(v[j].x==src->x-3 && v[j].y==src->y-5);
            CHECK((v[j].argb>>24)==(opacity>=128?255:2*opacity));
        }
    }
    dotr_marker_result(); return errors!=0;
}
