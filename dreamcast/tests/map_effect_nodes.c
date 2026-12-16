/* Real selected map controllers and native packet stream. The device,
 * camera, RNG and outer scheduler are controlled by this SH-4 test. */
#include "../graphics/campaign_map_effects.c"
#include <math.h>

extern int dotr_play_c402(void *,int),dotr_play_c403(void *,int),dotr_play_c404(void *,int);
volatile unsigned cases,failures,ticks,motes,wakes,glows,peak_bytes,bad_line;
#define CHECK(x) do { ++cases; if(!(x)) { ++failures; if(!bad_line) bad_line=__LINE__; } } while(0)
_Alignas(32) unsigned char dotr_campaign_work[0x10000];
_Alignas(32) float D_00298BA0[13];
static _Alignas(32) unsigned char work[0x3000],packets[128*1024];
static unsigned id,seed,frame;
static int finished;
void func_00195108(void *p,int n) { memset(p,0,n); }
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u; return seed>>1; }
int func_001A23B0(float x) { return (int)x; }
float RhMath_SinI(int a) { return sinf((a&65535)*(6.283185307f/65536)); }
float RhMath_CosI(int a) { return RhMath_SinI(a+16384); }
float GCalc_Increase(float x,float n) { return x<n ? x/n : 1; }
float GCalc_Decrease(float x,float a,float b) { return x>b ? (x-a)/(b-a) : 1; }
float GCalc_Trans(int x,int n,int power) { (void)power; return (float)x/n; }
void GSet_RandVector(float *p,float s) {
    for(int i=0;i<3;++i) p[i]=s*((func_0019A5C8()>>23)-128);
    p[3]=1;
}
void RhGeom_UnitMatrix(float *m) {
    memset(m,0,64);
    for(int i=0;i<16;i+=5) m[i]=1;
}
void Ex3d_GetLookMatrixWithRoll(float *m) { RhGeom_UnitMatrix(m); }
void RhView_GetWorldScreenMatrix(void *m) {
    const float camera[16]={128,0,0,0,0,128,0,0,0,64,0,0,262144,262144,1280,128};
    memcpy(m,camera,64);
}
void RhGeom_MulMatrix(void *m,void *other) { (void)m; (void)other; }
void RhGeom_ScaleMatrix(void *m,void *v) { (void)m; (void)v; }
void GRot_Matrix(float *m,int angle,int axis) {
    if(axis==2) {
        m[0]=m[5]=RhMath_CosI(angle);
        m[1]=RhMath_SinI(angle);
        m[4]=-m[1];
    }
}

int dotr_map_effects_draw(const dotr_campaign_effect_capture_t *h) {
    if(!id) return h->before(h->context,1,401);
    int rc=h->before(h->context,1,id);
    if(rc) return rc;
    if(id==402 || id==403 || id==404) {
        int (*play)(void *,int)=id==402 ? dotr_play_c402 : id==403 ? dotr_play_c403 : dotr_play_c404;
        finished=play(work,frame ? -1 : 0);
        ++ticks;
    }
    return h->after(h->context,1,id,0);
}

static void test(unsigned card,unsigned end,unsigned *count) {
    id=card;
    *(uint16_t *)(dotr_campaign_work+0x1a4)=2;
    for(frame=0;frame<=end;++frame) {
        if(frame==end) {
            *(uint16_t *)(dotr_campaign_work+0x536c)=3;
            *(uint16_t *)(dotr_campaign_work+0x1c)=2;
        }
        if(frame==end-32) *(uint16_t *)(dotr_campaign_work+0x1a4)=3;
        dotr_field_packet_buffer_t out={packets,sizeof packets,0};
        CHECK(!dotr_map_fx_capture(&out,1728,1808));
        CHECK(!active && finished==(frame==end ? 8 : 0));
        if(!out.bytes) continue;
        CHECK(out.bytes>=160 && !(out.bytes-32 & 127));
        CHECK(!memcmp(packets,&media.headers[id-402],32));
        if(out.bytes>peak_bytes) peak_bytes=out.bytes;
        for(unsigned at=32;at<out.bytes;at+=128) {
            pvr_vertex_t *v=(void *)(packets+at);
            CHECK(v[3].flags==PVR_CMD_VERTEX_EOL && v[0].flags==PVR_CMD_VERTEX);
            CHECK((v[0].argb>>24) && !v[0].oargb && !v[1].oargb && !v[2].oargb && !v[3].oargb);
            CHECK(v[0].u>=0 && v[3].u<=1 && v[3].v-v[0].v==.5f);
            if(card==403) CHECK(v[0].v==.5f && v[0].z==1.f/128);
            else CHECK(v[3].u-v[0].u==.25f);
            ++*count;
        }
        if(failures) break;
    }
    CHECK(*count>0);
}

__attribute__((noinline)) int map_result(void) { return failures!=0; }
int main(void) {
    dotr_field_packet_buffer_t out={packets,128,0};
    CHECK(dotr_map_fx_capture(&out,0,0)==-EBUSY);
    media.ready=true;
    for(int i=0;i<3;++i) memset(media.headers+i,0x81+i,32);
    CHECK(dotr_map_fx_capture(&out,0,0)==-ENOTSUP);
    test(402,120,(unsigned *)&motes);
    test(403,98,(unsigned *)&wakes);
    test(404,133,(unsigned *)&glows);
    capture_t c={.quads=(void *)packets,.capacity=1};
    float m[16];
    RhGeom_UnitMatrix(m);
    CHECK(!before(&c,0,402));
    dotr_map_c402_mote((void *)m,0,0,5,0,255,128);
    CHECK(c.count==1);
    dotr_map_c402_mote((void *)m,0,0,5,0,255,128);
    CHECK(after(&c,0,402,0)==-ENOSPC && !active);
    const pvr_poly_hdr_t *h[]={media.headers};
    CHECK(effect_quad_finish(&out,packets,1,h)==-ENOSPC && !out.bytes);
    return map_result();
}
