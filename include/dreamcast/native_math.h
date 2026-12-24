#ifndef DOTR_DC_NATIVE_MATH_H
#define DOTR_DC_NATIVE_MATH_H

/* The resident and fixed members share these C entry points. Inputs may
 * overlap the result. The unsigned conversion returns the raw word as int
 * to preserve the recovered callers' 32-bit register and expression types. */
void dotr_vec4_add(void *out, void *lhs, void *rhs);
void dotr_vec4_sub(void *out, void *lhs, void *rhs);
void dotr_vec4_mul(void *out, void *lhs, void *rhs);
void dotr_vec4_scale(void *out, void *src, float scale);
void dotr_mat4_translate_copy(void *out, void *src, void *translation);
void dotr_mat4_apply(void *out, void *matrix, void *src);
void dotr_vec4_copy(void *out, void *src);
void dotr_mat4_copy(void *out, void *src);
void dotr_mat4_multiply(void *out, void *left, void *right);
int dotr_f2i_sat(float value);
int dotr_f2u_sat(float value);
float dotr_sqrtf(float value);
float dotr_fabsf(float value);
float dotr_fx_sin(float radians);
float dotr_fx_cos(float radians);
float dotr_sinf(float radians);
float dotr_cosf(float radians);
float dotr_tanf(float radians);
float dotr_asinf(float value);
float dotr_atan2f(float y, float x);
float dotr_fmodf(float value, float divisor);
/* Authored powers use an integral exponent in the fixed-member float ABI. */
float dotr_powf(float base, float exponent);
float dotr_depth_float(unsigned long long depth);
long long dotr_s64_div(long long numerator, long long denominator);

#endif
