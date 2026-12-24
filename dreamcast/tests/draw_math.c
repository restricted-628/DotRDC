/* Run with the FTRV-capable SH simulator. Compare computed lanes with
 * tolerances; compare untouched storage and register state byte-for-byte. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <sh4zam/shz_xmtrx.h>
#include "dreamcast/geom_transform.h"
#include "dreamcast/model_pose.h"
#include "dreamcast/native_math.h"
#include "model_vertex.h"
#include "model_palette.h"
extern void RhGeom_GetRotXYZMatrix(void *, void *);
extern float RhMath_SinI(int), RhMath_CosI(int), RhMath_Sin(float), RhMath_Cos(float);
extern float ref_sin_i(int), ref_cos_i(int), ref_sin(float), ref_cos(float);
extern void RhGeom_NormalizeVector(void *);
extern float RhGeom_GetVectorScalor(const void *);
extern void RhGeom_MulMatrix(void *, void *);

volatile unsigned cases, failures, first_line;
#define CHECK(v) do { ++cases; if (!(v)) { if (!failures) first_line=__LINE__; ++failures; } } while (0)

static int close_float(float got, float want, float limit) {
    return fabsf(got-want) <= limit*(1.0f+fabsf(want));
}

/* Independent of both native dispatch paths; preserve forward overlap. */
static void reference(void *dst, const void *matrix, const void *src, int n, int points) {
    float m[16], p[4], result[4];
    memcpy(m,matrix,sizeof m);
    for (int i=0;i<n;i++) {
        memcpy(p,(const unsigned char *)src+16*i,sizeof p);
        if (points) p[3]=1;
        for (int r=0;r<4;r++)
            result[r]=m[r]*p[0]+m[r+4]*p[1]+m[r+8]*p[2]+m[r+12]*p[3];
        memcpy((unsigned char *)dst+16*i,result,sizeof result);
    }
}

static void palette(void) {
    const float m[16]={1.25f,2,3,0, -5,6,7,0, 9,10,-11,0, 13,14,15,1};
    _Alignas(16) unsigned char buf[3*112+1], ref[sizeof buf];
    shz_mat4x4_t saved, after;
    memset(buf,0xa5,sizeof buf);
    for (int i=0;i<3;i++) for (int c=0;c<16;c++) {
        float v=(float)(i*16+c-21)*0.125f;
        memcpy(buf+1+112*i+4*c,&v,4);
    }
    memcpy(ref,buf,sizeof buf);
    shz_xmtrx_store_4x4(&saved);
    dotr_model_project_palette(buf+1,3,m);
    shz_xmtrx_store_4x4(&after);
    CHECK(!memcmp(&saved,&after,sizeof saved));
    for (int i=0;i<3;i++) {
        int off=1+112*i;
        reference(ref+off,m,ref+off,4,0);
        for (int c=0;c<16;c++) {
            float got,want;
            memcpy(&got,buf+off+4*c,4);
            memcpy(&want,ref+off+4*c,4);
            CHECK(close_float(got,want,2e-6f));
        }
        CHECK(!memcmp(buf+off+64,ref+off+64,48));
    }
}

