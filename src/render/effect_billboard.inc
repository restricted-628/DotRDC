/* Geometry only: no ordering table, texture registers or packet cursor.
 * The source rectangle and the four rotated radial samples use different
 * arithmetic. Keep their operation order and signed degree remainder. */
#include "dreamcast/effect_billboard.h"
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
void dotr_billboard_shape(dotr_billboard_shape_t *out, float width, float height,
                          float size, int angle, enum dotr_billboard_rotation rotation,
                          enum dotr_billboard_aspect aspect) {
    float kx=1, ky=1;
    if(aspect==DOTR_BB_SCALE_Y || width>height) ky=height/width;
    /* Unlike the single sprite and integer UV path, a tall normalized
     * emitter expands X rather than shrinking it. Preserve the authored ratio. */
    else if(width<height) kx=aspect==DOTR_BB_EMITTER_ST ? height/width : width/height;
    if(rotation==DOTR_BB_RADIAL) {
        static const int offsets[]={135,45,225,315};
        for(unsigned i=0;i<4;++i) {
            const float a=0.017453292f*((angle+offsets[i])%360);
            out->x[i]=kx*(size*RhMath_Cos(a));
            out->y[i]=ky*(size*RhMath_Sin(a));
        }
        return;
    }
    const float hx=kx*size, hy=ky*size;
    if(rotation==DOTR_BB_RECTANGLE) {
        const float a=0.017453292f*(angle%360);
        const float cs=RhMath_Cos(a), sn=RhMath_Sin(a);
        for(unsigned i=0;i<4;++i) {
            const float x=i&1 ? hx:-hx, y=i&2 ? -hy:hy;
            out->x[i]=cs*x-sn*y;
            out->y[i]=sn*x+cs*y;
        }
    } else {
        for(unsigned i=0;i<4;++i) {
            out->x[i]=i&1 ? hx:-hx;
            out->y[i]=i&2 ? -hy:hy;
        }
    }
}

unsigned dotr_billboard_project(const dotr_billboard_shape_t *shape, float x, float y, float z,
                                const void *matrix, dotr_billboard_corner_t corners[4]) {
    _Alignas(16) float points[4][4];
    for(unsigned i=0;i<4;++i) {
        points[i][0]=x+shape->x[i]; points[i][1]=y+shape->y[i];
        points[i][2]=z; points[i][3]=1;
    }
    dotr_geom_transform_batch(points,matrix,points,4);
    unsigned mask=0;
    for(unsigned i=0;i<4;++i) {
        float w=points[i][3], q=1.0f/w;
        float sx=points[i][0]*q, sy=points[i][1]*q, sz=points[i][2]*q;
        if(!(sx>=0 && sx<=4095 && sy>=0 && sy<=4095 && sz>=1 && sz<=16777215)) continue;
        corners[i]=(dotr_billboard_corner_t){(uint16_t)(int)(sx*16),(uint16_t)(int)(sy*16),(uint32_t)(int)sz,w};
        mask|=1u<<i;
    }
    return mask;
}
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
