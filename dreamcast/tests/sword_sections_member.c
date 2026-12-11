/* Same full B540 spline producer on both sides. Only the projection loop
 * is switched; ABI, projection, registry identity and anchor are checked. */
#include "mod/b540.c"
#ifdef DOTR_COMPARE_ORIGINAL_SWORD
extern void sword_word(u32);
extern int sword_texture;
s32 ExAssignAlpha(void *p,s64 a) { (void)p; sword_word(a>>32); sword_word((u32)a); return 0; }
s32 ExSetAnchor(void) { sword_word(0xdead0001); return 13; }
u8 *ExGetMyOT(void) { return (u8 *)52; }
void ExSortAnchor(s32 a,s32 ot,s32 z) { sword_word(0xdead0002); sword_word(a); sword_word(ot); sword_word(z); }
s32 ExAssignTexture(void *p,void *tex,s32 mode) {
    (void)p; sword_word(tex==&sword_texture); sword_word(mode); return 1;
}
void ExSortPrim(void *raw,s32 ot,s32 key) {
    Pkt_b025_01E00910 *p=raw;
    sword_word(p->count); sword_word(p->tag); sword_word(ot); sword_word(key);
    for(int i=0;i<4;++i) {
        Vtx_b025_01E00910 *v=&p->v[i]; u32 q;
        __builtin_memcpy(&q,&v->q,4); sword_word(q);
        sword_word(v->r|((u32)v->g<<8)|((u32)v->b<<16)|((u32)v->a<<24));
        sword_word(v->xyz.x|((u32)v->xyz.y<<16)); sword_word(v->xyz.z&0xffffff);
        if(p->count&0x800) sword_word(v->tc.uv.u.c|((u32)v->tc.uv.v.c<<16));
        else { u32 st[2]; __builtin_memcpy(st,&v->tc,8); sword_word(st[0]); sword_word(st[1]); }
    }
}
#define RUN sword_original
#else
#define RUN sword_cached
#endif
extern int sword_texture;
extern void sword_word(u32);
void RUN(int len,int fixed,int view,int gain) {
    Obj_b025_01E00910 o={0}; Cam_b025_01E00910 cam={0};
    Vec4f a[28]={0}, b[28]={0};
    o.texture=&sword_texture; o.flags=fixed; o.max=8; o.len=len; o.p1=a; o.p2=b;
    o.col=(Src_b000_01E00100){.b=224,.g=160,.r=128,.a=gain};
    if(fixed) { o.r.i.u=142; o.r.i.v=84; o.r.i.w=32; o.r.i.h=1; }
    else { o.r.f.s=.125f; o.r.f.t=.25f; o.r.f.w=.75f; o.r.f.h=.5f; }
    for(int i=0;i<8;++i) {
        o.a[i]=(Vec4f){.x=i*7-12,.y=i*2,.z=i*i+2};
        o.b[i]=(Vec4f){.x=i*5-27,.y=5-i,.z=i*i+5};
    }
    cam.m[0]=cam.m[5]=cam.m[10]=cam.m[15]=1;
    cam.m[12]=view==0?100:view==1?2:view==2?-100:140;
    cam.m[13]=100; cam.m[3]=view==3?.0125f:0;
    int rc=func_01E021F0_b540(&o,&cam);
    sword_word(rc); sword_word(o.flags); sword_word(o.len);
}
