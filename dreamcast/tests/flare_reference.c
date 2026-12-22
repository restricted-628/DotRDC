/* Compile one original overlay per TU so private declarations stay local. */
#define DOTR_DREAMCAST_MODULE
#define DOTR_TEST_AFX04_REFERENCE
#if REFERENCE == 10
#include "mod/b010.c"
int reference10(void *work, int n) { return func_01E02000_b010(work, 32, n); }
#elif REFERENCE == 59
#include "mod/b059.c"
int reference59(void *work, int n) { return func_01E03720_b059(work, 32, n); }
#elif REFERENCE == 172
#include "mod/b172.c"
int reference172(void *work, int n) { return func_01E012E0_b172(work, 32, n); }
#endif
