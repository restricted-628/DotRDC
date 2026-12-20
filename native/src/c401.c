/* Native semantic C401 from SHA256
 * 2548d275d382e0d6c0eceb339f1f0c470b24884bf52ecfd0c51d35f3a92c28de.
 * R5900: init 01e000f0..1a8, flash 1ac..32c, light 330..41c,
 * ribbon spawn 420..634, geometry 638..b24, retirement b4c..b88.
 * One cohort, 32 radial ribbons, 32 segments, TEXEVE 26. PVR replaces GS
 * packets; deterministic PRNG replaces the global RNG. Lighting is a hook.
 */
#include "campaign_scene.h"
#include "dotrdc_math.h"
#include <string.h>
static unsigned frame,seed;static bool active;
static struct {float width,bend,c,s;} rays[32];
static float curve[33];
/* Resident host/non-overlay build already has the module's code and data. */
void c401_prepare(void) {}
static unsigned random8(void) {
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return (seed&0x7fffffff)>>23;
}
static void angle(unsigned a,float *c,float *s) {
    shz_sincos_t v=shz_sincosu16((uint16_t)a);*c=v.cos;*s=v.sin;
}
void c401_init(unsigned random_seed) {
    seed=random_seed?random_seed:1;frame=0;active=true;
    for(unsigned i=0;i<32;++i) {
        rays[i].width=40*(0.5f+0.5f*random8()/256);
        rays[i].bend=15*(0.5f+0.5f*random8()/256);
        angle(random8()<<8,&rays[i].c,&rays[i].s);
    }
    for(unsigned j=0;j<=32;++j) {
        float wave=shz_sinf(6.2831855f*(((32-j)*65536/(32*5))/65536.0f))/shz_sinf(1.2566179f);
        curve[j]=400*wave*wave;
    }
}
void c401_reset(void) {active=false;frame=0;}
void c401_tick(void) {
    if(!active)return;
    ++frame;
    if(frame==31)platform_event("C401_LIGHT_REQUEST",7);
    if(frame==80)platform_event("C401_LIGHT_RELEASE",7);
    if(frame>112) {active=false;platform_event("C401_COMPLETE",401);}
}
bool c401_active(void) {return active;}
unsigned c401_flash_alpha(void) {
    return active && frame>=32 && frame<=80?(80-frame)*255/48:0;
}
float c401_light_intensity(void) {
    /* Retail point light 7: position (0,20,0), RGB (100,100,100),
     * attenuation near/far 10/500. Default unlit renderer does not consume it. */
    return active && frame>=31 && frame<=79?(79-frame)/48.0f:0;
}
bool c401_quad(unsigned index,c401_quad_t *out) {
    if(!active || frame<16 || frame>80 || index>=1024 || !out)return false;
    unsigned age=frame-16,segments=age<16?age*2:32;
    unsigned ray=index/32,j=index%32;
    if(j>=segments)return false;
    float fade=(64-age)/64.0f,width=rays[ray].width*(0.5f+0.5f*fade);
    float bend=rays[ray].bend*(1+0.5f*(1-fade));
    for(unsigned k=0;k<4;++k) {
        unsigned n=j+(k>>1);float c,s;
        angle(n*4096+ray*0x411a,&c,&s);
        float x=bend*c,y=curve[n]+((k&1)?width:-width);
        /* Rz(-90) * Ry(90) * Rz(random) turns +Z onto (0,-800,0). */
        out->x[k]=rays[ray].s*x+rays[ray].c*y;
        out->y[k]=800-25*n;
        out->z[k]=-(rays[ray].c*x-rays[ray].s*y);
        out->u[k]=(ray%4+(k&1))/4.0f;
        out->v[k]=((j+ray)%8+(k>>1))/8.0f;
        unsigned a=(unsigned)(100*fade*n/32);
        if((k>>1) && j+1==segments)a=0;
        out->color[k]=(a*255/128<<24)|0xffffff;
    }
    return true;
}