static void batches(void) {
    const float m[16]={1,2,3,4, -5,6,7,8, 9,10,-11,12, 13,14,15,-16};
    _Alignas(16) unsigned char matrix[72], bytes[34*16+24], ref[sizeof bytes];
    shz_mat4x4_t saved, after;
    const float sentinel[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    memcpy(&saved,sentinel,sizeof saved);
    shz_xmtrx_load_4x4(&saved);
    dotr_geom_draw_points(NULL,NULL,NULL,0);
    dotr_geom_draw_vectors(NULL,NULL,NULL,-1);
    for (unsigned mode=0;mode<2;mode++) {
        void (*draw)(void *,const void *,const void *,int)=mode ?
            dotr_geom_transform_points : dotr_geom_transform_batch;
        for (unsigned a=0;a<8;a++) for (unsigned b=0;b<8;b++) {
            memcpy(matrix+a,m,64);
            for (unsigned shift=0;shift<=16;shift+=16) {
                memset(bytes,0xa5,sizeof bytes);
                for (int i=0;i<34;i++) {
                    float p[4]={i-17,3-i,i*2,mode ? NAN : (float)(i&3)};
                    memcpy(bytes+b+16*i,p,16);
                }
                memcpy(ref,bytes,sizeof ref);
                /* Forward overlap feeds results back into the next step. */
                int n=shift ? 3 : 34;
                reference(ref+b+shift,matrix+a,ref+b,n,mode);
                draw(bytes+b+shift,matrix+a,bytes+b,n);
                shz_xmtrx_store_4x4(&after);
                unsigned start=b+shift, end=start+16*n;
                CHECK(!memcmp(bytes,ref,start) && !memcmp(bytes+end,ref+end,sizeof bytes-end));
                for(unsigned i=start;i<end;i+=4) {
                    float got,want;
                    memcpy(&got,bytes+i,4);
                    memcpy(&want,ref+i,4);
                    CHECK(close_float(got,want,2e-6f));
                }
                CHECK(!memcmp(&saved,&after,sizeof saved));
            }
        }
    }
}

static void geometry(void) {
    const float m[16]={1.2f,2,3,0, -5,6,7,0, 9,10,-11,0, 13,14,15,1};
    unsigned char buf[72];
    for(unsigned align=0;align<8;align++) {
        float p[]={3,4,12,1},ref[16],got[16];
        memcpy(buf+align,p,sizeof p);
        CHECK(close_float(RhGeom_GetVectorScalor(buf+align),13,1e-6f));
        RhGeom_NormalizeVector(buf+align);
        memcpy(got,buf+align,sizeof p);
        for(int i=0;i<3;i++) CHECK(close_float(got[i],p[i]/13,2e-6f));
        CHECK(!memcmp(got+3,p+3,4));
        memcpy(buf+align,m,sizeof m);
        reference(ref,m,p,1,0);
        dotr_mat4_apply(p,buf+align,p);
        for(int i=0;i<4;i++) CHECK(close_float(p[i],ref[i],2e-6f));
        reference(ref,m,m,4,0);
        RhGeom_MulMatrix(buf+align,buf+align);
        memcpy(got,buf+align,sizeof got);
        for(int i=0;i<16;i++) CHECK(close_float(got[i],ref[i],2e-6f));
    }
}

static void skeleton(void) {
    const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    const float projection[16]={2,0,0,0, 0,3,0,0, 0,0,1,1, 11,-9,0,0};
    dotr_model_pose_node_t nodes[3]={
        {.parent=-1,.joint=1,.scale={1,1,1},.rotation={1850,-3740,1024}},
        {.parent=0,.joint=2,.scale={1,1,1},.rotation={-8192,0,4100},.translation={1,2,-3}},
        {.parent=1,.joint=3,.scale={1,1,1},.rotation={0,16384,-500},.translation={-2,5,7}}
    };
    dotr_model_pose_t pose[3];
    float alpha[4][16], parent[16];
    memcpy(parent,identity,sizeof parent);
    CHECK(dotr_model_pose_build_fast(pose,nodes,3,identity,identity));
    CHECK(dotr_model_prepare_alpha_palette(alpha,4,pose,nodes,3,projection));
    for (int i=0;i<3;i++) {
        float local[16], projected[16];
        RhGeom_GetRotXYZMatrix(local,nodes[i].rotation);
        memcpy(local+12,nodes[i].translation,3*sizeof(float));
        reference(parent,parent,local,4,0);
        reference(projected,projection,parent,4,0);
        for (int k=0;k<16;k++) {
            CHECK(close_float(pose[i].position_basis[k],parent[k],4e-6f));
            CHECK(close_float(alpha[i+1][k],projected[k],8e-6f));
        }
        for (int c=0;c<3;c++) for (int r=0;r<3;r++)
            CHECK(close_float(pose[i].normal_basis[c][r]*32760.0f,parent[4*c+r],4e-6f));
    }
    const float scale[3]={1.5f,-0.75f,0.25f};
    memcpy(pose[2].cumulative_scale,scale,sizeof scale);
    dotr_model_pose_position(&pose[2],pose[2].position_basis);
    for (int i=0;i<16;i++)
        CHECK(close_float(pose[2].position_basis[i],parent[i]*(i<12 ? scale[i/4] : 1),4e-6f));
}

static void point_light(void) {
    dotr_model_point_joint_t joint={0};
    dotr_model_point_t method={0};
    for(int i=0;i<4;i++)
        joint.joint.position[i][i]=method.view_to_screen[i][i]=1;
    joint.normal_view[0][0]=1.0f/32760;
    const dotr_model_material_t material={.diffuse={255,255,255},.ceiling={255,255,255},.alpha=255};
    method.light=(dotr_model_point_light_t){.rgb={1,-1,0.5f},.attenuation_offset=1,.attenuation_slope=0.01f};
    for(int i=-80;i<=80;i++) {
        dotr_model_influence_t input={.normal={32760},.weight=4096};
        dotr_model_vertex_t v;
        method.light.view_position[0]=i;
        method.light.view_position[1]=i ? 7 : 0;
        CHECK(dotr_model_point_vertex(&method,&joint,1,&input,1,false,&material,&v));
        float d=sqrtf(i*i+49.0f), response=i ? (i/d)*(1-d*0.01f) : 0;
        for(int ch=0;ch<3;ch++) {
            int want=(int)(255*fmaxf(0,response*method.light.rgb[ch]));
            CHECK(v.rgba[ch]>=want-1 && v.rgba[ch]<=want+1);
        }
    }
}

__attribute__((noinline)) int draw_result(void) { return failures!=0; }

int main(void) {
    batches();
    palette();
    geometry();
    skeleton();
    point_light();
    for (int phase=-32768;phase<32768;phase++) {
        CHECK(fabsf(RhMath_SinI(phase)-ref_sin_i(phase)) < 1e-6f);
        CHECK(fabsf(RhMath_CosI(phase)-ref_cos_i(phase)) < 1e-6f);
    }
    for (int i=-256;i<=256;i++) {
        float angle=i*0.037f;
        CHECK(fabsf(RhMath_Sin(angle)-ref_sin(angle)) < 1e-6f);
        CHECK(fabsf(RhMath_Cos(angle)-ref_cos(angle)) < 1e-6f);
    }
    for(int i=-128;i<=128;i++) {
        const float x=i/128.0f;
        CHECK(fabsf(dotr_asinf(x)-asinf(x))<=8.2e-6f);
        for(int j=-8;j<=8;j++)
            CHECK(fabsf(dotr_atan2f(x,j)-atan2f(x,j))<=1.45e-5f);
        CHECK(fabsf(dotr_fmodf(x*12,6.2831855f)-fmodf(x*12,6.2831855f))<2e-6f);
        for(int p=0;p<=6;p++) CHECK(close_float(dotr_powf(x,p),powf(x,p),2e-6f));
    }
    for (int i=-8192;i<=8192;i++) {
        float x=i*(0x1.921fb6p+2f/8192.0f);
        CHECK(fabsf(dotr_fx_sin(x)-sinf(x)) < 0.000001f);
        CHECK(fabsf(dotr_fx_cos(x)-cosf(x)) < 0.000001f);
        CHECK(fabsf(dotr_sinf(x)-sinf(x)) < 0.000001f);
        CHECK(fabsf(dotr_cosf(x)-cosf(x)) < 0.000001f);
        float y=i*(1.26f/8192.0f);
        /* The fade normalizes by tan(2pi/5); even before normalization
         * this bound is under 0.003 of an 8-bit alpha step. */
        CHECK(fabsf(dotr_tanf(y)-tanf(y)) < 0.000008f);
    }
    volatile float large=100000.0f, pole=0x1.921fb6p+0f;
    CHECK(close_float(dotr_sinf(large),sinf(large),1e-6f));
    CHECK(close_float(dotr_cosf(-large),cosf(-large),1e-6f));
    CHECK(close_float(dotr_tanf(pole),tanf(pole),1e-6f));
    for (unsigned i=0;i<=1024;i++) {
        float v=(float)i;
        CHECK(close_float(dotr_sqrtf(v*v),v,1e-6f));
        CHECK(close_float(dotr_fabsf(-v),v,1e-6f));
    }
    return draw_result();
}
