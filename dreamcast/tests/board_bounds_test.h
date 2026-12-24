/* Included by actor_work.c to reuse its actual inline/paged AFS reader. */
#include "model_draw_bounds.h"
#include "dreamcast/native_math.h"
#include <math.h>

static size_t requested, shortened, skipped, evaluated, cases;
static size_t prefix(int slot, size_t count) {
    assert(slot == 20 && requested <= count);
    ++shortened;
    skipped += count-requested;
    return requested;
}

int dotr_f2i_sat(float x) { return (int)x; }
float dotr_sqrtf(float x) { return sqrtf(x); }
void RhGeom_RoationComplexInterpolate(int *out, int *a, int *b, float u, float v) { abort(); }

static void check_idle(FILE *file, const dotr_practice_actor_plan_t *p) {
    size_t bytes, packed;
    const size_t n = p->node_count;
    void *skeleton = member(file,p->body[DOTR_ACTOR_SKELETON],&bytes);
    assert(bytes==n*sizeof(dotr_model_pose_node_t) && n<=DOTR_ACTOR_MAX_NODES);
    const float *bounds = p->inline_bounds ? p->inline_bounds :
        member(file,p->body[DOTR_ACTOR_BOUNDS],&bytes);
    const dotr_model_node_sphere_t *spheres = (const void *)(bounds+1);
    const dotr_actor_motion_extent_t *clip = p->motion;
    void *motion = member(file,clip->extent,&bytes);
    dotr_model_motion_tracks_t tracks[DOTR_ACTOR_MAX_NODES];
    dotr_model_pose_t before[DOTR_ACTOR_MAX_NODES], after[DOTR_ACTOR_MAX_NODES];
    const dotr_model_volume_t volume = {
        .near_depth=1, .far_depth=1000, .focal_distance=320,
        .width_over_aspect=640, .height_over_aspect=480,
        .guard_plane_squared=2046*2046+320*320,
        .width_plane_squared=320*320+320*320, .height_plane_squared=240*240+320*320
    };
    dotr_model_placement_t placement = {.root_radius=spheres[0].radius};
    const unsigned reach = dotr_board_reach[p->physical_id];
    for(unsigned pass=0; pass<2; ++pass) {
        if(pass) {
            assert(!dotr_pack_actor_motion(motion,bytes,clip->channels,&packed));
            bytes=packed;
        }
        size_t bound=dotr_bind_motion_tracks(motion,bytes,clip->channels,pass,n,tracks);
        assert(bound);
        dotr_model_pose_motion_t anim = {.kind=DOTR_MODEL_FLOAT, .tracks={tracks},
            .track_count={bound}, .translation_factor=bounds[0]};
        for(unsigned i=0; i<12; ++i) {
            float x[]={0,80,250,500,900,1600};
            float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,250,1};
            m[12]=x[i%6]*(i<6 ? 1.f : -1.f);
            if(i>=6) {
                m[0]=0; m[2]=1.5f; m[5]=.5f; m[8]=-1; m[10]=0;
                m[14]=i==6 ? 8 : i==7 ? 1100 : 250;
            }
            anim.time[0]=(clip->frames-1)*(i/11.f);
            requested = i%3 == 0 ? 0 : i%3 == 1 ? 2 : n/2;
            dotr_model_bound_inputs_t in={.object_to_view=m,.placement=&placement,.volume=&volume,
                .slot=20,.coordinate_nodes=prefix};
            dotr_model_draw_bounds_t ref, got;
            assert(dotr_model_prepare_draw_bounds(&ref,&in,before,n,skeleton,spheres,n,&anim));
            size_t previous=shortened;
            in.idle_reach=reach;
            assert(dotr_model_prepare_draw_bounds(&got,&in,after,n,skeleton,spheres,n,&anim));
            int mask=DOTR_MODEL_VOLUME_VISIBLE;
            if(ref.volume_flags & mask) mask |= DOTR_MODEL_VOLUME_GUARD;
            assert(!((ref.volume_flags ^ got.volume_flags) & mask));
            assert(!memcmp(before,after,(shortened==previous?n:requested)*sizeof(*before)));
            ++cases;
            evaluated += n;
        }
    }
    free(motion);
    if(!p->inline_bounds) free((void *)bounds);
    free(skeleton);
}

static int idle_result(size_t plans) {
    printf("%zu plans %zu comparisons %zu early rejects %zu/%zu nodes skipped\n",
        plans,cases,shortened,skipped,evaluated);
    return !skipped;
}
