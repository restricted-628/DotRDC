/* Exercise the actual weather controllers and retained PVR span on SH-4.
 * Camera, unit and device endpoints are deterministic controls. */
#include "../graphics/battle_pool.c"
#include <math.h>

extern int dotr_play_c020(void *,int),dotr_play_c034(void *,int);
volatile unsigned cases,failures,ticks,drops,waves,bands,peak_bytes,bad_line;
#define CHECK(x) do { ++cases; if(!(x)) { ++failures; if(!bad_line) bad_line=__LINE__; } } while(0)
static unsigned seed,target,polls;
static uint8_t work[0x3460] __attribute__((aligned(32)));
static uint8_t storage[384*1024] __attribute__((aligned(32)));
static float camera[4][4]={{128,0,0,0},{0,128,0,0},{0,64,0,0},{262144,262144,1280,128}};

void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    CHECK(list==PVR_LIST_TR_POLY);
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,0x80,sizeof(*h));
}
void RhView_GetWorldScreenMatrix(void *m) { ++polls;memcpy(m,camera,64); }
void RhGeom_GetScaleRotXYZTransMatrix(void *m,void *s,void *r,void *t) {
    (void)m;(void)s;(void)r;(void)t;
}
void RhGeom_MulMatrix(void *m,void *other) { (void)m;(void)other; }
int SzEffect_GetTarget(void) { return target; }
int SzEffect_GetCardPos2(int id,void *p) { (void)id;memset(p,0,16);return 0; }
int SzDuel_GetUnitPos(int side,int unit,float *p) {
    (void)side;(void)unit;memset(p,0,16);return 0;
}
void func_00195108(void *p,int n) { memset(p,0,n); }
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u;return seed>>1; }
float func_001A6898(float v) { return cosf(v); }
float func_001A6A88(float v) { return sinf(v); }
static void run(unsigned card,unsigned code,int life) {
    seed=1234;polls=0;
    target=code&256;
    dotr_field_packet_buffer_t out={storage,sizeof storage,0};
    unsigned emitted=0,prior_waves=waves;
    for(int i=0;i<=life;++i) {
        ++ticks;
        out.bytes=0;
        CHECK(!dotr_battle_weather_begin(&out,1728,1824,card));
        CHECK(dotr_battle_weather_begin(&out,0,0,card)==-EBUSY);
        int rc=(card==20 ? dotr_play_c020 : dotr_play_c034)(work,i ? -1 : code&255);
        CHECK(rc==(i==life ? 8 : 0));
        unsigned n=pool.count;
        emitted+=n;
        CHECK(!dotr_battle_pool_finish(0));
        CHECK(out.bytes==(n ? 32+n*128 : 0));
        if(out.bytes>peak_bytes) peak_bytes=out.bytes;
        for(unsigned j=0;j<n;++j) {
            pvr_vertex_t *v=(void *)(storage+32+j*128);
            CHECK(v[0].flags==PVR_CMD_VERTEX && v[3].flags==PVR_CMD_VERTEX_EOL);
            CHECK(!v[0].oargb && !v[1].oargb && !v[2].oargb && !v[3].oargb);
            if(card==34) {
                CHECK(v[0].argb==v[1].argb && v[2].argb==v[3].argb);
                ++bands;
            } else if(v[0].argb!=v[1].argb) {
                CHECK(v[0].argb==v[2].argb && v[1].argb==v[3].argb);
                CHECK((v[0].argb>>24)==255 && (v[1].argb>>24)==0);
                ++drops;
            } else {
                /* Both wave radii get the same fading alpha. */
                CHECK(v[0].argb==v[2].argb && v[0].argb==v[3].argb);
                CHECK((v[0].argb>>24)<=192);
                ++waves;
            }
        }
        if(failures) break;
    }
    CHECK(emitted);
    if(card==20) {
        CHECK(polls==(unsigned)life+1);
        CHECK(code ? waves==prior_waves : waves>prior_waves);
    }
}

__attribute__((noinline)) int weather_result(void) { return failures!=0; }
int main(void) {
    run(20,0,90);
    run(20,3,90);
    run(34,2,43);
    run(34,256+9,43);
    CHECK(bands && drops && waves);
    dotr_weather_point_t line[2]={{0,0,0,1},{10,15,0,1}};
    dotr_weather_tint_t tint={255,128,0,255,0};
    dotr_field_packet_buffer_t out={storage,160,32};
    CHECK(dotr_battle_weather_begin(&out,0,0,65536+20)==-EINVAL);
    CHECK(!dotr_battle_weather_begin(&out,0,0,20));
    dotr_practice_c020_drop(line,&tint);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==32);
    CHECK(!dotr_battle_weather_begin(&out,0,0,34));
    dotr_practice_c020_drop(line,&tint);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL && out.bytes==32);
    const ripple_point_t quad[4]={{0,0,1},{16,0,1},{0,16,1},{16,16,1}};
    out.capacity=32+32+3*DOTR_EFFECT_QUAD_BYTES;
    CHECK(!dotr_battle_weather_begin(&out,0,0,34));
    weather_quad(quad,4,0xaa112233,0x88445566,3,false);
    CHECK(pool.count==3 && !pool.error);
    for(unsigned i=1;i<3;++i)
        CHECK(!memcmp(storage+32,storage+32+i*DOTR_EFFECT_QUAD_BYTES,DOTR_EFFECT_QUAD_BYTES));
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==out.capacity);
    out.bytes=32;
    CHECK(!dotr_battle_weather_begin(&out,0,0,34));
    weather_quad(quad,4,0,0,~0u,false);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==32);
    return weather_result();
}
