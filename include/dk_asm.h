#ifndef DK_ASM_H
#define DK_ASM_H

/* INCLUDE_ASM keeps a not-yet-decompiled function as its original assembly so
 * the build stays byte-identical. Metrowerks builds go through mwccgap, which
 * swaps these lines for the assembled functions itself, so the macros are
 * empty there. GCC builds splice the asm in with file-scope asm, which GCC
 * 2.9x/3.x emit in source order. */
/* Preserve unresolved retail inputs in object metadata. Do not define
 * any callable substitute or feed R5900 instructions to the SH assembler. */
#define DOTR_PENDING(SECTION, NAME) \
    __asm__(".pushsection " SECTION "\n.asciz \"" #NAME "\"\n.popsection")
#define INCLUDE_ASM(FOLDER, NAME) DOTR_PENDING(".dotr.pending.code", NAME)
#define INCLUDE_RODATA(FOLDER, NAME) DOTR_PENDING(".dotr.pending.data", NAME)

#endif
