#include "mod/c502.c"
#ifdef DOTR_C502_NATIVE
#define FRAME native_frame
#define FLASH native_flash
#else
#define FRAME ref_frame
#define FLASH ref_flash
#endif
void FRAME(void *o,void *cam) { func_01E001E0_c502(0,o,cam); }
void FLASH(void *c) { func_01E00080_c502(0,c); }
