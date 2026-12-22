#if FAN_MEMBER == 531
#include "mod/c531.c"
#define DRAW func_01E00460_c531
#elif FAN_MEMBER == 532
#include "mod/c532.c"
#define DRAW func_01E00460_c532
#else
#include "mod/c514.c"
#define DRAW func_01E00460_c514
#endif
#if defined(DOTR_C514_NATIVE) || defined(DOTR_C531_NATIVE) || defined(DOTR_C532_NATIVE)
#define FRAME native_frame
#else
#define FRAME ref_frame
#endif
void FRAME(void *model,void *fx,void *cam) { DRAW(41,model,fx,cam); }
