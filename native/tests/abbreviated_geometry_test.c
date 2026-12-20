#include <math.h>
#include <stdio.h>
#include <string.h>
static void trig(unsigned angle,float *s,float *c) {
    double a=angle*(6.28318530717958647692/65536.0);*s=sin(a);*c=cos(a);
}
#define ABBREVIATED_SINCOS trig
#include "abbreviated_impact_geometry.h"
static unsigned tick;
static void emit(const abbreviated_fx_quad_t *q,void *user) {
    (void)user;
    printf("{\"tick\":%u,\"kind\":%u,\"texture\":%u,\"alpha\":%u,\"rgb\":%u,\"vertices\":[",tick,q->kind,q->texture,q->alpha,q->rgb);
    for(unsigned i=0;i<4;++i) {
        const abbreviated_fx_vertex_t *v=&q->vertices[i];
        printf("%s[%.8f,%.8f,%.8f,%.8f,%.8f]",i?",":"",v->x,v->y,v->z,v->u,v->v);
    }
    puts("]}");
}
static void nothing(const abbreviated_fx_quad_t *q,void *p) {(void)q;(void)p;}
int main(void) {
    abbreviated_particles_t p={.seed=1};abbreviated_impact_t state=abbreviated_impact_begin(0,true,false);
    while(!state.done) {
        tick=state.tick+1;
        abbreviated_impact_frame_t f=abbreviated_impact_prepare(&p,&state);
        abbreviated_particles_t before=p;
        abbreviated_impact_geometry(&p,&f,emit,NULL);
        abbreviated_impact_geometry(&p,&f,nothing,NULL);
        assert(!memcmp(&p,&before,sizeof(p)));
        abbreviated_impact_step(&state);
    }
}
