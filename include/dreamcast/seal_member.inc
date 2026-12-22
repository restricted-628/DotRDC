/* Included after the two members' authored work types. These are the only
 * five draw families reached by their managers; the instance clocks, camera,
 * blackout and RNG continue to run in the original member. */
#include "dreamcast/seal_draw.h"

static void seal_emit(unsigned material,unsigned cell,unsigned alpha,const u64 xyz[4]) {
    dotr_seal_point_t q[4];
    for(unsigned i=0;i<4;i++) __builtin_memcpy(q+i,xyz+i,sizeof q[i]);
    dotr_practice_seal_quad(material,cell,alpha,q);
}

static void seal_board(Obj_c500_01E00630 *m,Strip_c500_01E00630 *s,Cam_c500_01E00630 *cam) {
    u64 xyz[6]={0};
    unsigned visible=0;
    for(unsigned i=0;i<6;i++) {
        Vec4f p={s->pos.x+s->pts[i].x,s->pos.y+s->pts[i].y,s->pos.z,1};
        float w;
        visible|=!!func_00205440(&p,cam->view,&xyz[i],&w)<<i;
    }
    for(unsigned i=0;i<2;i++) {
        unsigned mask=48u|(3u<<(2*i));
        if((visible&mask)==mask) {
            u64 quad[4]={xyz[i*2],xyz[4],xyz[i*2+1],xyz[5]};
            seal_emit(DOTR_SEAL_BOARD,0,m->color[3],quad);
        }
    }
    s->flags &= ~0xf00000;
}

static void seal_outline(SealModel *m,Fx_b013_01E004E0 *s,Cam_b013_01E004E0 *cam) {
    /* Both outlines and the C533 background have a single repeating cell.
     * Sampling and ticking occur once even when every sector clips. */
    m->r[0]=m->r[4]; m->r[1]=m->r[5];
    if(++m->h48>m->h4A) { m->h48=0; m->h50=0; }
    dotr_radial_projected_t shared[5];
    for(unsigned i=0;i<4;i++) {
        u64 xyz[4]={0}; float w[4];
        if(dotr_radial_project_sector(shared,i,&s->c,s->v,cam->view,xyz,sizeof(u64),w)==0xf00000)
            seal_emit(m->r[2]==64?DOTR_SEAL_BACK:DOTR_SEAL_OUTLINE,0,m->color.a,xyz);
    }
    s->flags &= ~0xf00000;
}

static void seal_ring(Ring_b001_01E03860 *s,Cam_b001_01E03860 *cam) {
    dotr_ring_edges_t cache;
    for(int i=0;i<30;i++) {
        u64 xyz[4]={0}; float w[4];
        if(dotr_ring_project_section(&cache,i,cam->view,&s->p0,&s->p1,
              &s->in[i],&s->out[i],xyz,sizeof(u64),w)==0xf00000)
            seal_emit(DOTR_SEAL_RING,0,s->color.a,xyz);
    }
    s->flags &= ~0xf00000;
}

static void seal_stars(SealStars *s,Cam_b000_01E03420 *cam) {
    for(unsigned i=0;i<64;i++) {
        float rot[16],w;
        u64 xyz[4]={0}; unsigned visible=0;
        func_0020C630(rot,&s->r[i]);
        for(unsigned j=0;j<4;j++) {
            Vec4f p;
            func_0020CDD0(&p,rot,&s->p[j]);
            visible+=!!func_00205440(&p,cam->view,&xyz[j],&w);
        }
        if(visible==4) seal_emit(DOTR_SEAL_STAR,0,s->color.a,xyz);
    }
    s->flags &= ~0xf00000;
}

static void seal_glyphs(Text_c518_01E02AC0 *s,Cam_c518_01E02AC0 *cam,float scale) {
    for(unsigned i=0;i<60;i++) {
        const Cell_c518_01E02AC0 *c=&s->cells[i];
        unsigned alpha=(s->flags&0x10000)?s->col[3]:c->a;
        s->u=s->u0+s->w*(c->ch%4); s->v=s->v0+s->h*(c->ch/4);
        if(!alpha) continue;
        float x[2]={c->x*scale,scale*(c->x+s->size)};
        float y[2]={c->y*scale,scale*(c->y-s->size)};
        u64 xyz[4]={0}; unsigned visible=0;
        for(unsigned j=0;j<4;j++) {
            Vec4f p={x[j&1],y[j>>1],10.f,1.f}; float w;
            visible+=!!func_00205440(&p,cam->m,&xyz[j],&w);
        }
        if(visible==4) seal_emit(DOTR_SEAL_GLYPH,c->ch,alpha,xyz);
    }
    s->flags &= ~0xf00000;
    for(int i=0;i<s->count;i++)
        s->cells[i].a=s->cells[i].a<128?s->cells[i].a+32:128;
    if(s->count<60) ++s->count;
    else s->flags|=0x10000;
}
