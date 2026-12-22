/* Execute the original overlay loop with identity rotations and a projection
 * observer. This tests sprite inputs/packet ordering, not the renderer. */
#include DOTR_TEST_MODULE

static volatile unsigned cases, failures;
static unsigned sprite, order, selector, sorted;
static const unsigned corners[8][4] = {
    {0,1,2,3},{3,2,1,0},{1,0,3,2},{2,3,0,1},
    {2,0,3,1},{1,3,0,2},{3,1,2,0},{0,2,1,3}
};
_Alignas(16) dotr_overlay_projection_work_t dotr_overlay_projection_work;
u8 *ExGetMyOT(void) { return 0; }
s32 ExAssignAlpha(void *p,s64 a) {
    (void)a;
    __builtin_memset((u8*)p+24,0,64);
    return 0;
}
s32 ExAssignTexture(void *p,void *t,s32 m) { (void)p;(void)t;(void)m;return 0; }
void OBJ_GsRGB_RGB_IN2(void *d,void *s) { (void)s;__builtin_memset(d,0,8); }
f32 Ex3d_GetLookVector(void *r) { __builtin_memset(r,0,32); return 0; }
void S_I_P_IN(void *m,void *s,void *r,void *p) { (void)m;(void)s;(void)r;(void)p; }
s32 PAINT_VECTOR_4TG_SET_IN(void *q,f32 w,f32 h) {
    failures += w!=2 || h!=2;
    __builtin_memset(q,0,64);return 0;
}
s32 MATRIX_XYZ_ININ_4(u8 *m,void *r,s32 a,s32 t) { (void)m;(void)r;(void)a;(void)t;return 0; }
int MATRIX_XYZ_ININ33(void *m,void *r,int a,int t) { (void)m;(void)r;(void)a;(void)t;return 0; }
s32 Ex3d_RotTransPersAuto(void *q,void *work,void *m,void *packet,f32 *depth) {
    (void)m;
    failures += work != dotr_overlay_projection_work || sprite >= 3;
    f32 *points=q;
    /* Values chosen so signed /20 gives exact integer results. */
    f32 factor=2+(sprite>>1);
    for(unsigned v=0; v<4; ++v) {
        failures += points[v*4]!=(-3+(int)sprite)*factor ||
                    points[v*4+1]!=(4-(int)sprite)*factor ||
                    points[v*4+2]!=(-1+(int)sprite)*factor;
        unsigned uv;__builtin_memcpy(&uv,(u8*)packet+24+16*v,4);
        unsigned want=0;
        if(selector<DOTR_TEST_UV_MODES) {
            unsigned c=corners[selector][v];
            want=((3+(c&1)*5)*16) | (((4+(c>>1)*7)*16)<<16);
        }
        failures += (uv & 0x3fff3fff) != want;
    }
    *depth=23; ++sprite;return 1;
}
void ExSortPrim(void *p,s32 target,s32 z) {
    (void)p;failures += target!=37 || z!=(order==0?23:order==1?0:-1);++sorted;
}
__attribute__((noinline)) int dotr_jitter_result(void) { return failures!=0; }
int main(void) {
    static DOTR_TEST_OBJ obj;
    static DOTR_TEST_ANIM anim;
    static s8 table[256];
    s16 rect[]={3,4,5,7};__builtin_memcpy(obj.b94,rect,8);
    obj.count=3;obj.target=37; anim.scale=2; anim.base=65;anim.size=2;
    for(int s=0;s<3;++s) {
        table[65+s]=(s-3)*20; table[165+s]=(4-s)*20;table[245+s]=(s-1)*20;
    }
    for(selector=0;selector<=8;++selector) for(order=0;order<3;++order) {
        obj.hC0=selector; sprite=sorted=0;
        DOTR_TEST_DRAW(&obj,&anim,order,table);
        failures += sprite!=3 || sorted!=3;++cases;
    }
    return dotr_jitter_result();
}
