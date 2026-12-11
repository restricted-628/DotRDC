/* Compare the selected producer against the actual legacy UV writer/clock.
 * Control only the projection and submission endpoints: no device timing. */
#if defined(DOTR_C513_NATIVE)
#include "mod/c513.c"
#define radial func_01E00460_c513
#define G 0xd0
#define B 0x70
#else
#include "mod/c613.c"
#define radial func_01E00460_c613
#define G 0x70
#define B 0xd0
#endif

static unsigned mask, projected, count, refused, errors, checks;
static enum dotr_c513_material material;
static dotr_c513_quad_t captured[4];
#define CHECK(e) do { ++checks; if(!(e)) ++errors; } while(0)

s32 func_00205440(void *point, void *view, void *out, f32 *w) {
    (void)view;
    unsigned n = projected++;
    Vec4f *v = point;
    /* The center is the ninth projection. Include the actual input XY so
     * permuting the caller's points cannot pass by returning the same mask. */
    *(u64 *)out = (u16)(32768 + (int)v->x) |
                  ((u64)(u16)(32768 + (int)v->y) << 16);
    *w = 1.0f + v->z;
    return (mask >> n) & 1;
}

void dotr_practice_c513_quad(enum dotr_c513_material mat, const dotr_c513_quad_t *quad) {
    if(!quad) { ++refused; return; }
    CHECK(count < 4 && mat == material);
    if(count < 4) captured[count++] = *quad;
}

__attribute__((noinline)) void dotr_radial_result(void) { __asm__ volatile(""); }
int main(void) {
    for(int repeat = 0; repeat < 2; ++repeat) {
        dotr_radial_model_t m = {.r={128,0,32,32,176,32,256,256}, .flags=0x80001,
            .color={B,G,0x60,96}, .h4A=repeat, .h4C=1, .h4E=2, .h52=repeat ? 1 : 999};
        dotr_radial_model_t reference=m;
        Fx_b013_01E004E0 fx={.type=1}; Cam_b013_01E004E0 cam={0};
        for(int i=0;i<8;i++) fx.v[i]=(Vec4f){i+1,i+11,i+21,0};
        for(unsigned tick=0; tick<512; ++tick) {
            u64 packet[24]={0};
            mask=tick;
            LkAssignUVST(packet,&reference);
            /* The real packet supplies the chosen cell. */
            const u16 *uv=(const void *)((const u8 *)packet+24);
            const int legal=(uv[0]==176*16) && (uv[1]==32*16 || uv[1]==64*16);
            material=uv[1]==32*16 ? DOTR_C513_RADIAL0 : DOTR_C513_RADIAL1;
            projected=count=refused=0;
            radial(0,&m,&fx,&cam);
            CHECK(!__builtin_memcmp(&m,&reference,sizeof(m)));
            CHECK(projected==(legal?9u:0u) && refused==(unsigned)!legal);
            unsigned accepted=0;
            for(unsigned i=0;legal && i<4;++i) {
                unsigned idx[]={2*i+1,i<2?2u:6u,(i==1 || i==2)?4u:0u,8};
                unsigned need=1u<<8;
                for(unsigned j=0;j<3;++j) need|=1u<<idx[j];
                if((mask & need)!=need) continue;
                dotr_c513_quad_t *q=&captured[accepted++];
                CHECK(q->gain==96 && q->order_key==0);
                for(unsigned j=0;j<4;j++) {
                    unsigned k=idx[j]; const Vec4f *v=k==8?&fx.c:&fx.v[k];
                    CHECK(q->x[j]==32768+(int)v->x && q->y[j]==32768+(int)v->y &&
                          q->view_w[j]==1.0f+v->z);
                }
            }
            CHECK(count==accepted);
        }
        m.r[7]=0;reference=m;projected=count=refused=0;
        radial(0,&m,&fx,&cam);
        CHECK(refused==1 && !count && !projected && !__builtin_memcmp(&m,&reference,sizeof(m)));
    }
    dotr_radial_result(); return errors!=0;
}
