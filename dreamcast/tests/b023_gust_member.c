#include "common.h"
/* Keep the target ABI aliases for the reference; run its literal retail
 * scan count. The test intercepts timer probes outside the allocated pool. */
#ifdef DOTR_COMPARE_RETAIL_GUST
#undef DOTR_DREAMCAST_MODULE
#define B023_STEP reference_gust_step
#else
#define B023_STEP native_gust_step
#endif
#undef func_00101AF0
#define func_00101AF0 observed_timer
#include "mod/b023.c"
_Static_assert(__builtin_offsetof(Scene_b023_01E00990,fx)==0x3c,"gust records");
_Static_assert(sizeof(Fx_b023_01E00080)==0x44,"gust stride");
_Static_assert(__builtin_offsetof(Scene_b023_01E00990,tbl)==0x2814,"random table");
_Static_assert(sizeof(Scene_b023_01E00990)==0x2914,"cleared scene");
int B023_STEP(void *g,int code) { return func_01E00990_b023(g,code); }
