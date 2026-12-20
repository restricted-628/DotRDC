#ifndef DOTR_PRACTICE_CLIP_H
#define DOTR_PRACTICE_CLIP_H
#include <assert.h>
#include <stdbool.h>
#include <dc/pvr_chunk_render.h>
#include "practice_assets.h"
/* These padded bounds enclose exported rest poses. Animated meshes must
 * supply fresh deformation bounds before using this admission shortcut. */
static inline bool practice_clip_bounds(const pvr_frustum_t *frustum,
                                       const point_t *minimum,const point_t *maximum,
                                       pvr_chunk_clip_policy_t *policy) {
    point_t lo=*minimum,hi=*maximum;
    pvr_frustum_classification_t result;
    assert(pvr_frustum_classify_aabb(frustum,&lo,&hi,&result)==0);
    *policy=result==PVR_FRUSTUM_INSIDE?PVR_CHUNK_CLIP_ASSUME_VISIBLE:PVR_CHUNK_CLIP_SPLIT;
    if(result==PVR_FRUSTUM_INTERSECT) {
        /* KOS publishes the 640x480 pixel clip through PVR_PCLIP_X/Y.
         * Leave screen-edge clipping to the rasterizer when the entire mesh
         * has safe positive W and bounded projected coordinates. Keep the
         * original near/far planes; never project eye-plane intersections.
         * The guard band limits coordinates even for an accidental bad view. */
        pvr_frustum_t guard=*frustum;
        guard.left=-1024;guard.top=-1024;guard.right=1664;guard.bottom=1504;
        pvr_frustum_classification_t guarded;
        assert(pvr_frustum_classify_aabb(&guard,&lo,&hi,&guarded)==0);
        if(guarded==PVR_FRUSTUM_INSIDE)*policy=PVR_CHUNK_CLIP_ASSUME_VISIBLE;
    }
    return result!=PVR_FRUSTUM_OUTSIDE;
}
static inline bool practice_clip_policy(unsigned model,const pvr_frustum_t *frustum,
                                       pvr_chunk_clip_policy_t *policy) {
    const float (*bounds)[3]=practice_model_bounds[model];
    point_t lo={bounds[0][0],bounds[0][1],bounds[0][2],1};
    point_t hi={bounds[1][0],bounds[1][1],bounds[1][2],1};
    return practice_clip_bounds(frustum,&lo,&hi,policy);
}
#endif
