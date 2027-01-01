/* IW_SCATTERED_DRAW names this overlay's private IWScatteredCircle4.
 * The six callers share the same raw scene, animation and GT4 packet ABI. */
typedef struct {
    u8 pad0[0x80];
    s32 ot;
    u32 pad84;
    void *texture;
    u8 pad8c[8];
    s16 u, v, width, height;
    u8 pad9c[0x1c];
    s16 repeats;
    u8 padba[0x1e];
    f32 sine[91];
} IWCircleScene;

typedef struct {
    s16 x, y, z, width;
    u8 pad8[8];
    s32 rotation[3];
    u8 pad1c[0xc], outer[4], inner[4], pad30[8];
    s16 radius, angle;
} IWCircleAnim;

typedef struct {
    u32 rgba;
    f32 q, s, t;
    u8 xyz[8];
} IWCircleVertex;

typedef struct {
    u16 count, flags;
    u32 pad;
    u64 regs;
    IWCircleVertex vertex[4];
    u64 material[4];
} IWCirclePacket;

_Static_assert(__builtin_offsetof(IWCircleScene, sine) == 0xd8 &&
               __builtin_offsetof(IWCircleAnim, radius) == 0x38 &&
               __builtin_offsetof(IWCirclePacket, material) == 0x70 &&
               sizeof(IWCirclePacket) == 0x90, "IW circle work views");

static void IW_SCATTERED_DRAW(void *scene, void *animation, void *packet) {
    IWCircleScene *g = scene;
    IWCircleAnim *a = animation;
    IWCirclePacket *p = packet;
    f32 world[16], scale[4] = {1,1,1,0}, pos[4] = {a->x,a->y,a->z,0};
    const f32 outer = a->radius + a->width, inner = a->radius;
    dotr_mesh_begin(p,DOTR_MESH_LIT);
    dotr_mesh_blend(p,DOTR_MESH_ADD);
    dotr_mesh_surface(p,(unsigned)g->texture==23 ? 8 : 7,1);
    dotr_b_mesh_wrap(p,2);
    GT4_IN_RGBA(p,a->outer,1);
    GT4_IN_RGBA(p,a->inner,2);
    S_I_P_IN(world, scale, a->rotation, pos);

    for (int sector = 0; sector < 36; ++sector) {
        Vec4f points[4];
        for (int end = 0; end < 2; ++end) {
            s16 angle = (s16)(a->angle + 10 * (sector + end));
            f32 x = SIN_COS_INRAD((s32)g->sine, angle, 1);
            f32 z = SIN_COS_INRAD((s32)g->sine, angle, 0);
            points[end] = (Vec4f){outer*x, 0, outer*z, 1};
            points[end+2] = (Vec4f){inner*x, 0, inner*z, 1};
        }
        dotr_b_mesh_ring(p,points,world,g->v,g->height,g->repeats,0);
    }
}
