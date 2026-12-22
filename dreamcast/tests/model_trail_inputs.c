/* Compare a saved pose to an ordinary draw with the original temporary slot
 * substitutions. Only the view light and scene state are controlled. */
#include "practice_model_draw.h"
#include "dreamcast/model_material.h"
#include "actor_motion_pack.h"
#include <string.h>
#include <errno.h>

static _Alignas(16) uint8_t live[0x240], original[sizeof(live)];
void *modelSlots[84];
float D_00292FD0[4]={3,4,5,0}, D_00292FE0[4]={6,7,8,0};
int dotr_f2u_sat(float v) { return (int)v; }
int dotr_szview_capture_practice_light(dotr_practice_light_state_t *out,int set,float gain,int fog) {
    *out=(dotr_practice_light_state_t){.requested_set=set,.depth_fog=fog!=0,.depth_range={gain,10}};
    return 1;
}
static volatile unsigned checks,failures,first_failure;
#define CHECK(v) do { ++checks; if(!(v)) { if(!failures) first_failure=__LINE__; ++failures; } } while(0)
static void putf(unsigned off,float v) { memcpy(live+off,&v,4); }
/* Controlled interpolation endpoints. Exercise the production time lookup,
 * including fractional, exact and past-end samples, on both layouts. */
long long RhGeom_RotationInterpolate(int a,int b,float x,float y) {
    return (int)(a*x+b*y);
}
void RhGeom_RoationComplexInterpolate(int *o,int *a,int *b,float x,float y) {
    for(int i=0;i<3;i++) o[i]=(int)(a[i]*x+b[i]*y);
}
static void compare_rotations(const dotr_model_motion_tracks_t *raw,
                              const dotr_model_motion_tracks_t *packed) {
    for(unsigned i=0;i<18;i++) {
        float p[3]={0},s[3]={0};
        int a[3]={0},b[3]={0};
        dotr_model_motion_pulse(raw,i,7,p,a,s,1);
        dotr_model_motion_pulse(packed,i,7,p,b,s,1);
        CHECK(!memcmp(a,b,sizeof(a)));
        dotr_model_motion_float(raw,i+0.5f,7,p,a,s,1);
        dotr_model_motion_float(packed,i+0.5f,7,p,b,s,1);
        CHECK(!memcmp(a,b,sizeof(a)));
        dotr_model_motion_blend(raw,i+0.5f,0.25f,raw,17-i,0.75f,7,p,a,s,1);
        dotr_model_motion_blend(packed,i+0.5f,0.25f,packed,17-i,0.75f,7,p,b,s,1);
        CHECK(!memcmp(a,b,sizeof(a)));
    }
}
__attribute__((noinline)) int dotr_trail_result(void) { return failures!=0; }
int main(void) {
    static dotr_practice_actor_binding_t binding;
    static dotr_practice_model_asset_t asset;
    static dotr_practice_draw_view_t view;
    static dotr_model_motion_tracks_t tracks[2];
    static dotr_model_material_t materials[1];
    static _Alignas(32) uint8_t scratch[256];
    const float offset[]={-3,6,-9};
    const int raw[]={0,5, 0,-32768,70000,-10, 2,32767,70000,3,
                     6,16,70000,0, 7,-90,70000,100, 13,0,70000,12};
    int packed[sizeof(raw)/4];
    size_t used;
    memcpy(packed,raw,sizeof(raw));
    CHECK(!dotr_pack_actor_motion(packed,sizeof(raw),2,&used) && used<sizeof(raw));
    const dotr_practice_span_t resident[8] = {{packed,used},{packed,used}};
    const dotr_model_motion_tracks_t before={.rotation={raw+2,5}};
    const dotr_model_motion_tracks_t after={.rotation={packed+2,(uint32_t)packed[1]}};
    compare_rotations(&before,&after);
    /* Exercise each moving-axis mask with odd-count rows, including the
     * halfword of padding before the minima for odd row strides. */
    for(unsigned mask=1;mask<=7;mask++) {
        int keys[sizeof(raw)/4], rows[sizeof(raw)/4];
        memcpy(keys,raw,sizeof(raw));
        for(int k=0;k<5;k++)
            for(int a=0;a<3;a++)
                keys[3+4*k+a]=100-30*a+((mask & (1u<<a)) ? (a+1)*k : 0);
        memcpy(rows,keys,sizeof(keys));
        CHECK(!dotr_pack_actor_motion(rows,sizeof(rows),2,&used));
        CHECK((uint32_t)rows[1]==(DOTR_ROTATION_PACKED | (mask<<16) | 5u));
        const dotr_model_motion_tracks_t source={.rotation={keys+2,5}};
        const dotr_model_motion_tracks_t compact={.rotation={rows+2,(uint32_t)rows[1]}};
        compare_rotations(&source,&compact);
    }
    int wide[sizeof(raw)/4];
    memcpy(wide,raw,sizeof(raw));
    wide[3]--;
    CHECK(!dotr_pack_actor_motion(wide,sizeof(wide),2,&used) && used==sizeof(wide));
    CHECK(dotr_pack_actor_motion(wide,sizeof(wide)-4,2,&used)==-EBADMSG);
    dotr_practice_model_draw_t model={.asset=&asset,.packed=&binding,.list=PVR_LIST_TR_POLY};
    dotr_practice_model_work_t work={.materials=materials,.tracks=tracks,.track_capacity=2,
        .project={.pose=(void *)scratch,.vertices=(void *)scratch,.accepted=(void *)scratch,
                  .joint_storage=(void *)scratch,.pose_capacity=1}};
    asset.slot=7; asset.node_count=1; asset.translation_factor=7;
    /* The retained path unpacks scale-only materials without changing the
     * authored record. Diffuse red alone gates both gains. */
    dotr_model_material_record_t record = {.ambient={9,26,57}, .ambient_w=30,
        .diffuse={0,80,11}, .alpha=61, .ceiling={110,177,255}, .ceiling_w=33};
    asset.materials=(dotr_practice_span_t){&record,sizeof record};
    work.material_capacity=1;
    for(unsigned lit=0;lit<2;++lit) {
        record.diffuse[0]=lit ? 92 : 0;
        const dotr_model_material_record_t before_scale=record;
        dotr_model_material_record_t reference=record;
        const dotr_model_material_control_t control={.scale=1,.ambient_gain=1.25f,
            .diffuse_gain=0.75f,.ceiling_gain=1};
        dotr_model_adjust_material(&reference,&control);
        dotr_retained_draw_inputs_t inputs={.motion.kind=DOTR_MODEL_REST,
            .lighting.material_gain={control.diffuse_gain,control.ambient_gain}};
        dotr_practice_model_state_t prepared;
        CHECK(!dotr_practice_model_prepare(&prepared,&model,&view,&work,&inputs));
        CHECK(!memcmp(&record,&before_scale,sizeof record));
        CHECK(!memcmp(materials->ambient,reference.ambient,sizeof reference.ambient));
        CHECK(!memcmp(materials->diffuse,reference.diffuse,sizeof reference.diffuse));
        CHECK(!memcmp(materials->ceiling,reference.ceiling,sizeof reference.ceiling));
        CHECK(materials->alpha==reference.alpha);
    }
    for(unsigned i=0;i<2;i++){
        asset.motion[i].frames=14; asset.motion[i].channels=2;
        asset.motion[i].span.data=raw; asset.motion[i].span.bytes=sizeof(raw);
    }
    /* Short and long motions can share a skeleton. Check the caller's
     * published blend lengths, not just the raw row parser. */
    {
        dotr_model_motion_tracks_t rows[4];
        dotr_practice_model_work_t pair=work;
        pair.tracks=rows;
        pair.track_capacity=4;
        pair.project.pose_capacity=2;
        dotr_practice_model_asset_t two=asset;
        two.node_count=2;
        const uint32_t three_groups[]={0,0,0,0,0,0};
        two.motion[1].span=(dotr_practice_span_t){three_groups,sizeof(three_groups)};
        dotr_practice_model_draw_t draw=model;
        draw.asset=&two;
        dotr_retained_draw_inputs_t inputs={.motion={.kind=DOTR_MODEL_BLEND,.clip={0,1}}};
        dotr_practice_model_state_t prepared;
        CHECK(!dotr_practice_model_prepare(&prepared,&draw,&view,&pair,&inputs));
        CHECK(prepared.motion.track_count[0]==1 && prepared.motion.track_count[1]==2);
        CHECK(prepared.motion.tracks[0]==rows && prepared.motion.tracks[1]==rows+2);
        two.motion[1].span.bytes-=sizeof(uint32_t);
        CHECK(dotr_practice_model_prepare(&prepared,&draw,&view,&pair,&inputs)==-ENODATA);
    }
    for(unsigned n=0;n<128;n++) {
        modelSlots[7]=live;
        model.source=(dotr_retained_draw_source_t){.motion_mask=n%4,.root_center={-4,3,6},
                                                   .center_offset=n&4 ? offset : NULL};
        dotr_model_trail_t t={.model=7,.blend=n%4,.clip={0,(n&8)!=0},
            .rgba={40,60,80,n&16 ? 0 : 97},
            .transform={.position={3,4,5,1},.rotation={400,300,200},.local_rotation={10,11,12},
                        .scale={1,2,3,1}},.motion={{3,4,0.75f},{5,6,0.25f}}};
        memset(live,0,sizeof(live));
        live[0x1f2]=7; live[0x1f3]=4+(n&1); live[0x20c]=0xe2;
        live[0x1ff]=n%33; live[0x1fe]=1;
        putf(0x120,0.5f); putf(0x124,0.75f); putf(0x128,0.875f); putf(0x80,90);
        putf(0x1e4,1.25f); putf(0x1e8,2.25f);
        live[0x1f8]=0x0c; live[0x130]=9; live[0x131]=24; live[0x132]=48; live[0x133]=81;
        memcpy(original,live,sizeof(live));
        dotr_retained_draw_inputs_t want={0},got={0};
        dotr_duel_unit_filter_t wf={0},gf={0};
        memcpy(live,&t.transform,64); memcpy(live+0x198,t.motion,24); memcpy(live+0x1e0,t.clip,2);
        for(unsigned i=0;i<3;i++) live[0x12c+i]=t.rgba[2-i];
        live[0x12f]=t.rgba[3]; live[0x1f8]|=t.blend;
        CHECK(dotr_szmodel_capture_retained_draw(7,&want,&model.source));
        const float scale[3]={1.5f,2.25f,0.5f};
        dotr_retained_draw_inputs_t scaled={0},reference={0};
        CHECK(dotr_szmodel_capture_scaled_draw(7,&scaled,&model.source,scale));
        CHECK(!memcmp(live,&t.transform,64));
        for(unsigned i=0;i<3;++i) t.transform.scale[i]*=scale[i];
        memcpy(live,&t.transform,64);
        CHECK(dotr_szmodel_capture_retained_draw(7,&reference,&model.source));
        CHECK(!memcmp(&scaled.placement,&reference.placement,sizeof(scaled.placement)));
        for(unsigned i=0;i<3;++i) t.transform.scale[i]/=scale[i];
        memcpy(live,&t.transform,64);
        CHECK(dotr_szmodel_capture_unit_filter(7,&wf));
        dotr_practice_model_state_t baseline={0},candidate={0};
        asset.resident=NULL;
        CHECK(!dotr_practice_model_capture(&baseline,&model,&view,&work));
        asset.resident=resident;
        memcpy(live,original,sizeof(live));
        CHECK(dotr_szmodel_capture_trail_inputs(&t,&model.source,&got,&gf));
        CHECK(!memcmp(&want.placement,&got.placement,sizeof(got.placement)));
        CHECK(!memcmp(&want.lighting,&got.lighting,sizeof(got.lighting)));
        CHECK(!memcmp(&wf,&gf,sizeof(wf)) && want.motion.kind==got.motion.kind);
        CHECK(!memcmp(want.motion.clip,got.motion.clip,sizeof(got.motion.clip)) &&
              !memcmp(want.motion.frame,got.motion.frame,sizeof(got.motion.frame)) &&
              !memcmp(want.motion.weight,got.motion.weight,sizeof(got.motion.weight)));
        CHECK(!memcmp(live,original,sizeof(live)));
        modelSlots[7]=NULL; /* retries cannot fetch the slot */
        CHECK(!dotr_practice_model_prepare(&candidate,&model,&view,&work,&got));
        CHECK(!memcmp(&baseline.motion,&candidate.motion,sizeof(candidate.motion)) &&
              !memcmp(&baseline.placement,&candidate.placement,sizeof(candidate.placement)));
        CHECK(!dotr_szmodel_capture_trail_inputs(&t,&model.source,&got,&gf));
        modelSlots[7]=live; t.rgba[3]=120;
        if(n&32) live[0x20c]|=8;
        else if(n&64) live[0x1f2]=255;
        else live[0x20c]&=~2;
        CHECK(dotr_szmodel_capture_trail_inputs(&t,&model.source,&got,&gf) &&
              got.lighting.suppress_base_draw);
        live[0x1f2]=7; live[0x20c]=2;
        t.transform.scale[0]=t.transform.scale[2]=0;
        t.transform.scale[1]=n&1 ? 0.0000009f : 0.000001f;
        CHECK(dotr_szmodel_capture_trail_inputs(&t,&model.source,&got,&gf) &&
              got.lighting.suppress_base_draw==(bool)(n&1));
    }
    return dotr_trail_result();
}
