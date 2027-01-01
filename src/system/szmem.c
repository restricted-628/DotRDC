/* Memory helpers (SzMem_*). */

#include "common.h"
/* Use the process heap initialized by KOS; the EE heap top is not RAM here. */
extern void *memalign(unsigned alignment, unsigned bytes);
extern void free(void *ptr);

/* Starts the memory allocator (nothing to do). */
void SzMem_Init(void) {
}

/* Allocates `size` bytes, 16-byte aligned. */
s32 SzMem_Alloc(s32 size) {
    return size < 0 ? 0 : (s32)memalign(16,(unsigned)size);
}

/* Frees allocation `block`. */
void SzMem_Free(s32 block) {
    free((void *)block);
}

/* A newly allocated copy of `str`, or 0. */
char *SzMem_StrDup(char *str) {
    char *copy;

    if (str == 0) {
        return 0;
    }
    copy = (char *)SzMem_Alloc(__builtin_strlen(str) + 1);
    if (copy == 0) {
        return 0;
    }
    __builtin_strcpy(copy,str);
    return copy;
}
