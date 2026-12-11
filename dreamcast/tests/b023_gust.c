#include "b023_material.h"
#include <errno.h>
#include <string.h>

extern int reference_gust_step(void *,int),native_gust_step(void *,int);
static unsigned checks, errors, rng, extra, tail_changed, live, draws, matched, blur;
static unsigned texture_requests, ot_requests;
static uint8_t *work;
static _Alignas(32) uint8_t reference[0x8000],native[0x8000],initial_tail[0x300];
static dotr_battle_gust_quad_t expected[150], out[150];
static float camera[16],lens;
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)
int ShFx_isTimer(void *);
int observed_timer(void *p) {
    uintptr_t off=(uintptr_t)p-(uintptr_t)work;
    CHECK(off>=0x3c && (off-0x3c)%0x44==0);
    if(off>=0x2814) {
        ++extra;
        uint16_t before,after; memcpy(&before,p,2);
        ShFx_isTimer(p); memcpy(&after,p,2);
        tail_changed+=before!=after;
        return 0; /* No reference draw from table or stale bytes. */
    }
    ++live;
    return ShFx_isTimer(p);
}
int func_0019A5C8(void) { rng=rng*1664525u+1013904223u; return rng>>1; }
void *ExGetMyOT(void) { ++ot_requests; return (void *)42; }
int SzEffect_GetFrom(void) { return 2; }
int SzEffect_GetTarget(void) { return 5; }
int SzEffect_GetModelRot2(int id,void *p) { (void)p; CHECK(id==2); return 1; }
int SzEffect_SetRefID2(int id,int ref,int mode) { CHECK(id==2 && ((ref==28 && mode==1)||(ref==46 && !mode)));return ref; }
int SzEffect_GetRef2(int id,int ref,float *v) {
    CHECK(id==2 && ref==28); v[0]=1;v[1]=5;v[2]=4;v[3]=1;return 1;
}
int SzEffect_GetModelPos2(int id,float *v) {
    CHECK(id==5);v[0]=-1;v[1]=1;v[2]=30;v[3]=1;return 1;
}
int SzEffect_SetModelRgba2(int id,void *p) { CHECK(id==2 && *(uint32_t *)p==0x80808080u);return 1; }
int SzEffect_ReqMotionBlur2(int id,int duration,int mode,void *first,void *last,int enabled) {
    CHECK(id==2 && duration==8 && mode==1 && first && last && enabled==1); ++blur; return 1;
}
struct cue { uint16_t start,end; uint8_t motion,flags,rate,pad; int w; uint8_t a[4],b[4]; };
struct cue D_01E01100_b023[]={{185,190,8,1,0,0,1,{1,2,3,4},{2,3,4,5}},{0}};
float SzView_GetScreenDistance(int which) { CHECK(!which); return lens; }
void RhView_GetWorldScreenMatrix(void *p) { memcpy(p,camera,sizeof(camera)); }
int SzText_LoadRequest(int set,int idx) { CHECK((set==5 && !idx)||(set==4 && idx==15)); ++texture_requests;return 17; }
int ExAssignTexture(void *p,void *tex,int mode) { (void)p; CHECK(tex==(void *)17 && mode==1); return 0; }
int ExAssignAlpha(void *p,int64_t value) { (void)p; CHECK(value==0x44); return 0; }
int ExAssignClamp(void *p,int64_t value) { (void)p;(void)value;return 0; }
void ExSortPrim(void *p,int ot,uint32_t key) {
    const uint8_t *b=p;
    CHECK(ot==42 && draws<150);
    if(draws>=150) return;
    dotr_battle_gust_quad_t *q=expected+draws++;
    q->order=key; memcpy(q->rgba,b+16,4);
    for(unsigned j=0;j<4;++j) {
        const uint8_t *v=b+24+16*j;
        uint16_t uv[2]; uint32_t depth;
        memcpy(uv,v,4); memcpy(q->xy[j],v+8,4); memcpy(&depth,v+12,4);
        unsigned u=(uv[0]&16383)>>4, t=(uv[1]&16383)>>4;
        if(!j) { q->cell=(t/32)*4+(u/32); q->depth24=depth&0xffffff; }
        CHECK(u==(q->cell%4+(j&1))*32 && t==(q->cell/4+((j>>1)&1))*32);
        CHECK((depth&0xffffff)==q->depth24);
    }
}
/* Retail 8 MiB address decoding; no device register or VRAM access. */
int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
static dotr_b023_material_t material;
static void check_material(void) {
    pvr_txr_surface_t s={.vram=(void *)0xa4040000,.width=128,.height=64,
        .byte_size=8192,.capacity=8192,.data_size=8192,.mip_levels=1,
        .format=PVR_TXR_SURFACE_PAL8BPP,.layout=PVR_TXR_SURFACE_TWIDDLED};
    uint32_t pal[256];
    for(unsigned i=0;i<256;++i) pal[i]=(((i%61)*255+64)/128<<24)|0x123456;
    CHECK(!dotr_b023_bind(&material,&s,2,pal));
    for(unsigned i=0;i<256;++i) {
        CHECK((material.palette[i]&0xffffff)==0x123456);
        for(unsigned gain=0;gain<=240;++gain) {
            /* Final PVR gain vs authored texture*vertex, in 8-bit units. */
            int got=((material.palette[i]>>24)*gain+127)/255;
            int ideal=((i%61)*gain*255+8192)/16384;
            CHECK(got>=ideal-1 && got<=ideal+1);
        }
    }
    for(unsigned i=0;i<8;++i) {
        unsigned off=((i%4)*2+i/4)*1024;
        CHECK((material.cell[i].mode3&0x1fffffu)==
              pvr_to_pvr_txr_ptr((uint8_t *)s.vram+off));
    }
    pal[255]=0xff000000u;
    CHECK(dotr_b023_bind(&material,&s,2,pal)==-EBADMSG);
}
__attribute__((noinline)) void gust_result(void) { __asm__ volatile(""); }
int main(void) {
    check_material();
    unsigned ref_rng=938,nat_rng=938;
    dotr_battle_gust_capture_t capture;
    memset(reference,0x55,sizeof(reference));memset(native,0x55,sizeof(native));
    for(int t=0;t<=470;++t) {
        int code=t?-1:0;
        memset(camera,0,sizeof(camera));camera[0]=camera[5]=camera[10]=1;
        camera[12]=(t%13==0?1000:2000)*256; camera[13]=2048*256;
        camera[14]=500000;camera[15]=256+t%9; lens=640+t%160;
        unsigned old_extra=extra;
        rng=ref_rng;work=reference;live=draws=blur=0;
        int ref=reference_gust_step(work,code);
        ref_rng=rng;
        unsigned ref_blur=blur, ref_live=live;
        CHECK(extra-old_extra==((t>0 && t<470)?10u:0u));
        rng=nat_rng;work=native;live=blur=ot_requests=texture_requests=0;
        CHECK(!dotr_battle_gust_begin(&capture,out,150,camera,lens));
        size_t count=999;
        int rc=native_gust_step(work,code); nat_rng=rng;
        CHECK(!dotr_battle_gust_finish(&capture,0,&count));
        if(!t) memcpy(initial_tail,native+0x2814,sizeof(initial_tail));
        CHECK(!memcmp(native+0x2814,initial_tail,sizeof(initial_tail)));
        CHECK(!memcmp(reference,native,0x2814));
        CHECK(rc==ref && ref_rng==nat_rng && ref_blur==blur && ref_live==live);
        CHECK(!ot_requests && !texture_requests && count==draws);
        for(unsigned i=0;i<count && i<draws;++i) {
            CHECK(!memcmp(out[i].xy,expected[i].xy,sizeof(out[i].xy)));
            CHECK(!memcmp(out[i].rgba,expected[i].rgba,4));
            CHECK(out[i].cell==expected[i].cell && out[i].depth24==expected[i].depth24 &&
                  out[i].order==expected[i].order);
            dotr_b023_packet_t packet;
            CHECK(!dotr_b023_packet(&material,out+i,1600,1760,&packet));
            const dotr_battle_gust_quad_t *q=&expected[i];
            CHECK(packet.header.mode3==material.cell[q->cell].mode3);
            CHECK(packet.header.argb==((unsigned)q->rgba[3]<<24 |
                  (q->rgba[0]*255u+64)/128<<16 | (q->rgba[1]*255u+64)/128<<8 |
                  (q->rgba[2]*255u+64)/128));
            CHECK(packet.sprite.ax==q->xy[2][0]*0x1p-4f-1600 && packet.sprite.ay==q->xy[2][1]*0x1p-4f-1760 &&
                  packet.sprite.bx==q->xy[0][0]*0x1p-4f-1600 && packet.sprite.by==q->xy[0][1]*0x1p-4f-1760 &&
                  packet.sprite.cx==q->xy[1][0]*0x1p-4f-1600 && packet.sprite.cy==q->xy[1][1]*0x1p-4f-1760 &&
                  packet.sprite.dx==q->xy[3][0]*0x1p-4f-1600 && packet.sprite.dy==q->xy[3][1]*0x1p-4f-1760);
            CHECK(packet.sprite.az==q->depth24*0x1p-24f && packet.sprite.bz==packet.sprite.az &&
                  packet.sprite.cz==packet.sprite.az && packet.sprite.flags==PVR_CMD_VERTEX_EOL);
            CHECK(packet.sprite.auv==PVR_PACK_16BIT_UV(0,1) && packet.sprite.buv==PVR_PACK_16BIT_UV(0,0) &&
                  packet.sprite.cuv==PVR_PACK_16BIT_UV(1,0)); ++matched;
        }
    }
    CHECK(tail_changed && matched);
    size_t n=999; dotr_battle_gust_t a={.width=10,.blend=1};
    camera[12]=2000*256;camera[15]=256;
    CHECK(!dotr_battle_gust_begin(&capture,NULL,0,camera,lens));
    dotr_battle_gust_record(&a);
    CHECK(dotr_battle_gust_finish(&capture,0,&n)==-ENOSPC && n==999);
    CHECK(!dotr_battle_gust_begin(&capture,out,1,camera,lens));
    a.blend=0;
    dotr_battle_gust_record(&a);
    CHECK(dotr_battle_gust_finish(&capture,0,&n)==-ENOTSUP && n==999);
    gust_result();return errors!=0;
}
