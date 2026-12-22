#include "practice_c611.h"
#include "dreamcast/c611_draw.h"
#include <errno.h>
#include <string.h>
#include <math.h>

extern int ref_frame(void *,int),native_frame(void *,int);
static unsigned checks,errors,rng,draws,matched,culled,c611_clipped_vertices;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static _Alignas(32) uint8_t old[0x2a0],port[0x2a0],packets[34*1024];
static pvr_poly_hdr_t mat[3];
static dotr_field_packet_buffer_t span;
static dotr_practice_c611_t capture;
static dotr_duel_effect_palette_t palette;
float D_01E01400_c611[4][4]={{-1,1,0,1},{1,1,0,1},{-1,-1,0,1},{1,-1,0,1}};
int func_0019A5C8(void) { rng=rng*1664525u+1013904223u; return rng>>1; }
void func_00195108(void *p,int n) { memset(p,0,n); }
void *ExGetMyOT(void) { return (void *)39; }
int LkInitTex2(int *t,int id) { CHECK(id==15); *t=0; return 0; }
int LkCheckFlag(int f,int b) { return (unsigned)f>>b&1; }
int LkInitCoordinate(void *p) { memset(p,0,112); return 0; }
void RhView_GetWorldScreenMatrix(void *unused) { (void)unused; ++errors; }
int LkChange2D(void *p,float x,float y) {
    float *m=(float *)((uint8_t *)p+48);
    memset(m,0,64);
    m[0]=m[5]=0.125f; m[10]=m[15]=1;
    m[12]=1900+x; m[13]=2000+y; m[14]=50;
    return 0;
}
int LkDecrBYTE(uint8_t *v,uint8_t dest,int step) {
    if(*v>dest) { int n=(int)*v-step; *v=n<dest?dest:n; } return *v;
}
int LkDecrFLOAT(float *v,float dest,float step) {
    if(*v>dest) { *v-=step; if(*v<dest) *v=dest; } return *v==dest;
}
int ExAssignAlpha(void *p,int64_t value) { (void)p; CHECK((uint8_t)value==0x48); return 0; }
int ExAssignTexture(void *p,void *tex,int mode) { (void)p; CHECK(!tex&&!mode); return 0; }
typedef struct { unsigned kind; uint16_t xy[4][2]; uint8_t rgba[4]; } record_t;
static record_t ref[258];
void ExSortPrim(void *p,int ot,int key) {
    const uint8_t *b=p;
    CHECK(ot==39 && key==0 && draws<258);
    if(draws>=258) return;
    record_t *rec=&ref[draws++];
    unsigned size=b[0];
    rec->kind=size==12?0:size==9?1:2;
    CHECK(size==5||size==9||size==12);
    memcpy(rec->rgba,b+16,4);
    for(unsigned j=0;j<4;++j) {
        const uint8_t *xy=size==5?b+24+8*j:size==9?b+32+16*j:b+32+24*j;
        memcpy(rec->xy[j],xy,4);
        if(size!=5) {
            uint16_t uv[2]; memcpy(uv,xy-8,4);
            const unsigned u=size==9?176+(j&2?31:0):142+(j&1?33:0);
            const unsigned v=size==9?64+(j&1?31:0):(j&2?63:0);
            CHECK((uv[0]&16383)==16*u && (uv[1]&16383)==16*v);
        }
    }
}
static void compare(void) {
    unsigned previous=3; size_t pos=32;
    for(unsigned i=draws;i>0;--i) {
        const record_t *r=ref+i-1;
        if(!r->rgba[3]) continue;
        unsigned k=r->kind;
        if(k!=2) {
            unsigned xmin=65535,xmax=0,ymin=65535,ymax=0;
            for(unsigned j=0;j<4;++j) {
                unsigned x=r->xy[j][0],y=r->xy[j][1];
                if(x<xmin) xmin=x;
                if(x>xmax) xmax=x;
                if(y<ymin) ymin=y;
                if(y>ymax) ymax=y;
            }
            if(xmax<1600*16 || xmin>(1600+640)*16 || ymax<(1760+16)*16 || ymin>(1760+464)*16) {
                ++culled; continue;
            }
        }
        if(previous!=k) {
            CHECK(pos+32<=span.bytes && !memcmp(packets+pos,mat+k,32));
            previous=k; pos+=32;
        }
        if(pos+128>span.bytes) { ++errors; return; }
        const pvr_vertex_t *v=(const void *)(packets+pos);
        for(unsigned j=0;j<4;++j) {
            CHECK(v[j].x==r->xy[j][0]*0x1p-4f-1600 && v[j].y==r->xy[j][1]*0x1p-4f-1760);
            CHECK(v[j].flags==(j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX) && v[j].z==0xffffff*0x1p-24f);
            if(k!=2) {
                const float u=k==0?(j&1?33.5f:.5f)/64:(j&2?31.5f:.5f)/32;
                const float t=k==0?(j&2?63.5f:.5f)/64:(j&1?31.5f:.5f)/32;
                CHECK(v[j].u==u && v[j].v==t);
                CHECK(v[j].argb==(0xffffffu|(((r->rgba[3]*255u+64)>>7)<<24)));
                CHECK(palette.wave_tint && !memcmp(palette.rgb,r->rgba,3));
            } else CHECK(v[j].argb==(0xff000000u|0x10101u*r->rgba[3]));
        }
        pos+=128; ++matched;
    }
    CHECK(span.bytes==pos);
}
static void open_capture(size_t cap) {
    span=(dotr_field_packet_buffer_t){.packets=packets,.bytes=32,.capacity=cap};
    palette=(dotr_duel_effect_palette_t){0};
    CHECK(!dotr_practice_c611_begin(&capture,&span,mat,mat+1,mat+2,1600,1760));
}
__attribute__((noinline)) void c611_result(void) { __asm__ volatile(""); }
int main(void) {
    for(unsigned i=0;i<3;++i) memset(mat+i,0x51+i,32);
    for(int t=-1;t<60;++t) {
        unsigned seed=rng;
        draws=0;
        int status=ref_frame(old,t<0?1:-1);
        unsigned next=rng; rng=seed;
        open_capture(sizeof(packets));
        CHECK(native_frame(port,t<0?1:-1)==status && (status==8)==(t==59));
        CHECK(rng==next && !dotr_practice_c611_end(&capture,&palette,0));
        /* Only the pointer to the member's own 256-byte table differs. */
        CHECK(!memcmp(old,port,0x7c) && !memcmp(old+0x80,port+0x80,sizeof(old)-0x80));
        compare();
    }
    /* A triangle crossing the projection guard must clip with finite UV.
     * Also refuse insufficient space without publishing a partial frame. */
    float m[16]={0}; m[0]=m[5]=m[10]=m[15]=1;
    int8_t table[256]={0};
    dotr_c611_draw_t d={.slash_view=m,.wave_view=m,.table=table,.slash_gain=128,
        .slash={{-10,10,5,1},{10,10,5,1},{-10,20,5,1},{10,20,5,1}}};
    open_capture(sizeof(packets));
    dotr_practice_c611_frame(&d);
    CHECK(!dotr_practice_c611_end(&capture,&palette,0));
    CHECK(palette.wave_tint && span.bytes==64+9*sizeof(pvr_vertex_t));
    for(size_t p=64;p<span.bytes;p+=32) {
        const pvr_vertex_t *v=(const void *)(packets+p);
        CHECK(isfinite(v->x)&&v->x>=-1600&&v->x<=-1590&&v->u>=17.0f/64 && v->u<=33.5f/64);
        ++c611_clipped_vertices;
    }
    open_capture(96); dotr_practice_c611_frame(&d);
    CHECK(dotr_practice_c611_end(&capture,&palette,0)==-ENOSPC && span.bytes==32 && !palette.wave_tint);
    CHECK(culled && matched+culled==3892);
    c611_result(); return errors!=0;
}
