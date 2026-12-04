#ifndef DOTR_EFFECT_RIBBON_H
#define DOTR_EFFECT_RIBBON_H
/* The effect scene stores inline ribbon records. The private renderer names
 * those same records differently and can advance over more than one. */
#ifdef DOTR_DREAMCAST_MODULE
#define DOTR_RIBBON_VIEW(type, ptr, srcfield, dstfield, stride) (__extension__ ({ \
    _Static_assert(sizeof(*(ptr)) == (stride) && sizeof(type) == (stride), "ribbon stride"); \
    _Static_assert(__builtin_offsetof(__typeof__(*(ptr)), srcfield) == \
                   __builtin_offsetof(type, dstfield), "ribbon field"); \
    (type *)(ptr); \
}))
#else
#define DOTR_RIBBON_VIEW(type, ptr, srcfield, dstfield, stride) (ptr)
#endif
#endif
