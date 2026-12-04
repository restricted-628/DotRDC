#include "common.h"
#include "stock_math_thunks.h"

#if defined(DOTR_MATH_REPLAY_TRACE) && DOTR_MATH_REPLAY_TRACE
#include "replay_trace.h"
#define C400_APPLY dotr_math_replay_apply
#define C401_PROJECT dotr_math_replay_project
#else
#define C400_APPLY sceVu0ApplyMatrix
#define C401_PROJECT Ex3d_RotTransPersAutoCalcQ
#endif

_Static_assert(__builtin_types_compatible_p(__typeof__(dotr_stock_c400_apply_matrix),
                                            __typeof__(sceVu0ApplyMatrix)),
               "C400 resident matrix service ABI");
_Static_assert(__builtin_types_compatible_p(__typeof__(dotr_stock_c401_project_quad),
                                            __typeof__(Ex3d_RotTransPersAutoCalcQ)),
               "C401 resident projection service ABI");
_Static_assert(__builtin_types_compatible_p(__typeof__(C400_APPLY), __typeof__(sceVu0ApplyMatrix)),
               "C400 forwarding target ABI");
_Static_assert(__builtin_types_compatible_p(__typeof__(C401_PROJECT), __typeof__(Ex3d_RotTransPersAutoCalcQ)),
               "C401 forwarding target ABI");

void dotr_stock_c400_apply_matrix(void *out, void *matrix, void *src)
{
    C400_APPLY(out, matrix, src);
}

int dotr_stock_c401_project_quad(void *src, void *work, void *matrix,
                                 void *packet, float *average)
{
    return C401_PROJECT(src, work, matrix, packet, average);
}
