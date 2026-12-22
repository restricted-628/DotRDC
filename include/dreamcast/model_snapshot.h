#ifndef DOTR_MODEL_SNAPSHOT_H
#define DOTR_MODEL_SNAPSHOT_H

#ifdef DOTR_DREAMCAST
/* A camera belongs to the live overlay, not a later PVR submission. Record
 * while it is active, then restore it even on a clipped or refused draw. */
static inline s32 dotr_unit_model_hooks(s32 unit, s32 size, void *tex0, void *tex1,
                                        void (*before)(void), void (*after)(void)) {
    before();
    const s32 result = SzEffect_ModelShotTextureWithFunc2(unit, size, (s32)tex0, (s32)tex1, 0, 0);
    after();
    return result;
}

/* Unconverted backdrop writers still require the diagnostic packet path. */
typedef void *(*DotrModelPacketHook)(void *);
static inline void dotr_model_post_shot(s32 size, void *tex0, void *tex1,
                                        DotrModelPacketHook post) {
    SzEffect_ModelShotTextureWithFunc(size, (s32)tex0, (s32)tex1, 0, (s32)post);
}
static inline s32 dotr_unit_model_post_shot(s32 unit, s32 size, void *tex0,
                                            void *tex1, DotrModelPacketHook post) {
    return SzEffect_ModelShotTextureWithFunc2(unit, size, (s32)tex0, (s32)tex1, 0, (s32)post);
}
#define DOTR_MODEL_RESULT void *
#define DOTR_MODEL_FINISH(cursor) return (cursor)
#else
#define DOTR_MODEL_RESULT void
#define DOTR_MODEL_FINISH(cursor) (cursor)
#endif
#endif
