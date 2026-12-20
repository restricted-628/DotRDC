#include "abbreviated_destruction.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned bits(float f){unsigned u;memcpy(&u,&f,4);return u;}
static void print_state(const abbreviated_destruction_t *p) {
    printf("{\"seed\":%u,\"sides\":[",p->seed);
    for(unsigned k=0;k<2;++k) {
        const abbreviated_destruction_side_t *s=&p->sides[k];
        printf("%s{\"cy\":%u,\"alpha\":%u,\"small_alpha\":%u,\"flames\":[",k?",":"",bits(s->cy),s->alpha,s->small_alpha);
        for(unsigned i=0;i<16;++i){const abbreviated_flame_t *f=&s->flames[i];printf("%s[%u,%u,%u,%u]",i?",":"",bits(f->x),bits(f->y),f->frame,f->timer);}
        printf("],\"flakes\":[");
        for(unsigned i=0;i<256;++i){const abbreviated_flake_t *f=&s->flakes[i];printf("%s[%u,%u,%u,%u,%d]",i?",":"",bits(f->x),bits(f->y),f->alpha,f->frame,f->tick);}
        printf("]}");
    }
    printf("]}");
}
static void emit(const abbreviated_destruction_quad_t *q,void *user) {
    unsigned *count=user;printf("%s{\"kind\":%u,\"side\":%u,\"frame\":%u,\"alpha\":%u,\"xy\":[",(*count)++?",":"",q->kind,q->side,q->frame,q->alpha);
    for(unsigned i=0;i<4;++i)printf("%s[%.9g,%.9g]",i?",":"",q->xy[i][0],q->xy[i][1]);
    printf("]}");
}
int main(int argc,char **argv) {
    assert(argc==3);abbreviated_return_t s=abbreviated_return_begin(atoi(argv[1]),atoi(argv[2]));
    abbreviated_destruction_t p;abbreviated_destruction_frame_t f;
    abbreviated_destruction_begin(&p,1);print_state(&p);puts("");
    while(!s.done){
        abbreviated_destruction_prepare(&p,&s,&f);abbreviated_return_step(&s);
        printf("{\"state\":");print_state(&p);printf(",\"quads\":[");
        abbreviated_destruction_frame_t before=f;unsigned count=0;
        abbreviated_destruction_geometry(&f,emit,&count);assert(!memcmp(&before,&f,sizeof(f)));
        puts("]}");
    }
}
