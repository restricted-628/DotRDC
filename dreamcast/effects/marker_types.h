#ifndef DOTR_DC_MARKER_TYPES_H
#define DOTR_DC_MARKER_TYPES_H

#include "marker.h"
#include "../../include/dreamcast/marker_draw.h"
#include <stddef.h>

/* This translation unit needs only these retail scalar types, not the
 * resident-wide PS2 declarations with conflicting pointer signatures. */
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef dotr_marker_point_t Vec_c606_01E00080;
typedef struct { Vec_c606_01E00080 v[6]; } Tri_c606_01E00080;
typedef dotr_marker_state Obj_c606_01E00080;

_Static_assert(sizeof(Tri_c606_01E00080) == 0x60, "six retail XYZW points");
_Static_assert(sizeof(dotr_marker_state) == 0x14, "marker state layout");
#define DOTR_CHECK_MARKER_PACKET(pkt, vertex) \
    _Static_assert(offsetof(pkt, v) == 16 && sizeof(vertex) == 16 && \
                   offsetof(vertex, p) == 8 && offsetof(pkt, end) == 64 && \
                   sizeof(pkt) == 72, "original marker packet layout")
/* Both names resolve to typed resident C calls, never PS2 addresses.
 * The packet still records drawing intent; this is not PVR submission. */
#define func_00205440 Ex3d_RotTransPers
#define func_002086D0 ExAssignAlpha
extern s32 func_002086D0(void *, s64);

#endif
