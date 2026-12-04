s32 Ex3d_RotTransPersAuto(void *points, void *work, void *transform, void *packet, f32 *arg4) {
    f32 matrix[4][4];
    f32 *input = points;
    f32 *output = work;
    u8 *vertex = (u8 *)packet + 0x10;
    u64 tags, flags;
    s32 count = 0;
    u16 length;
    f32 sum = 0.0f;
    s32 i;

    __builtin_memcpy(&length, packet, sizeof(length));
    __builtin_memcpy(&tags, (u8 *)packet + 8, sizeof(tags));
    flags = tags;
    if (transform == 0) {
        RhView_GetWorldScreenMatrix(matrix);
        transform = matrix;
    }
    for (i = 0; i < length; i++, flags >>= 4) {
        if ((flags & 0xF) == 4) {
            input[3] = 1.0f;
            input += 4;
            count++;
        }
    }
    RhGeom_PushMatrix((s32)transform);
    RhGeom_MulMatrixVectorArray(work, 0, points, count);
    RhGeom_PopMatrix();

    __builtin_memcpy(&flags, (u8 *)packet + 8, sizeof(flags));
    for (i = 0; i < length; i++, vertex+=8, flags >>= 4) {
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
            dotr_store_projected_xyz(vertex, func_001A23B0(16.0f * output[0]),
                                     func_001A23B0(16.0f * output[1]), func_001A23B0(output[2]));
            sum += output[3];
            output += 4;
        }
    }
    if (arg4 != NULL) {
        *arg4 = sum / (f32)count;
    }
    return 1;
}
