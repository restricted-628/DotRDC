#include "abbreviated_battle.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
    assert(argc==3);unsigned mode=atoi(argv[1]),fast=atoi(argv[2]);
    abbreviated_impact_t s=abbreviated_impact_begin(mode,true,fast);
    while(!s.done) {
        bool visible=abbreviated_counter_visible(&s);
        int center=abbreviated_impact_center(&s);
        unsigned status=abbreviated_impact_step(&s);
        printf("[%u,%u,%u,%u,%u,%u,%u,%u,%.0f,%u,%d,%d]\n",s.tick,status,
            s.slash_alpha,s.spark_alpha,s.ray_alpha,s.ring_alpha[0],s.ring_alpha[1],
            s.rotation,s.slash_edge,visible,center,abbreviated_counter_center(&s));
    }
}
