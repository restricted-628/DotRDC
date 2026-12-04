#ifndef DOTR_MODEL_SNAPSHOT_H
#define DOTR_MODEL_SNAPSHOT_H

/* A model-shot hook appends packets and hands its next free cursor back
 * to the caller. The resident entry carries the addresses in SH-4 words. */
#ifdef DOTR_DREAMCAST
typedef void *(*DotrModelPacketHook)(void *);
/* DrawWithFunc_Pipe carries the pre-model cursor as a word; after the
 * model it carries the same kind of cursor as a packet pointer. */
static inline s32 dotr_unit_model_hooks(s32 unit, s32 size, void *tex0, void *tex1,
                                        s32 (*pre)(s32), DotrModelPacketHook post) {
    return SzEffect_ModelShotTextureWithFunc2(unit, size, (s32)tex0, (s32)tex1,
                                              (s32)pre, (s32)post);
}
static inline void dotr_model_post_shot(s32 size, void *tex0, void *tex1,
                                        DotrModelPacketHook post) {
    SzEffect_ModelShotTextureWithFunc(size, (s32)tex0, (s32)tex1, 0, (s32)post);
}
static inline s32 dotr_unit_model_post_shot(s32 unit, s32 size, void *tex0,
                                            void *tex1, DotrModelPacketHook post) {
    return dotr_unit_model_hooks(unit, size, tex0, tex1, 0, post);
}
#define DOTR_MODEL_RESULT void *
#define DOTR_MODEL_FINISH(cursor) return (cursor)
#else
#define DOTR_MODEL_RESULT void
#define DOTR_MODEL_FINISH(cursor) (cursor)
#endif
#endif
