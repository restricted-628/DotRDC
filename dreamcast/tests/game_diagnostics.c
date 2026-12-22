/* Bare SH-4 simulator: intercept the vprintf boundary, not the two game
 * entries. Check register and stack varargs, promotions and return values. */
#include <stdarg.h>
#include <limits.h>
#include <string.h>

extern int func_00199B50(const char *, ...);
extern int func_00199B50_b(const char *, ...);
extern int func_00195070(int);
extern int tanD_360_(long long, long long);

static int calls;
static volatile unsigned checks, failures;
#define CHECK(expr) do { ++checks; if (!(expr)) ++failures; } while (0)

int __wrap_vprintf(const char *fmt, va_list ap) {
    if (++calls == 1) {
        CHECK(!strcmp(fmt, "%i %d %x %d %d %d %f %lld %s"));
        CHECK(va_arg(ap, int) == 17);
        CHECK(va_arg(ap, int) == -4);
        CHECK(va_arg(ap, unsigned) == 0xabcu);
        CHECK(va_arg(ap, int) == 9);
        CHECK(va_arg(ap, int) == 10);
        CHECK(va_arg(ap, int) == 11);
        CHECK(va_arg(ap, double) == 2.5);
        CHECK(va_arg(ap, long long) == 0x1122334455667788ll);
        CHECK(!strcmp(va_arg(ap, const char *), "end"));
        return 42;
    }
    CHECK(calls == 2 && !strcmp(fmt, "error"));
    return -1;
}

__attribute__((noinline)) int dotr_diagnostics_result(void) { return failures != 0; }
int main(void) {
    CHECK(func_00199B50("%i %d %x %d %d %d %f %lld %s", 17,-4,0xabcu,9,10,11,
                        2.5,0x1122334455667788ll,"end") == 42);
    CHECK(func_00199B50_b("error") == -1);
    CHECK(func_00195070(0) == 0 && func_00195070(-1) == 1);
    CHECK(func_00195070(INT_MAX) == INT_MAX && func_00195070(INT_MIN) == INT_MIN);
    CHECK(tanD_360_(-5, 5) == 135 && tanD_360_(5, -5) == 315);
    return dotr_diagnostics_result();
}
