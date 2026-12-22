/* Exercise each module's own compiled setup, both numeric tables, and the
 * random path. The oracle is read separately from that module's disc bytes. */
#include OUTLINE_MODULE
static const float retail[2][8][4] = {
#include "outline-points.inc"
};
static volatile unsigned cases,failures;
static void check(int ok) { ++cases; failures+=!ok; }
__attribute__((noinline)) int dotr_outline_result(void) { return failures!=0; }
int main(void) {
    Model_b013_01E001A0 model={0};
    model.w=64; model.h=32; model.fw=8; model.fh=16;
    for(int tex=0;tex<2;++tex) for(int t=0;t<4;++t) {
        const int type[]={1,5,6,3};
        Fx_b013_01E001A0 obj={0};
        obj.type=type[t]; model.tex=tex;
        for(int i=0;i<8;++i) obj.v[i].w=(float)(100+i);
        func_0019A5B0(7);
        check(OUTLINE_SETUP(&model,&obj,99,8)==0 && obj.kind==99 &&
              obj.scale==4 && obj.type==type[t]);
        func_0019A5B0(7);
        for(int i=0;i<8;++i) {
            const float *v=retail[t==1||t==2?0:1][i];
            /* For fw < fh the retail DIV.S at entry+0x130 divides fh by
             * fw, not fw by fh. With the integer texture path w > h. */
            float x=(tex?1.0f:2.0f)*4*v[0], y=(tex?0.5f:1.0f)*4*v[1], z=4*v[2];
            if(t==3) { x=func_0019A5C8()%30-15; y=4; z=func_0019A5C8()%30-15; }
            check(obj.v[i].x==x && obj.v[i].y==y && obj.v[i].z==z && obj.v[i].w==100+i);
        }
    }
    return dotr_outline_result();
}
