#ifndef DOTRDC_MATH_H
#define DOTRDC_MATH_H
/* Application scalar/trigonometry provider. Dreamcast uses SH4ZAM's SH-4
 * backend; host verification uses its software backend. Do not route runtime
 * math through KOS legacy math or resident libm callbacks. Standard floating
 * classification (isfinite/isnan) remains available through these headers. */
#include <sh4zam/shz_scalar.h>
#include <sh4zam/shz_trig.h>
#endif
