/* newlib __ieee754_sqrtf: square root of `x`. */
f32 func_001A5700(f32 x) {
    f32 z;
    u32 r, hx;
    s32 ix, s, q, m, t, i;

    do { fshape gf_u; gf_u.value = (x); (ix) = gf_u.word; } while (0);
    hx = ix & 0x7fffffff;
    if (hx < 0x00800000L) return x;
    if (ix < 0) return (x - x) / (x - x);
#if defined(DOTR_DREAMCAST) && defined(__sh__)
    /* The original routine returns subnormals unchanged, and treats
     * exponent 255 as a finite exponent. Only replace positive normals. */
    if (hx < 0x7f800000u) {
        __asm__("fsqrt %0" : "+f"(x));
        return x;
    }
#endif
    m = (ix >> 23);
    if (0) {
        for (i = 0; (ix & 0x00800000L) == 0; i++) ix <<= 1;
        m -= i - 1;
    }
    m -= 127;
    ix = (ix & 0x007fffffL) | 0x00800000L;
    if (m & 1)
        ix += ix;
    m >>= 1;
    ix += ix;
    q = s = 0;
    r = 0x01000000L;
    while (r != 0) {
        t = s + r;
        if (t <= ix) {
            s = t + r;
            ix -= t;
            q += r;
        }
        ix += ix;
        r >>= 1;
    }
    if (ix != 0) {
        z = (f32)1.000000059604644775390625 - (f32)0.0000000000000000000000000000010000000501908508838625516658847262427045785883927332161891232686912189819850027561187744140625;
        if (z >= (f32)1.000000059604644775390625) {
            z = (f32)1.000000059604644775390625 + (f32)0.0000000000000000000000000000010000000501908508838625516658847262427045785883927332161891232686912189819850027561187744140625;
            if (z > (f32)1.000000059604644775390625)
                q += 2;
            else
                q += (q & 1);
        }
    }
    ix = (q >> 1) + 0x3f000000L;
    ix += (m << 23);
    do { fshape sf_u; sf_u.word = (ix); (z) = sf_u.value; } while (0);
    return z;
}
