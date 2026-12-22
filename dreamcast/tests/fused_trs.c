/* Host reference comparison: same game source with and without fused TRS.
 * The runner supplies the original sine and geometry bodies. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_placement.h"
#include <sh4zam/shz_xmtrx.h>
#include "dreamcast/model_pose.h"

/* Drive the game's hierarchy directly with sampled node values. No track
 * interpolation or platform math beyond sqrt in this test. */
#include <stdlib.h>
#define dotr_model_motion_float(...) (abort(), 0)
#define dotr_model_motion_blend(...) (abort(), 0)
#define dotr_model_motion_pulse(...) (abort(), 0)
#include "../../src/render/dotr_model_volume.c"
#include "../../src/render/dotr_model_pose.c"
int dotr_f2i_sat(float value) { (void)value; abort(); }
float dotr_sqrtf(float value) { return sqrtf(value); }

extern void reference_view(float *, const float *, const dotr_model_placement_t *);
extern void RhGeom_GetScaleRotXYZTransMatrix(void *, void *, void *, void *);
static unsigned cases, failures;
static float peak;
static const float parent[16] = {
    1, -2, 0.25f, .5f, .125f, 1, -.25f, .25f,
    3, .5f, -.75f, -2, 256, 128, -64, 1
};

static void compare(const float *ref, const float *result, int exact) {
    ++cases;
    for(int i=0;i<16;i++) {
        float error=fabsf(ref[i]-result[i]);
        if(error > peak) peak=error;
        /* Bounds for this fixture's parent, scales, and pivot distances. */
        if(!isfinite(result[i]) || error > (exact ? 0 : (i<12 ? 0.00004f : 0.0004f))) {
            if(!failures) fprintf(stderr,"matrix %u lane %d: %.8g vs %.8g\n",cases,i,ref[i],result[i]);
            ++failures;
        }
    }
}

/* Compare the shortened visibility calculation with the full position
 * matrices, including the case where a node is excluded from the test. */
static void compare_volume(const dotr_model_pose_t pose[3], dotr_model_pose_node_t nodes[3]) {
    const dotr_model_volume_t v={
        .near_depth=1, .far_depth=400, .focal_distance=320,
        .width_over_aspect=640, .height_over_aspect=480,
        .guard_plane_squared=2046*2046+320*320,
        .width_plane_squared=320*320+320*320, .height_plane_squared=240*240+320*320
    };
    const dotr_model_node_sphere_t bounds[]={
        {{4,-8,16},2}, {{0,20,96},5}, {{-50,8,64},12}
    };
    int flags[3];
    for(int i=0;i<3;i++) {
        const float *c=bounds[i].center, *s=pose[i].cumulative_scale;
        float m[16], local[]={c[0],c[1],c[2],1}, view[4];
        dotr_model_pose_position(&pose[i],m);
        dotr_transform(m,local,view);
        flags[i]=dotr_model_volume_sphere(&v,view,bounds[i].radius*fmaxf(s[0],fmaxf(s[1],s[2])));
        if(dotr_model_pose_volume(pose+i,nodes+i,bounds+i,1,&v,1)!=flags[i])
            ++failures;
    }
    if(dotr_model_pose_volume(pose,nodes,bounds,3,&v,1)!=(flags[0]|flags[1]|flags[2]))
        ++failures;
    nodes[1].flags=0x8000;
    if(dotr_model_pose_volume(pose,nodes,bounds,3,&v,1)!=(flags[0]|flags[2]))
        ++failures;
}

