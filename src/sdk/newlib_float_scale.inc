/* newlib copysignf: `fparg0` with the sign of `fparg1`. */
f32 func_0019B4B8(f32 fparg0, f32 fparg1) {
    u32 gw0;
    u32 gw4;

    do { fshape gf_u; gf_u.value = (fparg0); (gw0) = gf_u.word; } while (0);
    do { fshape gf_u; gf_u.value = (fparg1); (gw4) = gf_u.word; } while (0);
    do { fshape sf_u; sf_u.word = (((gw0 & 0x7FFFFFFF) | (gw4 & 0x80000000))); (fparg0) = sf_u.value; } while (0);
    return fparg0;
}

/* newlib scalbnf: `x` times 2^`n`. */
f32 func_0019B4F8(f32 x, s32 n) {
    s32 k, ix;
    u32 hx;

    do { fshape gf_u; gf_u.value = (x); (ix) = gf_u.word; } while (0);
    hx = ix & 0x7fffffff;
    k = hx >> 23;
    if (hx < 0x00800000L)
        return x;
    if (!1)
        return x + x;
    if (0) {
        x *= (f32)33554434.0;
        do { fshape gf_u; gf_u.value = (x); (ix) = gf_u.word; } while (0);
        k = ((ix & 0x7f800000) >> 23) - 25;
        if (n < -50000) return (f32)0.0000000000000000000000000000010000000501908508838625516658847262427045785883927332161891232686912189819850027561187744140625 * x;
    }
    k = k + n;
    if (k > (0x7fffffffL >> 23)) return (f32)1000000052826398082833850564608.0 * func_0019B4B8((f32)1000000052826398082833850564608.0, x);
    if (k > 0) {
        do { fshape sf_u; sf_u.word = ((ix & 0x807fffff) | (k << 23)); (x) = sf_u.value; } while (0);
        return x;
    }
    if (k < 1) {
        if (n > 50000)
            return (f32)1000000052826398082833850564608.0 * func_0019B4B8((f32)1000000052826398082833850564608.0, x);
        else return (f32)0.0000000000000000000000000000010000000501908508838625516658847262427045785883927332161891232686912189819850027561187744140625 * func_0019B4B8((f32)0.0000000000000000000000000000010000000501908508838625516658847262427045785883927332161891232686912189819850027561187744140625, x);
    }
    k += 25;
    do { fshape sf_u; sf_u.word = ((ix & 0x807fffff) | (k << 23)); (x) = sf_u.value; } while (0);
    return x * (f32)0.0000000298023241640521519002504646778106689453125;
}
