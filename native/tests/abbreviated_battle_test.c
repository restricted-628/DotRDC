#include "abbreviated_battle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned bits(float value) {unsigned result;memcpy(&result,&value,4);return result;}
int main(int argc,char **argv) {
    assert(argc==5);unsigned kind=atoi(argv[1]),mode=atoi(argv[2]),target=atoi(argv[3]),fast=atoi(argv[4]);
    assert(kind==604||kind==605);
    if(kind==604) {
        abbreviated_impact_t s=abbreviated_impact_begin(mode,target,fast);
        while(!s.done) {
            unsigned result=abbreviated_impact_step(&s);
            printf("{\"tick\":%u,\"status\":%u,\"flags\":%u,\"scale_bits\":%u,\"alpha\":%u,\"counter_alpha\":%u,\"remaining\":[%u,%u]}\n",
                s.tick,result,s.flags,bits(s.scale),s.alpha,s.counter_alpha,s.remaining[0],s.remaining[1]);
        }
        abbreviated_impact_t before=s;
        assert(abbreviated_impact_step(&s)==8&&!memcmp(&before,&s,sizeof(s)));
    } else {
        abbreviated_return_t s=abbreviated_return_begin(mode,target);
        while(!s.done) {
            unsigned result=abbreviated_return_step(&s);
            printf("{\"tick\":%u,\"status\":%u,\"flags\":%u,\"height_bits\":[%u,%u],\"remaining\":[%u,%u]}\n",
                s.tick,result,s.flags,bits(s.height[0]),bits(s.height[1]),s.remaining[0],s.remaining[1]);
        }
        abbreviated_return_t before=s;
        assert(abbreviated_return_step(&s)==8&&!memcmp(&before,&s,sizeof(s)));
    }
    return 0;
}
