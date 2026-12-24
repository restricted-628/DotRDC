#include "battle_sprite.h"
#include <errno.h>
#include <string.h>
extern unsigned errors,emitted;
extern dotr_battle_sprite_quad_t original;
extern void ref_sprite(const dotr_battle_sprite_t *), native_sprite(const dotr_battle_sprite_t *);
static unsigned checks,shown,hidden;
#define CHECK(x) do {++checks; if(!(x)) ++errors;} while(0)
static float camera[16];
void RhView_GetWorldScreenMatrix(void *m) { memcpy(m,camera,sizeof(camera)); }
__attribute__((noinline)) void sprite_result(void) { __asm__ volatile(""); }
int main(void) {
    dotr_battle_sprite_capture_t capture;
    dotr_battle_sprite_quad_t out;
    dotr_battle_sprite_t s={.rect={-8,4,32,58},.width=32,.height=64,.rgba={255,192,244,192},
        .position={64,80,64}};
    camera[0]=camera[5]=camera[10]=1;
    camera[3]=1.0f/256; camera[15]=1;
    for(unsigned i=0;i<128;++i) {
        camera[12]=i&8 ? -64:64; camera[13]=100; camera[14]=(i&16)?-200:10;
        s.orientation=i%8; s.model_texture=(i>>5)&1; s.rotation[2]=i*125;
        s.width=(i&64)?-16:32;
        emitted=0; ref_sprite(&s);
        size_t count=999;
        CHECK(!dotr_battle_sprite_begin(&capture,&out,1)); native_sprite(&s);
        CHECK(!dotr_battle_sprite_finish(&capture,0,&count) && count==emitted);
        if(count!=1) { ++hidden; continue; }
        ++shown; CHECK(out.order==original.order && out.model_texture==original.model_texture);
        CHECK(!memcmp(out.rgba,original.rgba,4));
        for(unsigned j=0;j<4;++j) {
            /* The reference truncates to unsigned 12.4 screen coordinates. */
            CHECK(__builtin_fabsf(out.vertex[j].x-original.vertex[j].x/16.f)<0.063f &&
                  __builtin_fabsf(out.vertex[j].y-original.vertex[j].y/16.f)<0.063f &&
                  out.vertex[j].u*16==original.vertex[j].u &&
                  out.vertex[j].v*16==original.vertex[j].v);
            CHECK(out.vertex[j].reciprocal_w>0);
        }
    }
    camera[12]=64; camera[14]=10; size_t count=999;
    CHECK(!dotr_battle_sprite_begin(&capture,NULL,0));
    CHECK(dotr_battle_sprite_begin(&capture,NULL,0)==-EBUSY);
    native_sprite(&s); CHECK(dotr_battle_sprite_finish(&capture,0,&count)==-ENOSPC && count==999);
    CHECK(dotr_battle_sprite_finish(&capture,0,&count)==-ESTALE);
    CHECK(!dotr_battle_sprite_begin(&capture,&out,1));
    native_sprite(&s); CHECK(dotr_battle_sprite_finish(&capture,-EIO,&count)==-EIO && count==999);
    sprite_result(); return errors!=0;
}
