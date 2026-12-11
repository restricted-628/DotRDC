#include "mod/c514.c"
#ifdef DOTR_C514_NATIVE
#define FRAME native_frame
#else
#define FRAME ref_frame
#endif
void FRAME(void *model,void *fx,void *cam) { func_01E00460_c514(41,model,fx,cam); }
