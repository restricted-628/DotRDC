#ifndef DOTR_EFFECT_SWORD_SECTIONS_H
#define DOTR_EFFECT_SWORD_SECTIONS_H

/* Only two live spline stations. Each carries the midpoint and both edges.
 * A rejected projection changes neither the original XYZ nor its W output. */
typedef struct { u64 xyz; f32 w; int valid; } dotr_sword_projection_t;
typedef struct { dotr_sword_projection_t p[3]; } dotr_sword_station_t;
typedef u32 dotr_sword_word_t __attribute__((may_alias));
typedef u16 dotr_sword_half_t __attribute__((may_alias));

static inline void dotr_sword_station(dotr_sword_station_t *s, Vec4f *a, Vec4f *b,
                                      f32 *matrix) {
    Vec4f mid;
    func_001036E0((f32 *)a,(f32 *)b,(f32 *)&mid);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    _Alignas(16) Vec4f points[3]={mid,*a,*b};
    f32 w[3];
    unsigned mask=dotr_b_mesh_samples(points,matrix,s->p,w,3,sizeof(s->p[0]));
    for(unsigned k=0;k<3;++k) {
        s->p[k].valid=(mask>>k)&1;
        if(s->p[k].valid) s->p[k].w=w[k];
    }
#else
    Vec4f *points[3] = {&mid, a, b};
    for(unsigned k=0;k<3;++k)
        s->p[k].valid=func_00205440(points[k],matrix,&s->p[k].xyz,&s->p[k].w);
#endif
}

static inline unsigned dotr_sword_store(const dotr_sword_projection_t *p, void *xyz, f32 *w,
                                        unsigned mask) {
    if(!p->valid) return 0;
    /* The XYZ field is word aligned. Do not copy over the destination flag
     * byte or introduce a library call for every projected vertex. */
    u8 *to=__builtin_assume_aligned(xyz,4);
    const u8 *from=(const u8 *)&p->xyz;
    *(dotr_sword_word_t *)to=*(const dotr_sword_word_t *)from;
    *(dotr_sword_half_t *)(to+4)=*(const dotr_sword_half_t *)(from+4);
    to[6]=from[6];
    *w=p->w;
    return mask;
}
#endif
