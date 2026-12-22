#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("Os", "fp-contract=off")))
#endif
s32 Ex3d_RotTransPersAuto(void *points, void *work, void *transform, void *packet, f32 *arg4) {
    enum { sprite_tags = 0x42421 }; /* RGBAQ, then UV/XYZ pairs. */
    f32 matrix[4][4];
    f32 *input = points;
    f32 *output = work;
    u8 *vertex = (u8 *)packet + 0x10;
    u64 flags;
    s32 count = 0;
    u16 length;
    f32 sum = 0.0f;
    s32 i;
    s32 stride = 8;

    __builtin_memcpy(&length, packet, sizeof(length));
    __builtin_memcpy(&flags, (u8 *)packet + 8, sizeof(flags));
    if (transform == 0) {
        RhView_GetWorldScreenMatrix(matrix);
        transform = matrix;
    }
    if (length == 5 && flags == sprite_tags) {
        input[3] = 1.0f;
        input[7] = 1.0f;
        count = 2;
    } else if (length == 9 && flags == 0x424242421ULL) {
        input[3] = 1.0f;
        input[7] = 1.0f;
        input[11] = 1.0f;
        input[15] = 1.0f;
        count = 4;
    } else {
        for (i = 0; i < length; i++, flags >>= 4) {
            if ((flags & 0xF) == 4) {
                input[3] = 1.0f;
                input += 4;
                count++;
            }
        }
    }
    dotr_geom_transform_batch(work, transform, points, count);

    /* Read the tags again because transform scratch may overlap the packet.
     * These regular packets place the first XYZ at 32 with a 16-byte stride. */
    __builtin_memcpy(&flags, (u8 *)packet + 8, sizeof(flags));
    if (length == 5 && flags == sprite_tags) {
        length = 2;
        flags = 0x44;
        vertex += 16;
        stride = 16;
    } else if (length == 9 && flags == 0x424242421ULL) {
        length = 4;
        flags = 0x4444;
        vertex += 16;
        stride = 16;
    }
    for (i = 0; i < length; i++, vertex += stride, flags >>= 4) {
        if ((flags & 0xF) == 4) {
            f32 reciprocal = 1.0f / output[3];
            output[0] *= reciprocal;
            output[1] *= reciprocal;
            output[2] *= reciprocal;
            if (output[2] < 1.0f || !(output[2] <= 16777215.0f) ||
                output[0] < 0.0f || !(output[0] <= 4095.0f) ||
                output[1] < 0.0f || !(output[1] <= 4095.0f)) {
                return 0;
            }
            dotr_store_projected_xyz(vertex, (s32)(16.0f * output[0]),
                                     (s32)(16.0f * output[1]), (s32)output[2]);
            sum += output[3];
            output += 4;
        }
    }
    if (arg4 != NULL) {
        *arg4 = sum / (f32)count;
    }
    return 1;
}
