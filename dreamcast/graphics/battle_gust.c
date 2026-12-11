#include "battle_gust.h"
#include "dreamcast/geom_transform.h"
#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_battle_gust_capture_t *active;

int dotr_battle_gust_begin(dotr_battle_gust_capture_t *s,dotr_battle_gust_quad_t *out,
                           size_t capacity,const float view[16],float lens) {
    if(active) return -EBUSY;
    if(!s || !view || (!out && capacity) || !isfinite(lens) || lens<=0) return -EINVAL;
    *s=(dotr_battle_gust_capture_t){.out=out,.capacity=capacity,.lens_scale=lens/800.0f};
    memcpy(s->view,view,sizeof(s->view));
    active=s;
    return 0;
}

void dotr_battle_gust_record(const dotr_battle_gust_t *g) {
    dotr_battle_gust_capture_t *s=active;
    if(!s || s->error) return;
    if(!g || g->model_texture || g->blend!=1 || g->orientation>=4 || (unsigned)g->frame>=8) {
        s->error=-ENOTSUP; return;
    }
    float p[4]={g->position[0],g->position[1],g->position[2],1.0f};
    dotr_geom_transform_batch(p,s->view,p,1);
    const float inv=1.0f/p[3], x=p[0]*inv, y=p[1]*inv, z=p[2]*inv;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return;
    const int cx=(int)(x*16),cy=(int)(y*16);
    if(cx<22528 || cx>43008 || cy<25600 || cy>39936) return;
    if(!(p[3]>0 && p[3]<4294967296.0f)) { s->error=-ERANGE; return; }
    const float w=(g->width/(p[3]/256.0f))*s->lens_scale;
    /* Stay within the signed conversion domain even for a corrupt emitter. */
    if(!(w>-2147400000.0f && w<2147400000.0f)) { s->error=-ERANGE; return; }
    if(s->used==s->capacity) { s->error=-ENOSPC; return; }
    const uint16_t xs[2]={(uint16_t)(int)(cx-w),(uint16_t)(int)(cx+w)};
    const uint16_t ys[2]={(uint16_t)(int)(cy-w),(uint16_t)(int)(cy+w)};
    static const uint8_t orientation[4][4]={{0,1,2,3},{2,0,3,1},{3,2,1,0},{1,3,0,2}};
    dotr_battle_gust_quad_t *q=s->out+s->used++;
    for(unsigned j=0;j<4;++j) {
        unsigned k=orientation[g->orientation][j];
        q->xy[j][0]=xs[k&1]; q->xy[j][1]=ys[k>>1];
    }
    q->cell=(uint8_t)g->frame;
    q->depth24=(uint32_t)z;
    q->order=(uint32_t)p[3];
    memcpy(q->rgba,g->rgba,sizeof(q->rgba));
}

int dotr_battle_gust_finish(dotr_battle_gust_capture_t *s,int invocation,size_t *count) {
    if(!s || active!=s) return -ESTALE;
    active=NULL;
    if(invocation<0 || s->error) return invocation<0 ? invocation : s->error;
    if(!count) return -EINVAL;
    *count=s->used;
    return 0;
}
