/* Native arithmetic for the game and its fixed members. No EE compiler
 * runtime, register bridge or emulated float/double unpackers. */
/* The recovered game-wide header redeclares libc with address-word
 * arguments. This unit needs only the scalar types and native ABI. */
#include "dreamcast/native_math.h"
#ifdef DOTR_DC_SHZ_TRIG
#include "dreamcast/phase_math.h"
#include <sh4zam/shz_scalar.h>
#endif
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef union { f32 value; u32 word; } fshape;
extern f32 D_002BE120[]; /* fmod signed zeros */
#define func_001A6970 dotr_fabsf

s64 dotr_s64_div(s64 numerator, s64 denominator) {
    /* The angle routine tests the denominator and uses bounded products. */
    return numerator / denominator;
}

/* Round a positive integer to a multiple of 2^shift, ties to even.
 * Both stages start below 2^63, so the carry fits in u64. */
static u64 round_depth(u64 value, unsigned shift) {
    u64 half = 1ULL << (shift - 1);
    u64 retained = value >> shift;
    u64 low = value & ((half << 1) - 1);
    return (retained + (low > half || (low == half && (retained & 1)))) << shift;
}

float dotr_depth_float(u64 depth) {
    /* Normal projected depths need just FLOAT. Above that range, model
     * the sticky bit and both rounds with integers, without changing PR. */
    if (depth <= 0x01000000u)
        return (float)(s32)depth;
    unsigned half = depth >> 63;
    if (half)
        depth = (depth >> 1) | (depth & 1);
    if (depth >= (1ULL << 53)) {
        if (depth & 2047)
            depth |= 2048;
        depth = round_depth(depth, 11 - __builtin_clzll(depth));
    }
    unsigned exponent = 63 - __builtin_clzll(depth);
    unsigned shift = exponent - 23;
    u32 sig = round_depth(depth, shift) >> shift;
    /* Addition carries a rounded significand into the next exponent. */
    u32 bits = ((exponent + half + 126) << 23) + sig;
    float result;
    __builtin_memcpy(&result, &bits, sizeof(result));
    return result;
}

/* Cast only representable values. The old unpacker saturates infinities
 * and even NaNs according to the sign bit. Test bits before FTRC so no
 * nonfinite input reaches an FP compare or an out-of-range C cast. */
int dotr_f2i_sat(float value) {
    u32 bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    if ((bits & 0x7fffffffu) < 0x3f800000u)
        return 0;  /* Includes subnormals regardless of FPSCR.DN. */
    if ((bits & 0x7fffffffu) >= 0x4f000000u)
        return bits >> 31 ? (-2147483647 - 1) : 2147483647;
    return (s32)value;
}

int dotr_f2u_sat(float value) {
    u32 bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    if ((s32)bits < 0x3f800000)
        return 0;
    if (bits >= 0x4f800000u)
        return -1;
    /* SH-4 FTRC is signed. Subtraction is exact in [2^31, 2^32). */
    if (bits >= 0x4f000000u)
        return (s32)(value - 0x1p31f) + (-2147483647 - 1);
    return (s32)value;
}

float dotr_fabsf(float value) {
#ifdef DOTR_DC_SHZ_TRIG
    return shz_fabsf(value);
#else
    return __builtin_fabsf(value);
#endif
}

/* Keep full range reduction for large angles and near tangent poles. */
extern float sinf(float), cosf(float), tanf(float);
#ifdef DOTR_DC_SHZ_TRIG
float dotr_sinf(float x) {
    return __builtin_fabsf(x) <= SHZ_F_TAU ? dotr_phase_pair(x).sin : sinf(x);
}
float dotr_cosf(float x) {
    return __builtin_fabsf(x) <= SHZ_F_TAU ? dotr_phase_pair(x).cos : cosf(x);
}
float dotr_tanf(float x) {
    /* GCalc_Trans sweeps from 2pi/5 to zero. */
    if (__builtin_fabsf(x) <= 1.26f) {
        const shz_sincos_t pair = dotr_phase_pair(x);
        return pair.sin / pair.cos;
    }
    return tanf(x);
}
#else
float dotr_sinf(float x) { return sinf(x); }
float dotr_cosf(float x) { return cosf(x); }
float dotr_tanf(float x) { return tanf(x); }
#endif

#ifdef DOTR_DC_SHZ_TRIG
/* Camera/effect angles, not serialized values. SH4ZAM bounds the errors
 * at 8e-6 and 1.4e-5 radians (default atan2 polynomial). The two signs of
 * pi describe the same rotation; the camera wraps the result by a turn. */
float dotr_asinf(float x) { return shz_asinf(x); }
float dotr_atan2f(float y, float x) { return shz_atan2f(y, x); }
float dotr_sqrtf(float x) { return shz_sqrtf(x); }

/* The only live remainder calls wrap bounded camera angles by 2pi. */
float dotr_fmodf(float x, float divisor) { return shz_fmodf(x, divisor); }

/* Keep the fixed-member float ABI. All authored powers are integral:
 * signed coordinates squared, cubic curves, or GCalc_Trans's s32 power.
 * shz_powf's positive-base approximation is not valid for these inputs. */
float dotr_powf(float x, float power) {
    if (power == 2.0f) return shz_powif(x, 2);
    if (power == 3.0f) return shz_powif(x, 3);
    return shz_powif(x, (int)power);
}
#else
/* Reference kernels for standalone builds without the SH4ZAM backend. */
#define func_001A5700 dotr_sqrtf
#define func_001A43A8 dotr_asinf
#define func_001A4760 dotr_atan2f
#define func_001A4948 dotr_fmodf
#define func_001A4B18 dotr_powf
#define func_001A65F8 game_atan
#define func_0019B4B8 game_copysign
#define func_0019B4F8 game_scale
static float game_atan(float);
static float game_copysign(float, float);
static float game_scale(float, int);
#include "../float_root.inc"
#include "../float_angle.inc"
#include "../float_functions.inc"
#endif
