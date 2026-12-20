#include "abbreviated_counter.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
    assert(argc==3);
    abbreviated_glyph_t glyphs[5];unsigned count=abbreviated_counter(atoi(argv[1]),atoi(argv[2]),glyphs);
    for(unsigned i=0;i<count;++i) {
        const abbreviated_glyph_t *g=glyphs+i;
        printf("{\"xy\":[[%d,%d],[%d,%d],[%d,%d],[%d,%d]],\"uv\":[[%d,%d],[%d,%d],[%d,%d],[%d,%d]]}\n",
            g->x,g->y,g->x+g->w,g->y,g->x,g->y+g->h,g->x+g->w,g->y+g->h,
            g->u,g->v,g->u+g->uw,g->v,g->u,g->v+g->vh,g->u+g->uw,g->v+g->vh);
    }
    return 0;
}
