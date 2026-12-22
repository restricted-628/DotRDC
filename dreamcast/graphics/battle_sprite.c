#include "battle_sprite.h"
#include "dreamcast/geom_transform.h"
#include <errno.h>
#include <math.h>
#include <string.h>

/* Register-local transforms; no shared projection scratch or packet layout. */
int dotr_battle_sprite_project(const dotr_battle_sprite_t *s, const float matrix[16],
                               dotr_battle_sprite_quad_t *out) {
    if(!s || !matrix || !out || (unsigned)s->orientation >= 8 || s->model_texture >= 8)
        return -EINVAL;
    static const uint8_t corners[8][4] = {
        {0,1,2,3},{3,2,1,0},{1,0,3,2},{2,3,0,1},
        {2,0,3,1},{1,3,0,2},{3,1,2,0},{0,2,1,3},
    };
    float x=s->width, y=s->height;
    _Alignas(16) float p[4][4]={{-x,y,0,1},{x,y,0,1},{-x,-y,0,1},{x,-y,0,1}};
    dotr_geom_transform_points(p,matrix,p,4);
    dotr_battle_sprite_quad_t q;
    float sum=0;
    for(unsigned j=0;j<4;++j) {
        float w=p[j][3], inv=1.0f/w, sx=p[j][0]*inv, sy=p[j][1]*inv, z=p[j][2]*inv;
        if(!(sx>=0 && sx<=4095 && sy>=0 && sy<=4095 && z>=1 && z<=16777215))
            return 0;
        if(!(w>0) || !isfinite(inv)) return -ERANGE;
        const unsigned n=corners[s->orientation][j];
        const unsigned u=s->rect[0]+((n&1)?s->rect[2]:0);
        const unsigned v=s->rect[1]+((n&2)?s->rect[3]:0);
        q.vertex[j]=(dotr_battle_sprite_vertex_t){(uint16_t)(sx*16),(uint16_t)(sy*16),
            (u&1023)*16,(v&1023)*16,inv};
        sum+=w;
    }
    float key=sum*0.25f;
    if(!(key<2147483648.0f)) return -ERANGE;
    q.order=(int32_t)key;
    memcpy(q.rgba,s->rgba,4);
    q.model_texture=s->model_texture;
    *out=q;
    return 1;
}

static dotr_battle_sprite_capture_t *active;
extern void S_I_P_IN(void *,void *,void *,void *);

int dotr_battle_sprite_begin(dotr_battle_sprite_capture_t *s, dotr_battle_sprite_quad_t *quads,
                             size_t capacity) {
    if(active) return -EBUSY;
    if(!s || (!quads && capacity)) return -EINVAL;
    *s=(dotr_battle_sprite_capture_t){.quads=quads,.capacity=capacity};
    active=s;
    return 0;
}

void dotr_battle_sprite_record(const dotr_battle_sprite_t *sprite) {
    dotr_battle_sprite_capture_t *s=active;
    if(!s || s->error) return;
    if(!sprite) { s->error=-EINVAL; return; }
    float scale[3]={0.1f,0.1f,0.1f};
    _Alignas(16) float m[16];
    S_I_P_IN(m,scale,(void *)sprite->rotation,(void *)sprite->position);
    dotr_battle_sprite_quad_t q;
    int result=dotr_battle_sprite_project(sprite,m,&q);
    if(result<0) s->error=result;
    else if(result) {
        if(s->used==s->capacity) s->error=-ENOSPC;
        else s->quads[s->used++]=q;
    }
}

int dotr_battle_sprite_finish(dotr_battle_sprite_capture_t *s,int invocation,size_t *count) {
    if(!s || s!=active) return -ESTALE;
    active=NULL;
    if(invocation<0 || s->error) return invocation<0 ? invocation : s->error;
    if(!count) return -EINVAL;
    *count=s->used;
    return 0;
}
