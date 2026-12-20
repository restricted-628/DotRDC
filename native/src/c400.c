/* Semantic native port of retail C400, SHA256
 * 55f813158a56eb42dcd5cb3db1f8ded2eb41a409669f2f131bda504ea635f523.
 * R5900 ranges: init 01e000d0..01e003f0, respawn 01e0042c..01e00664,
 * rendering 01e00668..01e00c8c, age/retirement 01e00c90..01e00d14.
 * GS packets become PVR quads. Native PRNG differs from the retail global RNG.
 * Retail 01e003fc reads campaignWork.zoomMove at 01ed0062, NOT cameraMode.
 * Begin retirement on the descent, hold 64 updates, then fade through 160.
 * Texture requests 24/26 are unused by this routine's rendered packet; it
 * samples eight 32x32 cells from TEXEVE 25. No PS2 code executes at runtime. */
#include "campaign_scene.h"
#include "dotrdc_math.h"
#include <string.h>
typedef struct { unsigned age; unsigned char pattern[128],gray[128],alpha[128]; float scale[128]; int x[128],y[128]; } batch_t;
static batch_t batches[6];
static unsigned random_state,frame,head,fade_age;
enum { FADE_HOLD=64, FADE_FRAMES=160 };
static unsigned rnd(void) {random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return (random_state>>23)&255;}
static void spawn(batch_t *b,unsigned age,bool initial) {
    b->age=age;
    for(unsigned i=0;i<128;++i) {
        b->pattern[i]=rnd()%8;
        b->scale[i]=0.4f+0.6f*rnd()/256.0f;
        unsigned gray=rnd();
        b->gray[i]=initial?(unsigned)(255*(0.9f+0.1f*gray/256.0f)):255;
        b->alpha[i]=(unsigned)(128*(0.3f+0.7f*rnd()/256.0f));
        b->x[i]=(int)(-490+980*rnd()/256.0f);
        b->y[i]=(int)(-490+980*rnd()/256.0f);
    }
}
void c400_init(unsigned seed) {
    random_state=seed?seed:1;frame=head=fade_age=0;
    for(unsigned i=0;i<6;++i) spawn(&batches[i],6-i,true);
}
void c400_reset(void) {fade_age=FADE_FRAMES;}
bool c400_active(void) {return fade_age<FADE_FRAMES;}
void c400_tick(bool descending) {
    if(fade_age>FADE_FRAMES)return;
    /* Age after previous presentation, then replace one of six cohorts. */
    if(frame) for(unsigned i=0;i<6;++i) ++batches[i].age;
    if(descending && !fade_age)fade_age=1;
    else if(fade_age)++fade_age;
    spawn(&batches[head],0,false);head=(head+1)%6;++frame;
}
bool c400_quad(unsigned index,c400_quad_t *o) {
    if(index>=768 || fade_age>=FADE_FRAMES)return false;
    batch_t *b=&batches[index/128];unsigned i=index%128,age=b->age;
    if(age>6)return false;
    float fade=fade_age<=FADE_HOLD?1.0f:(FADE_FRAMES-fade_age)/(float)(FADE_FRAMES-FADE_HOLD);
    /* Integer angle is (age << 15)/6, as in the signed multiply-high divide. */
    float alpha=b->alpha[i]*fade*shz_sincosu16((uint16_t)((age*32768)/6)).sin;
    if(alpha<=0)return false;
    unsigned a=(unsigned)alpha;
    int half=(int)(170*(0.4f+0.6f*age/6)*b->scale[i]);
    float scale=0.4f+0.7f*age/6;
    shz_sincos_t rotation=shz_sincosu16((uint16_t)((frame-1)*768));
    float c=rotation.cos,s=rotation.sin;
    for(unsigned k=0;k<4;++k) {
        float x=b->x[i]*scale+((k&1)?half:-half);
        float y=b->y[i]*scale+((k&2)?half:-half);
        /* GS integer screen positions use center (2048,2048), with the
         * resident XY offset (1728,1824): native center is (320,224). */
        o->x[k]=320+(int)(c*x-s*y);o->y[k]=224+(int)(s*x+c*y);
        o->u[k]=((b->pattern[i]%4)+((k&1)?1:0))/4.0f;
        o->v[k]=((b->pattern[i]/4)+((k&2)?1:0))/2.0f;
    }
    unsigned gray=b->gray[i]; if(a>128)a=128;
    o->color=(a*255/128<<24)|(gray<<16)|(gray<<8)|gray;
    return true;
}