static void compare_pose(const float *ref, const float *got, int angle) {
    dotr_model_pose_node_t nodes[]={
        {.parent=-1,.scale={1,2,.5f}},
        {.parent=0,.scale={2,.5f,1},.translation={1,2,-3},.rotation={angle,0,1744}},
        {.parent=1,.scale={.25f,1,2},.translation={2,1,3},.rotation={0,angle,0}}
    };
    const dotr_model_pose_motion_t rest={.kind=DOTR_MODEL_REST};
    dotr_model_pose_t a[3],b[3];
    if(!dotr_model_pose_build(a,nodes,3,ref,&rest,NULL) ||
       !dotr_model_pose_build(b,nodes,3,got,&rest,NULL)) abort();
    compare_volume(b,nodes);
    for(int i=0;i<3;i++) {
        float x[16],y[16];
        dotr_model_pose_position(a+i,x);
        dotr_model_pose_position(b+i,y);
        compare(x,y,0);
        if(memcmp(a[i].cumulative_scale,b[i].cumulative_scale,sizeof(a[i].cumulative_scale)))
            ++failures;
        for(int c=0;c<3;c++) for(int j=0;j<3;j++)
            if(!(fabsf(a[i].normal_basis[c][j]-b[i].normal_basis[c][j])<1e-9f))
                ++failures;
    }
}

static void check_inheritance(void) {
    dotr_model_pose_node_t nodes[]={
        {.parent=-1,.scale={1,2,.5f},.translation={1,2,3},.rotation={500,600,700}},
        {.parent=0,.scale={2,.5f,3},.translation={4,-5,6},.rotation={170,412,920}}
    };
    const dotr_model_pose_motion_t rest={.kind=DOTR_MODEL_REST};
    dotr_model_pose_t full[2], got[2];
    if(!dotr_model_pose_build(full,nodes,2,parent,&rest,NULL)) abort();
    for(unsigned mask=0;mask<8;mask++) {
        nodes[1].flags=mask;
        memset(got,0xa5,sizeof(got));
        if(!dotr_model_pose_build(got,nodes,2,parent,&rest,NULL)) abort();
        const dotr_model_pose_t *translation=&full[!(mask&1)];
        const dotr_model_pose_t *rotation=&full[!(mask&2)];
        const dotr_model_pose_t *scale=&full[!(mask&4)];
        if(memcmp(got[1].position_basis,rotation->position_basis,12*sizeof(float)) ||
           memcmp(got[1].normal_basis,rotation->normal_basis,sizeof(got[1].normal_basis)) ||
           memcmp(got[1].position_basis+12,translation->position_basis+12,4*sizeof(float)) ||
           memcmp(got[1].cumulative_scale,scale->cumulative_scale,sizeof(got[1].cumulative_scale)))
            ++failures;
    }
}

int main(void) {
    check_inheritance();
    shz_mat4x4_t saved, check;
    memcpy(&saved,parent,sizeof(saved));
    shz_xmtrx_load_4x4(&saved);
    uint32_t seed=17;
    for(int k=0;k<4160;k++) {
        dotr_model_placement_t p={
            .scale={-0.5f,1.25f,2},.position={6,-5,2},
            .pivot_offset={1,2,-4},.pivot_origin={-1,-2,4}
        };
        for(int i=0;i<3;i++) {
            seed=1664525u*seed+1013904223u;
            p.rotation[i]=k<64 ? ((k>>(2*i))&3)*16384 : (int)seed;
            p.local_rotation[i]=k<64 ? 0 : (int)(seed>>8);
        }
        _Alignas(16) float storage[17];
        float *m=storage+1; /* only 4-byte aligned */
        float local[16],expected[16],got[16];
        for(int mask=0;mask<8;mask++) {
            void *s=mask&1 ? p.scale : NULL;
            void *r=mask&2 ? p.rotation : NULL;
            void *t=mask&4 ? p.position : NULL;
            RhGeom_GetScaleRotXYZTransMatrix(local,s,r,t);
            dotr_multiply(expected,parent,local);
            memcpy(m,parent,64);
            dotr_apply_trs(m,m,s,r,t);
            compare(expected,m,k<64 || !r);
        }
        for(p.recenter=0;p.recenter<=1;p.recenter++) {
            reference_view(expected,parent,&p);
            dotr_model_to_view(got,parent,&p);
            compare(expected,got,k<64);
            compare_pose(expected,got,p.rotation[1]);
            memcpy(m,parent,64);
            dotr_model_to_view(m,m,&p);
            compare(got,m,1);
        }
        shz_xmtrx_store_4x4(&check);
        if(memcmp(&check,&saved,sizeof(saved))) ++failures;
    }
    printf("matrices=%u failures=%u max_abs=%g\n",cases,failures,peak);
    return failures!=0;
}
