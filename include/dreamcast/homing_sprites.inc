/* Included by the two homing-shot members after their work layouts. The
 * manager specifies both the atlas identity and each animation's own clock. */
static void homing_sprite_quad(unsigned material, const dotr_billboard_shape_t *shape,
                               float x, float y, float z, const void *view, const u8 bgra[4],
                               int u, int v, int right, int bottom, int rounded_key) {
    dotr_homing_quad_t q = {.u0=u, .v0=v, .u1=right, .v1=bottom,
                            .r=bgra[2], .g=bgra[1], .b=bgra[0]};
    if(dotr_billboard_project(shape, x,y,z,view,q.point) != 15)
        return;
    for(int j=0;j<4;j++) q.alpha[j]=bgra[3];
    float w=(q.point[0].w+q.point[1].w+q.point[2].w+q.point[3].w)/4.0f;
    dotr_practice_homing_quad(material, rounded_key ? (unsigned)func_001A23B0(w) : (unsigned)w, &q);
}

static void homing_hit(HomingSprite *s, const HomingPart *p, const void *view) {
    /* The hit has one fixed 64x64 cel with the infinite loop clock. */
    s->uv[0]=s->uv[4]; s->uv[1]=s->uv[5];
    if(++s->h48>s->h4A) {
        s->h48=0;
        if(++s->h50>s->h4C) s->h50=s->h4C-s->h4E+1;
    }
    dotr_billboard_shape_t shape;
    dotr_billboard_shape(&shape,s->uv[2],s->uv[3],p->scale*s->size,0,DOTR_BB_AXIS,DOTR_BB_FIT);
    homing_sprite_quad(DOTR_HOMING_HIT7,&shape,p->x,p->y,p->z,view,s->c,
                       s->uv[0],s->uv[1],s->uv[0]+s->uv[2],s->uv[1]+s->uv[3],0);
}

static void homing_particles(HomingEmitter *e, const void *view, const Vec4f *velocity) {
    dotr_billboard_shape_t shape;
    dotr_billboard_shape(&shape,e->uv[2],e->uv[3],e->size,e->h132,
                         (e->flags & (1u<<30)) ? DOTR_BB_RADIAL : DOTR_BB_AXIS,DOTR_BB_FIT);
    unsigned material=e->tex==0 ? DOTR_HOMING_BURST0 :
        e->tex==15 ? ((e->flags & 0x400) ? DOTR_HOMING_FLAME15_SUB : DOTR_HOMING_FLAME15_ADD) :
        e->tex==1 ? DOTR_HOMING_RADIAL1 : DOTR_HOMING_RADIAL13;
    for(int i=0;i<e->count;i++) {
        HomingPoint *p=&e->pts[i];
        if(e->flags & 0x80) {
            p->x*=velocity->x; p->y*=velocity->y; p->z*=velocity->z;
        } else {
            p->x+=velocity->x; p->y+=velocity->y;
        }
        const int cell=p->pad;
        if(e->flags & 2) {
            int columns=e->uv[6]/e->uv[2];
            e->uv[0]=e->uv[4]+cell%columns*e->uv[2];
            e->uv[1]=e->uv[5]+cell/columns*e->uv[3];
        } else {
            int rows=e->uv[7]/e->uv[3];
            e->uv[0]=e->uv[4]+cell/rows*e->uv[2];
            e->uv[1]=e->uv[5]+cell%rows*e->uv[3];
        }
        if(++p->life>e->h13C) {
            p->life=0;
            if(++p->pad>e->h13E) {
                if(e->flags & 4) {
                    p->x=e->cx; p->y=e->cy;
                    if(e->h136) p->x+=func_0019A5C8()%(2*e->h136)-e->h136;
                    if(e->h138) p->y+=func_0019A5C8()%(2*e->h138)-e->h138;
                    if(e->h138<0) p->y=e->cy+func_0019A5C8()%e->h138;
                }
                p->pad-=e->h140;
            }
        }
        if(p->life>=0)
            homing_sprite_quad(material,&shape,p->x,p->y,p->z,view,e->c,
                               e->uv[0],e->uv[1],e->uv[0]+e->uv[2]-1,e->uv[1]+e->uv[3]-1,1);
    }
    if(e->count>0) e->h134=e->h132;
    if(!(e->flags & 0x80)) { e->cx+=velocity->x; e->cy+=velocity->y; }
}
