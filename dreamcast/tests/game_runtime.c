/* Link the real setup functions from both independently compiled overlays.
 * The tables below are synthetic; the position, tile and counter code is not. */
#include "common.h"
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures+=!ok; }
typedef struct { float x,y; u8 pad[4], clear, kind; s16 variant; } Point;
typedef struct { u8 pre[12]; float scale; u8 mid[16]; Point point[60]; u8 tail[10]; s16 field; } Grid;
_Static_assert(sizeof(Point)==16 && __builtin_offsetof(Grid,point)==0x20 &&
               __builtin_offsetof(Grid,field)==0x3ea,"grid view");
int test_c518(void *scene, s32 flip, f32 scale);
int test_c533(void *scene, s32 flip, f32 scale);
static const s32 sequences[][5]={
    {0,1481765933,1085377743,1270216262,1191391529},
    {1481765933,1085377743,1270216262,1191391529,812669700},
    {1950583551,1904347508,668093517,1658550643,871423820},
    {642432918,1494862625,969154889,351229262,1915788584}
};
__attribute__((noinline)) int dotr_runtime_result(void) { return failures!=0; }
int main(void) {
    for(int j=0;j<5;++j) check(func_0019A5C8()==sequences[1][j]);
    const s64 seeds[]={0,1,-1,0x1234567880000000LL};
    for(int i=0;i<4;++i) {
        func_0019A5B0(seeds[i]);
        for(int j=0;j<5;++j) check(func_0019A5C8()==sequences[i][j]);
    }
    u8 bytes[48]; func_00195108(NULL,0);
    for(unsigned start=1;start<=4;++start) for(unsigned n=0;n<=38;++n) {
        __builtin_memset(bytes,0xa5,sizeof(bytes)); func_00195108(bytes+start,n);
        int ok=1; for(unsigned i=0;i<sizeof(bytes);++i) ok&=bytes[i]==((i>=start && i<start+n)?0:0xa5);
        check(ok);
    }
    for(int j=0;j<2;++j) for(int flip=0;flip<=1;++flip) {
        struct { u32 before; Grid scene; u32 after; } guarded;
        __builtin_memset(&guarded,0xcd,sizeof(guarded));
        Grid *g=&guarded.scene;
        check(!(j?test_c533:test_c518)(g,flip,2.0f));
        check(g->field==0 && g->scale==2 && guarded.before==0xcdcdcdcd && guarded.after==0xcdcdcdcd);
        for(unsigned i=0;i<60;++i) {
            /* Independent direct first/second-step expansion for seed i. */
            u64 a=0x5851f42d4c957f2dULL*i+1;
            u64 b=0x685f98a2018fade9ULL*i+0x5851f42d4c957f2eULL;
            Point *p=g->point+i;
            check(p->x==2*(1+(flip?9-i%10:i%10)) && p->y==-2*(int)(1+i/10));
            check(!p->clear && p->kind==((a>>32)&7) && p->variant==((b>>32)&0x7fffffff)%5);
            check(p->pad[0]==0xcd && p->pad[3]==0xcd);
        }
        /* Both modules leave the shared game stream at seed 59, draw two. */
        check(func_0019A5C8()==1253432121);
    }
    return dotr_runtime_result();
}
