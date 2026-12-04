/* Memory helpers (SzMem_*). */

#include "common.h"
#ifdef DOTR_DREAMCAST
/* Use the process heap initialized by KOS; the EE heap top is not RAM here. */
extern void *memalign(unsigned alignment, unsigned bytes);
extern void free(void *ptr);
#endif

/* Starts the memory allocator (nothing to do). */
void SzMem_Init(void) {
#ifndef DOTR_DREAMCAST
    func_00197C18(func_00197BC0(0x01FFEFF0 - (s32)&D_1FE0000));
#endif
}

/* Allocates `size` bytes, 16-byte aligned. */
s32 SzMem_Alloc(s32 size) {
#ifdef DOTR_DREAMCAST
    return size < 0 ? 0 : (s32)memalign(16,(unsigned)size);
#else
    return (s32)func_00197990(0x10, size);
#endif
}

/* Frees allocation `block`. */
void SzMem_Free(s32 block) {
#ifdef DOTR_DREAMCAST
    free((void *)block);
#else
    func_00197C18(block);
#endif
}

/* A newly allocated copy of `str`, or 0. */
char *SzMem_StrDup(char *str) {
    char *copy;

    if (str == 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    copy = (char *)SzMem_Alloc(__builtin_strlen(str) + 1);
#else
    copy = func_00197990(0x10, func_0019BEF0(str) + 1);
#endif
    if (copy == 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    __builtin_strcpy(copy,str);
#else
    func_0019BDD8(copy, str);
#endif
    return copy;
}
