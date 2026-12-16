/* IWMagicScatteredCircle1 in b193/b749: scene-space center, floating radii, and a raised outer
 * edge. Unlike IWScatteredCircle4, the caller selects a blend equation. */
typedef struct {
    u8 pad0[0x20];
    f32 center[3];
    u8 pad2c[0x54];
    s32 ot;
    u32 pad84;
    void *texture;
    u8 pad8c[8];
    s16 u, v, width, height;
    u8 pad9c[0x1c];
    s16 repeats;
    u8 padba[0x1e];
    f32 sine[91];
} MagicSceneIW;

typedef struct {
    u8 pad0[0x20];
    s32 rotation[4];
    u8 pad30[12];
    f32 height;
    u8 pad40[8];
    f32 radius, width;
    u8 pad50[10];
    s16 angle;
    u8 pad5c[4], outer[4], inner[4];
} MagicAnimIW;

typedef struct {
    u16 count, flags;
    u32 pad;
    u64 regs;
    struct { u32 rgba; f32 q,s,t; u8 xyz[8]; } vertex[4];
    u64 material[4];
} MagicPacketIW;

_Static_assert(__builtin_offsetof(MagicSceneIW,sine)==0xd8 &&
               __builtin_offsetof(MagicAnimIW,outer)==0x60 &&
               __builtin_offsetof(MagicPacketIW,material)==0x70 &&
               sizeof(MagicPacketIW)==0x90,"magic-ring work views");

static void IW_MAGIC_DRAW(void *scene, void *animation, void *packet, s32 mode) {
    MagicSceneIW *g=scene;
    MagicAnimIW *a=animation;
    MagicPacketIW *p=packet;
    f32 m[16], scale[4]={1,1,1,0}, center[4]={g->center[0],g->center[1],g->center[2],0};
    s16 blend=(s16)(mode >> 4);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_begin(p,DOTR_MESH_LIT);
    dotr_mesh_blend(p,blend ? dotr_mesh_operation(blend) : DOTR_MESH_DARK);
    dotr_mesh_surface(p,7,1);
    dotr_b_mesh_wrap(p,2);
    GT4_IN_RGBA(p,a->outer,1);
    GT4_IN_RGBA(p,a->inner,2);
#else
    p->count=12; p->flags=0x34; p->pad=0; p->regs=0x421421421421ULL;
    ExAssignAlpha(p,0x8000000040ULL | (blend ? (u64)blend << 2 : 2));
    GT4_IN_RGBA(p,a->outer,1);
    GT4_IN_RGBA(p,a->inner,2);
    ExAssignTexture(p,g->texture,1);
#endif
    S_I_P_IN(m,scale,a->rotation,center);

    for (int sector=0;sector<36;++sector) {
        Vec4f point[4];
#ifndef DOTR_BATTLE_NATIVE_SCENE
        f32 depth[4];
#endif
        for (int edge=0;edge<2;++edge) {
            s16 angle=(s16)(a->angle+(sector+edge)*10);
            f32 x=SIN_COS_INRAD((s32)g->sine,angle,1), z=SIN_COS_INRAD((s32)g->sine,angle,0);
            f32 outer=a->radius+a->width;
            point[edge]=(Vec4f){outer*x,a->height,outer*z,1};
            point[edge+2]=(Vec4f){a->radius*x,0,a->radius*z,1};
        }
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_b_mesh_ring(p,point,m,g->v,g->height,g->repeats,1);
#else
        int i=0;
        while (i<4 && Ex3d_RotTransPers(&point[i],m,p->vertex[i].xyz,&depth[i])) ++i;
        if (i!=4) continue;
        ExAssignClamp(p,0xfbULL|((u64)g->u<<14)|((u64)g->v<<24)|((u64)(g->v+g->height-1)<<34));
        for (i=0;i<4;++i) {
            p->vertex[i].xyz[7]=0;
            p->vertex[i].q=1.0f/depth[i];
            p->vertex[i].s=((i&1) ? 0.25f : 0.0f)/depth[i];
            p->vertex[i].t=((f32)(i<2 ? g->v : g->v+g->height)/256.0f)/depth[i];
        }
        for (int n=0;n<=g->repeats;++n)
            ExSortPrim(p,g->ot,func_001A23B0((depth[0]+depth[1]+depth[2]+depth[3])/4.0f));
#endif
    }
}
