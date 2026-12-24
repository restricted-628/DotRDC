/* Compile once per member without its native flag; exercise the original draw
 * and the new emitter against identical state. No renderer or disc required. */
#include DOTR_TEST_MODULE
#include "dreamcast/flame_emitter.h"
#include "dreamcast/c557_draw.h"
#define memcmp __builtin_memcmp
#define memcpy __builtin_memcpy

static _Alignas(16) unsigned char reference[0x150], candidate[0x150];
static Cam_b001_01E00A30 cam;
static Vec_b001_01E00A30 velocity = {1.02f, 1.02f, 1.02f, 1};
static unsigned seed, projections, submitted, next, checks, errors;
static dotr_c557_draw_t expected[16];
static float observed_w[4];
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)

int func_0019A5C8(void) { seed = seed*1664525u + 1013904223u; return seed >> 8; }
int dotr_f2u_sat(float w) { return (int)w; }
float RhMath_Cos(float unused) { (void)unused; ++errors; return 1; }
float RhMath_Sin(float unused) { (void)unused; ++errors; return 0; }
int ExAssignAlpha(void *p, s64 value) {
    (void)p;
    CHECK((u32)value==(TEST_FLAGS==0x485 ? 0x42 : TEST_FLAGS==0x81083 ? 0x44 : 0x48));
    return 0;
}
int ExAssignClamp(void *p, s64 value) { (void)p; (void)value; return 0; }
int ExAssignTexture(void *p, void *tex, int mode) { (void)p; (void)tex; (void)mode; return 0; }
int Ex3d_RotTransPers(void *point, void *view, void *dest, float *w) {
    float *p = point;
    CHECK(view == cam.view);
    unsigned x = (u16)(32000+(int)(16*p[0])), y = (u16)(31500+(int)(16*p[1]));
    u64 xyz = x | ((u64)y << 16);
    memcpy(dest, &xyz, sizeof(xyz));
    observed_w[projections++ % 4] = *w = 64+p[2];
    return projections % 19 != 0;
}

int dotr_effect_project_xy(const void *point, const void *view, float *x, float *y, float *w) {
    u64 xyz;
    if(!Ex3d_RotTransPers((void *)point, (void *)view, &xyz, w)) return 0;
    *x = (u16)xyz / 16.f;
    *y = (u16)(xyz >> 16) / 16.f;
    return 1;
}
void ExSortPrim(void *raw, int ot, int order) {
    Pkt_b001_01E00A30 *p = raw;
    CHECK(ot == 39 && submitted < 16);
    if(submitted >= 16) return;
    dotr_c557_draw_t *d = &expected[submitted++];
    d->r=p->v[0].r; d->g=p->v[0].g; d->b=p->v[0].b; d->gain=p->v[0].a;
    d->order=order;
    const unsigned u=(p->v[0].st >> 4) & 1023, v=(p->v[0].st >> 20) & 1023;
    d->cell = TEST_FLAGS == 0x81083 ? (u-128)/32+4*((v-192)/32) :
        TEST_FLAGS==3 ? u/24+5*(v/32) : TEST_FLAGS==0x87 ? u/32+4*(v/32) : v/16;
    for(unsigned j=0; j<4; ++j) {
        d->x[j]=p->v[j].x/16.f; d->y[j]=p->v[j].y/16.f; d->w[j]=observed_w[j];
    }
}
void dotr_practice_c557_draw(enum dotr_c557_kind kind, const dotr_c557_draw_t *d) {
    CHECK(d && next < submitted);
    if(d && next < submitted) {
        const dotr_c557_draw_t *e=&expected[next++];
        CHECK(kind == (TEST_FLAGS==3 ? DOTR_C523_TRAIL0+e->cell :
                       TEST_FLAGS==0x87 ? DOTR_C523_MOTE0+e->cell :
                       TEST_FLAGS==0x485 ? DOTR_C557_FLAME_SUB :
                       TEST_FLAGS==0x81083 ? DOTR_C557_FLAME_OVER : DOTR_C557_FLAME_ADD));
        CHECK(d->r==e->r && d->g==e->g && d->b==e->b && d->gain==e->gain);
        CHECK(d->cell==e->cell && d->order==e->order);
        CHECK(!memcmp(d->x,e->x,sizeof(d->x)) && !memcmp(d->y,e->y,sizeof(d->y)));
        CHECK(!memcmp(d->w,e->w,sizeof(d->w)));
    }
}
__attribute__((noinline)) void dotr_flame_result(void) { __asm__ volatile(""); }
int main(void) {
    Emit_b001_01E00A30 *e=(void *)reference;
    e->flags=TEST_FLAGS; e->count=TEST_COUNT; e->size=12; e->angle=3;
    e->w=e->h=16; e->color=(Src_b001_01E00A30){64,80,96,112};
    s16 *rect=(void *)(reference+0x20);
    rect[4]=240; rect[6]=rect[7]=256;
    if(TEST_FLAGS == 0x81083) {
        rect[2]=rect[3]=32; rect[4]=128; rect[5]=192; rect[6]=128;
    }
    s16 *range=(void *)(reference+0x136);
    range[0]=10; range[1]=20; range[3]=1; range[4]=7; range[5]=8;
    if(TEST_FLAGS==3 || TEST_FLAGS==0x87) {
        rect[2]=TEST_FLAGS==3 ? 24 : 32; rect[3]=32; rect[4]=0; rect[6]=128; rect[7]=64;
        range[5]=TEST_FLAGS==3 ? 10 : 6; range[4]=range[5]-1;
    }
    for(int i=0; i<e->count; ++i) {
        e->pts[i].life=-3*i; e->pts[i].x=i-6; e->pts[i].z=i+1;
    }
    memcpy(candidate, reference, sizeof(reference));
    for(unsigned frame=0; frame<90; ++frame) {
        const unsigned prior_seed=seed;
        projections=submitted=next=0;
        DOTR_REF_DRAW(39,&cam,e,&velocity);
        const unsigned old_calls=projections, new_seed=seed;
        seed=prior_seed; projections=0;
        dotr_practice_flame_emit(candidate,cam.view,(const float *)&velocity);
        CHECK(seed==new_seed && next==submitted && projections==old_calls);
        CHECK(!memcmp(reference,candidate,sizeof(reference)));
    }
    dotr_flame_result(); return errors!=0;
}
