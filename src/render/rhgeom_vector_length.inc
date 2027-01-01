f32 RhGeom_GetVectorScalor(const void *xyz) {
    f32 vec[3];
    __builtin_memcpy(vec, xyz, sizeof(vec));
    return func_001A6C60(vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2]);
}
