#include "common.h"

static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_length_result(void) { return failures != 0; }

int main(void) {
    static const struct { f32 x,y,z,length; } vectors[] = {
        {0,0,0,0}, {-0.0f,0,0,0}, {-3,4,0,5}, {2,-3,6,7},
        {-0.25f,0.5f,-0.5f,0.75f}, {0,0,-1024,1024}
    };
    union { u32 align; u8 raw[32]; } buf, before;
    for(unsigned v=0; v<sizeof(vectors)/sizeof(vectors[0]); ++v) {
        Vec4f pos={vectors[v].x,vectors[v].y,vectors[v].z,-999.0f};
        failures += func_0020D0E0(&pos) != vectors[v].length;
        ++cases;
        for(unsigned i=0; i<8; ++i) {
            __builtin_memset(&buf,0xff,sizeof(buf));
            __builtin_memcpy(buf.raw+i,&pos,12);
            before=buf;
            failures += func_0020D0E0(buf.raw+i) != vectors[v].length;
            failures += __builtin_memcmp(buf.raw,before.raw,sizeof(buf)) != 0;
            ++cases;
        }
    }
    return dotr_length_result();
}
