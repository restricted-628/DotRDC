/* Original operand load/store order, including in-place matrix products. */
#include "common.h"
extern f32 dotr_geom_current[16];
static volatile unsigned failures,cases;
__attribute__((noinline)) int dotr_matrix_product_result(void) { return failures!=0; }
/* Only transformed lanes may round differently. Require the rest of the
 * storage to remain untouched, including the implicit matrix. */
static int mismatched(const float *got, const float *want, int n, int start) {
    for (int i=0;i<n;i++) {
        if (i>=start && i<start+16) {
            if (!(__builtin_fabsf(got[i]-want[i])<0.00004f)) return 1;
        } else if (__builtin_memcmp(got+i,want+i,sizeof(float))) return 1;
    }
    return 0;
}
int main(void) {
    for(int reverse=0;reverse<2;++reverse) for(int placement=0;placement<5;++placement)
    for(int seed=0;seed<4;++seed) {
        _Alignas(16) f32 data[48], want[48], current[16], result[16], left[16];
        for(int i=0;i<48;++i) want[i]=data[i]=(int)((i*i+7*i+5*seed)%13)-6;
        for(int i=0;i<16;++i) dotr_geom_current[i]=current[i]=i%5-2;
        int d=12, s=placement==0?28:placement==1?12:placement==2?8:16;
        int implicit=placement==4;
        f32 *dest=implicit?current:want+d;
        f32 *r=reverse?dest:want+s;
        __builtin_memcpy(left,reverse?want+s:dest,sizeof(left));
        for(int c=0;c<4;++c) {
            f32 v[4]; __builtin_memcpy(v,r+4*c,sizeof(v));
            for(int row=0;row<4;++row) {
                f32 sum=0; for(int k=0;k<4;++k) sum+=left[row+4*k]*v[k];
                result[row+4*c]=sum;
            }
            if(!implicit) __builtin_memcpy(dest+4*c,result+4*c,sizeof(v));
        }
        if(implicit) __builtin_memcpy(current,result,sizeof(current));
        if(reverse) func_0020BCF0(implicit?0:(s32)(data+d),data+s);
        else func_0020BC00(implicit?NULL:data+d,data+s);
        failures+=mismatched(data,want,48,implicit?48:d);
        failures+=mismatched(dotr_geom_current,current,16,implicit?0:16);
        ++cases;
    }
    return dotr_matrix_product_result();
}
