#include "mod/b272.c"
#include "dreamcast/battle_sprite.h"

#ifndef DOTR_B272_NATIVE_SPRITE
dotr_battle_sprite_quad_t original;
unsigned emitted, errors;
s32 ExAssignAlpha(void *p,s64 a) { (void)p; errors+=a!=(((s64)0x80<<32)|0x48); return 0; }
s32 ExAssignTexture(void *p,void *tex,s32 mode) {
    (void)p; errors+=mode!=1; original.model_texture=(uintptr_t)tex; return 0;
}
void ExSortPrim(void *p,s32 ot,s32 key) {
    u8 *data=p; errors+=ot!=6; ++emitted; original.order=key;
    __builtin_memcpy(original.rgba,data+16,4);
    for(unsigned i=0;i<4;++i) {
        uint32_t uv,xy;
        __builtin_memcpy(&uv,data+24+16*i,4);
        __builtin_memcpy(&xy,data+32+16*i,4);
        original.vertex[i].u=uv&16383; original.vertex[i].v=(uv>>16)&16383;
        original.vertex[i].x=(uint16_t)xy; original.vertex[i].y=xy>>16;
    }
}
#define STEP ref_sprite
#else
#define STEP native_sprite
#endif
void STEP(const dotr_battle_sprite_t *s) {
    Obj_b016_01E00ED0 g={.f80=6,.f88=s->model_texture,.fBE=s->orientation};
    Cam_b016_01E00ED0 cam={.w=s->width,.h=s->height};
    __builtin_memcpy(&cam.at,s->rgba,4);
    __builtin_memcpy(&cam.pos,s->rotation,sizeof(s->rotation));
    __builtin_memcpy(g.f94,s->rect,sizeof(s->rect));
    func_01E00920_b272(&g,&cam,0x20,(Vec4f){s->position[0],s->position[1],s->position[2],1});
}
