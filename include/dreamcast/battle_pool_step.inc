/* B010:01E04D20, shared by 49 members. Keep the member's 0x44 work
 * stride and update in place. The renderer copies the visible cell; it
 * must not retain any pointer into this member or its work. */
extern void dotr_battle_particle_record(unsigned texture, unsigned blend, unsigned mode,
    unsigned frame, unsigned rotation, unsigned rgba, unsigned xy, unsigned depth,
    unsigned order, float half);
_Static_assert(sizeof(*arg0) == 0x44 && __builtin_offsetof(Part_b010_01E04D20, pos) == 0x20,
               "battle particle work");
(void)id;
f32 view[16];
int viewed = 0;
for (s32 i = 0; i < n; ++i) {
    Part_b010_01E04D20 *p = &arg0[i];
    if (!ShFx_isTimer(p)) continue;
    p->vel[0] += p->acc[0];
    p->vel[1] += p->acc[1] + p->grav;
    p->vel[2] += p->acc[2];
    for (unsigned j = 0; j < 3; ++j) p->pos[j] += p->vel[j];
    p->size += p->grow;
    if (p->pos[1] < p->floor) {
        p->pos[1] = p->floor;
        if (p->flags & 2) p->vel[1] = -(0.7f * p->vel[1]);
    }
    if (p->follow) {
        Vec4f tmp;
        ShFx_AdjustPoint(p, &tmp);
        p->pos[0] = tmp.x;
        p->pos[1] = tmp.y;
        p->pos[2] = tmp.z;
    }
    if (!viewed) {
        RhView_GetWorldScreenMatrix(view);
        viewed = 1;
    }
    unsigned frame = p->frame;
    if (p->flags & 1) {
        frame = (u8)ShFx_GetAnmID(p->anim, p->life - p->age);
        /* Off-screen particles still consume their authored random turn. */
        if (p->flags & 4)
            p->flags = (p->flags & 0xcf) | (func_0019A5C8() & 0x30);
    }
    Vec4f pos = {p->pos[0], p->pos[1], p->pos[2], 1.0f};
    u32 screen[2] = {0};
    f32 w;
    if (!Ex3d_RotTransPers(&pos, view, screen, &w) || !ShFx_isClip(screen)) continue;
    unsigned a = p->a;
    if (!(p->flags & 0x40) && p->age < 16) a = (a >> 4) * p->age;
    unsigned color = p->b | (p->g << 8) | (p->r << 16) | (a << 24);
    int front = p->flags & 0x80;
    dotr_battle_particle_record(p->tex, p->bB, p->anim, frame, (p->flags >> 4) & 3,
        color, screen[0], front ? 0xfffffeu : screen[1] & 0xffffffu,
        front || !(w > 0) ? 0 : w >= 4094 ? 4094 : (unsigned)w,
        ShFx_GetDrawSize(p->size, w));
}
return 1;
