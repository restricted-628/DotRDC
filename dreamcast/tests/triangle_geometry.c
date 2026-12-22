/* Finite SH-4 geometry, real resident entry points. No module resources. */
#include "common.h"

static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures+=!ok; }
static int same(const void *a, const void *b, unsigned n) { return !__builtin_memcmp(a,b,n); }

__attribute__((noinline)) int dotr_triangle_result(void) { return failures!=0; }
int main(void) {
    /* The first two points define a midpoint; the last contributes 1/3 of
     * the displacement. W is a lane, not an implicit homogeneous constant. */
    Vec4f a={1,2,3,2}, b={5,6,1,4}, c={3,4,8,0}, centre={3,4,4,2};
    struct { u32 head; Vec4f out; u32 tail; } v={0xabcdef12,{0},0xfedcba98};
    func_00100F60(&v.out,&a,&b,&c);
    check(same(&v.out,&centre,16));
    check(v.head==0xabcdef12 && v.tail==0xfedcba98);
    for(unsigned j=0;j<3;++j) {
        Vec4f p[]={a,b,c};
        func_00100F60(&p[j],p,p+1,p+2);
        check(same(&p[j],&centre,16));
    }
    /* Each operation must read both whole operands before it starts
     * writing: the output deliberately overlaps both. */
    float values[]={1,2,3,4,5,6};
    float expected[][4]={{4,6,8,10},{-2,-2,-2,-2},{3,8,15,24}};
    void (*op[])(void *,void *,void *)={func_00187B00,func_00187B18,func_00187B30};
    for(unsigned j=0;j<3;++j) {
        float x[6]; __builtin_memcpy(x,values,sizeof(x));
        op[j](x+1,x,x+2);
        check(x[0]==1 && x[5]==6 && same(x+1,expected[j],16));
    }
    float x[]={1,2,3,4,5};
    func_00187B48(x+1,x,-2);
    check(same(x,(float[]){1,-2,-4,-6,-8},sizeof(x)));
    for(unsigned n=16;n<=64;n*=4) {
        u8 buf[72], ref[72];
        for(unsigned direction=0;direction<2;++direction) {
            for(unsigned i=0;i<72;++i) ref[i]=buf[i]=(u8)(i*93);
            unsigned from=direction?1:5,to=direction?5:1;
            u8 tmp[64];
            __builtin_memcpy(tmp,ref+from,n); __builtin_memcpy(ref+to,tmp,n);
            if(n==16) func_00187B90(buf+to,buf+from); else func_00187BA0(buf+to,buf+from);
            check(same(buf,ref,72));
        }
    }
    Vec4f pts[]={{0,0,0,4},{2,0,0,8},{2,3,0,9},{0,3,0,3}};
    struct { u32 head; float lanes[4]; u32 tail; } normal={9,{1,2,3,4},7};
    check(!func_00205E70(2,pts,normal.lanes) && same(normal.lanes,(float[4]){0},16));
    for(unsigned n=3;n<=4;++n) {
        check(func_00205E70(n,pts,normal.lanes) && normal.lanes[2]==1);
        check(normal.lanes[0]==0 && normal.lanes[1]==0 && normal.lanes[3]==0);
    }
    pts[1]=(Vec4f){0,3,0,8};
    check(func_00205E70(3,pts,normal.lanes) && normal.lanes[2]==-1);
    check(normal.head==9 && normal.tail==7);
    float m[16]={2,0,0,0, 0,-3,0,0, 0,0,4,0, 5,7,11,2};
    float point[4]={1,2,-1,2}, expected_point[]={12,8,18,4};
    func_001878E0(point,m,point);
    check(same(point,expected_point,16));
    float saved[16]; __builtin_memcpy(saved,m,64);
    func_001878E0(m+12,m,(float[]){1,2,-1,2});
    check(same(m+12,expected_point,16) && same(m,saved,48));
    /* The right columns are streamed, not snapshotted all at once. */
    float right[20]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1, 8,8,8,8};
    func_00187910(right+4,saved,right);
    for(unsigned i=0;i<5;++i) {
        float col[]={(float)(1u<<i),0,0,0}; check(same(right+4*i,col,16));
    }
    /* Offset aliases source translation; preserve its W and all basis columns. */
    func_00187B60(saved,saved,saved+12);
    check(same(saved,m,48) && same(saved+12,(float[]){10,14,22,2},16));
    return dotr_triangle_result();
}
