/* C020 and C034 are untextured. The other weather effects share cropped cells. */
#include "dreamcast/weather_draw.h"

static _Alignas(16) float rain_view[16];
static bool rain_ready(unsigned card);

int dotr_battle_weather_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned card) {
    if(card!=20 && card!=34 && !dotr_battle_rain_mask(card)) return -EINVAL;
    if(dotr_battle_rain_mask(card) && !rain_ready(card)) return -ESTALE;
    if(pool.out) return -EBUSY;
    int rc=arc_color_headers();
    if(rc) return rc;
    rc=begin_span(out,x,y,false);
    if(rc) return rc;
    pool.weather=card;
    pool.arc=true;
    if(card==20 || card==22 || card==15) RhView_GetWorldScreenMatrix(rain_view);
    return 0;
}

static bool weather_ready(unsigned card) {
    if(!pool.out || pool.error) return false;
    if(pool.weather!=card) pool.error=-EINVAL;
    return !pool.error;
}

/* Untextured RGB is already at full scale. Only the source alpha uses 128. */
static uint32_t weather_color(const dotr_weather_tint_t *t,unsigned a) {
    return gain(a)<<24 | t->r<<16 | t->g<<8 | t->b;
}

/* Repeated additive layers have identical positions, key and material.
 * Run SH4DER's projected area guard once, then duplicate complete TA quads. */
static void weather_layers(pvr_vertex_t *v,unsigned layers) {
    if(layers<=1) return;
    unsigned capacity=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES;
    if(layers-1>capacity-pool.count) {
        pool.error=-ENOSPC;
        return;
    }
    for(unsigned i=1;i<layers;++i) dotr_quad_expand(v+4*i,v);
    pool.count+=layers-1;
}

static void weather_quad(const ripple_point_t p[4],float depth,uint32_t top,uint32_t bottom,
                         unsigned layers,bool line) {
    if(!layers || pool.error) return;
    unsigned n=pool.count;
    fountain_quad(p,depth,13,top,0);
    if(n==pool.count) return;
    pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+4*n;
    v[line ? 1 : 2].argb=bottom;
    v[3].argb=bottom;
    weather_layers(v,layers);
}

void dotr_practice_c020_drop(const dotr_weather_point_t ends[2],const dotr_weather_tint_t *t) {
    if(!weather_ready(20)) return;
    _Alignas(16) float v[2][4];
    dotr_geom_transform_batch(v,rain_view,ends,2);
    ripple_point_t a=ripple_project(v[0]),b=ripple_project(v[1]);
    if(!a.q || !b.q || (a.x==b.x && a.y==b.y)) return;
    /* Extrude a one-pixel line on the minor axis, in 1/16 pixel units. */
    ripple_point_t p[4]={a,b,a,b};
    bool vertical=__builtin_fabsf((float)a.y-b.y)>=__builtin_fabsf((float)a.x-b.x);
    for(unsigned i=0;i<4;++i) {
        int delta=i<2 ? -8 : 8;
        int coord=(vertical ? p[i].x : p[i].y)+delta;
        if(coord<0) coord=0;
        if(vertical) p[i].x=coord;
        else p[i].y=coord;
    }
    weather_quad(p,(v[0][3]+v[1][3])*0.5f,weather_color(t,t->first),weather_color(t,t->last),1,true);
}

void dotr_practice_c020_wave(const dotr_weather_point_t pairs[20],const dotr_weather_tint_t *t) {
    if(!weather_ready(20)) return;
    _Alignas(16) float v[20][4];
    dotr_geom_transform_batch(v,rain_view,pairs,20);
    ripple_point_t p[4]={ripple_project(v[0]),{0},ripple_project(v[1]),{0}};
    uint32_t top=weather_color(t,t->first),bottom=weather_color(t,t->last);
    for(unsigned i=0;i<18;i+=2) {
        p[1]=ripple_project(v[i+2]);
        p[3]=ripple_project(v[i+3]);
        if(p[0].q && p[1].q && p[2].q && p[3].q)
            weather_quad(p,(v[i][3]+v[i+2][3]+v[i+1][3]+v[i+3][3])*0.25f,top,bottom,1,false);
        p[0]=p[1];
        p[2]=p[3];
    }
}

void dotr_practice_c034_light(const float matrix[16],const dotr_weather_point_t upper[19],
                              const dotr_weather_point_t lower[19],const dotr_weather_tint_t *t,
                              unsigned layers) {
    if(!weather_ready(34) || !layers) return;
    _Alignas(16) float v[2][19][4];
    dotr_geom_transform_batch(v[0],matrix,upper,19);
    dotr_geom_transform_batch(v[1],matrix,lower,19);
    ripple_point_t p[4]={{0},ripple_project(v[0][0]),{0},ripple_project(v[1][0])};
    uint32_t top=weather_color(t,t->first),bottom=weather_color(t,t->last);
    for(unsigned i=1;i<=18 && !pool.error;++i) {
        p[0]=ripple_project(v[0][i]);
        p[2]=ripple_project(v[1][i]);
        if(p[0].q && p[1].q && p[2].q && p[3].q)
            weather_quad(p,(v[0][i][3]+v[0][i-1][3]+v[1][i][3]+v[1][i-1][3])*0.25f,
                         top,bottom,layers,false);
        p[1]=p[0];
        p[3]=p[2];
    }
}
