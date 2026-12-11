#include "mod/c611.c"
#ifdef DOTR_C611_NATIVE
#define ENTRY native_frame
#else
#define ENTRY ref_frame
#endif
int ENTRY(void *g,int code) { return func_01E01050_c611((int)g,code); }
