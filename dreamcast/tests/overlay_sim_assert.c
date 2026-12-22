/* Keep SH4ZAM alignment and FPSCR assertions live in the freestanding
 * simulator. A trap stops the guest before the required result breakpoint. */
#include <assert.h>

void __assert(const char *file, int line, const char *expr, const char *msg, const char *func) {
    (void)file;
    (void)line;
    (void)expr;
    (void)msg;
    (void)func;
    __asm__ volatile ("trapa #0xc3");
    __builtin_unreachable();
}
