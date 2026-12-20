#include "abbreviated_card.h"
#include <dc/pvr_geometry.h>
/* Scoped adapter for the existing frame/art/font composer. It emits the
 * original layers directly, with no RTT, copied texture or per-frame heap.
 * The caller selects the presorted UI pass and owns front/back selection.
 * A positive-W full-card admission precedes any packet emission. */
static struct {
    matrix_t matrix;
    float height;
    bool active;
} card_projection;
static inline bool card_projection_begin(const matrix_t *matrix,float height) {
    assert(!card_projection.active&&height>=0&&height<=368);
    const pvr_vertex_t in[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=-128,.y=184},
        {.flags=PVR_CMD_VERTEX,.x=128,.y=184},
        {.flags=PVR_CMD_VERTEX,.x=-128,.y=-184},
        {.flags=PVR_CMD_VERTEX_EOL,.x=128,.y=-184}};
    pvr_vertex_t out[4] __attribute__((aligned(32)));
    pvr_geometry_stream_t stream={.vertices=in,.vertex_count=4,.stride=sizeof(in[0])};
    if(pvr_geometry_project(out,4,&stream,matrix,NULL)<0)return false;
    memcpy(&card_projection.matrix,matrix,sizeof(*matrix));
    card_projection.height=height;card_projection.active=true;return true;
}
static inline void card_projection_end(void) {
    assert(card_projection.active);card_projection.active=false;
}
static inline bool card_projection_quad(const pvr_poly_hdr_t *header,
 float x,float y,float w,float h,float u0,float v0,float u1,float v1,uint32_t color) {
    if(!card_projection.active)return false;
    abbreviated_card_quad_t q={x,y,w,h,u0,v0,u1,v1};
    if(!abbreviated_card_clip(&q,card_projection.height))return true;
    const pvr_vertex_t in[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=q.x-128,.y=184-q.y,.u=q.u0,.v=q.v0,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=q.x+q.w-128,.y=184-q.y,.u=q.u1,.v=q.v0,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=q.x-128,.y=184-q.y-q.h,.u=q.u0,.v=q.v1,.argb=color},
        {.flags=PVR_CMD_VERTEX_EOL,.x=q.x+q.w-128,.y=184-q.y-q.h,.u=q.u1,.v=q.v1,.argb=color}};
    pvr_vertex_t out[4] __attribute__((aligned(32)));
    pvr_geometry_stream_t stream={.vertices=in,.vertex_count=4,.stride=sizeof(in[0])};
    /* Convex card admission covers every composed layer. Keep reciprocal-W:
     * assigning a screen layer here would warp perspective-correct UVs. */
    assert(pvr_geometry_project(out,4,&stream,&card_projection.matrix,NULL)==0);
    /* Composed card layers belong to the ordered UI pass. Preserve W for
     * perspective UVs, but do not compare that tiny reciprocal depth against
     * world or other UI depth. PM1[31:29]=ALWAYS, bit26=no depth writes. */
    pvr_poly_hdr_t ordered=*header;
    ordered.mode1|=UINT32_C(0xe4000000);
    assert(pvr_prim(&ordered,sizeof(ordered))==0);
    assert(pvr_prim(out,sizeof(out))==0);return true;
}
