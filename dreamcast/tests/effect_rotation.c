#include "common.h"

static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_rotation_result(void) { return failures != 0; }
int main(void) {
    /* Cardinal rotations only need these two entries. Distinct non-cardinal
     * entries make a wrong index observable; compare XYZ, never scratch W. */
    for (int offset=0; offset<4; ++offset) {
        _Alignas(4) u8 storage[91*sizeof(f32)+3];
        u8 *table=storage+offset;
        for (int i=0; i<=90; ++i) {
            f32 sample = i==0 ? 0.0f : i==90 ? 1.0f : -19.0f;
            __builtin_memcpy(table+sizeof(sample)*i,&sample,sizeof(sample));
        }
        for (int axis=0; axis<=3; ++axis) for (int turn=0; turn<4; ++turn) {
            f32 matrix[4][4],single[4]={1,2,3,4};
            int angles[4]={0,0,0,0};
            angles[axis==0?1:axis==1?0:2] = 65536+turn*90;
            for (int i=0; i<4; ++i)
                for (int j=0; j<4; ++j) matrix[i][j]=4*i+j+1;
            failures += dotr_rotate_rows(matrix, angles, axis, table)!=0;
            failures += dotr_rotate_row(single, angles, axis, (s32)table)!=0;
            for (int i=0; i<4; ++i) {
                f32 x=4*i+1,y=x+1,z=x+2;
                for (int n=0; n<turn; ++n) {
                    f32 old;
                    if (axis==0) { old=x; x=-z; z=old; }
                    if (axis==1) { old=y; y=z; z=-old; }
                    if (axis==2) { old=x; x=y; y=-old; }
                }
                failures += matrix[i][0]!=x || matrix[i][1]!=y || matrix[i][2]!=z;
                if (!i) failures += single[0]!=x || single[1]!=y || single[2]!=z;
            }
            ++cases;
        }
    }
    return dotr_rotation_result();
}
