/* newlib atanf: arc tangent of `x`. */
#ifdef DOTR_DREAMCAST
/* Coefficients from newlib/libm/math/sf_atan.c, float conversion by
 * Ian Lance Taylor, Cygnus Support.
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 * Developed at SunPro, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this software is
 * freely granted, provided that this notice is preserved. */
f32 D_002BE608[] = {4.6364760399e-01f,7.8539812565e-01f,9.8279368877e-01f,1.5707962513e+00f};
f32 D_002BE618[] = {5.0121582440e-09f,3.7748947079e-08f,3.4473217170e-08f,7.5497894159e-08f};
f32 D_002BE628[] = {3.3333334327e-01f,-2.0000000298e-01f,1.4285714924e-01f,
    -1.1111110449e-01f,9.0908870101e-02f,-7.6918758452e-02f,6.6610731184e-02f,
    -5.8335702866e-02f,4.9768779427e-02f,-3.6531571299e-02f,1.6285819933e-02f};
#endif
f32 func_001A65F8(f32 x) {
    f32 w, s1, s2, z;
    s32 ix, hx, id;

    do { fshape gf_u; gf_u.value = (x); (hx) = gf_u.word; } while (0);
    ix = hx & 0x7fffffff;
    if (ix >= 0x50800000) {
        if (0)
            return x + x;
        if (hx > 0) return D_002BE608[3] + D_002BE618[3];
        else return -D_002BE608[3] - D_002BE618[3];
    } if (ix < 0x3ee00000) {
        if (ix < 0x31000000) {
            if ((f32)1000000052826398082833850564608.0 + x > (f32)1.000000059604644775390625) return x;
        }
        id = -1;
    } else {
        x = func_001A6970(x);
        if (ix < 0x3f980000) {
            if (ix < 0x3f300000) {
                id = 0; x = ((f32)2.00000011920928955078125 * x - (f32)1.000000059604644775390625) / ((f32)2.00000011920928955078125 + x);
            } else {
                id = 1; x = (x - (f32)1.000000059604644775390625) / (x + (f32)1.000000059604644775390625);
            }
        } else {
            if (ix < 0x401c0000) {
                id = 2; x = (x - (f32)1.500000059604644775390625) / ((f32)1.000000059604644775390625 + (f32)1.500000059604644775390625 * x);
            } else {
                id = 3; x = -(f32)1.000000059604644775390625 / x;
            }
        }
    }
    z = x * x;
    w = z * z;
    s1 = z * (D_002BE628[0] + w * (D_002BE628[2] + w * (D_002BE628[4] + w * (D_002BE628[6] + w * (D_002BE628[8] + w * D_002BE628[10])))));
    s2 = w * (D_002BE628[1] + w * (D_002BE628[3] + w * (D_002BE628[5] + w * (D_002BE628[7] + w * D_002BE628[9]))));
    if (id < 0) return x - x * (s1 + s2);
    else {
        z = D_002BE608[id] - ((x * (s1 + s2) - D_002BE618[id]) - x);
        return (hx < 0) ? -z : z;
    }
}
