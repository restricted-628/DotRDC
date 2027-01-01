#ifndef DOTR_DC_MODULE_IMPORTS_H
#define DOTR_DC_MODULE_IMPORTS_H

/* Old EE symbol spellings, not addresses to execute. Each pair agrees
 * with config/{old_names,symbol_addrs}.txt and the resident C definition.
 * Keep that definition's prototype visible: an incompatible overlay-local
 * declaration is a porting error, not a reason to assume int or cast a call. */
#include "dotr_resident_aliases.generated.h"

/* Overlay record fields may store the full address of a texture descriptor
 * or a vector as a 32-bit word. Preserve the address, including alias bits.
 * Only use this conversion at a verified address-bearing parameter. */
static inline void *dotr_overlay_from_word(u32 address) {
    return (void *)address;
}
static inline void *dotr_overlay_from_pointer(void *address) {
    return address;
}
#define DOTR_OVERLAY_ADDRESS(record) _Generic((record), \
    s32: dotr_overlay_from_word, u32: dotr_overlay_from_word, \
    default: dotr_overlay_from_pointer)((record))
/* The trail owner copies four bytes from each supplied colour address.
 * The effect entry carries these two nullable addresses in SH-4 words. */
#ifndef func_001F7170
#error "motion blur requires the verified resident import"
#endif
#undef func_001F7170
#define func_001F7170(duration, mode, first, last, enabled) \
    SzEffect_ReqMotionBlur((duration), (mode), (s32)DOTR_OVERLAY_ADDRESS(first), \
                           (s32)DOTR_OVERLAY_ADDRESS(last), (enabled))

/* Card texture setup takes a nullable card record and a draw descriptor.
 * Draw consumes the descriptor alone; neither call returns a packet cursor. */
#if !defined(func_001DA7A0) || !defined(func_001DBCF0)
#error "card draw entries require verified resident imports"
#endif
#undef func_001DA7A0
#undef func_001DBCF0
#define func_001DA7A0(card, draw) \
    SzDuel_SetupCard(DOTR_OVERLAY_ADDRESS(card), DOTR_OVERLAY_ADDRESS(draw))
#define func_001DBCF0(draw) SzDuel_DrawCard((s32)DOTR_OVERLAY_ADDRESS(draw))
/* These old overlay signatures used words for SH-4 matrix addresses. */
#ifndef func_0020BCF0
#error "reverse product requires the verified resident import"
#endif
#undef func_0020BCF0
#define func_0020BCF0(dst, src) RhGeom_MulMatrixRev((s32)DOTR_OVERLAY_ADDRESS(dst), (s32)DOTR_OVERLAY_ADDRESS(src))

#if !defined(func_00103620) || !defined(func_001036A0)
#error "particle vector adapters require the verified resident imports"
#endif
#undef func_00103620
#undef func_001036A0
#define func_00103620(dst, src) LkAddVector((dst), DOTR_OVERLAY_ADDRESS(src))
#define func_001036A0(dst, src) LkMulVector((dst), DOTR_OVERLAY_ADDRESS(src))

#endif
