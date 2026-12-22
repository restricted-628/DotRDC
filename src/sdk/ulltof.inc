/* Converts an unsigned 64-bit integer to float. */
f32 _f_ulltof(u64 value) {
    f32 result;

    if ((s64) value > 0) {
        return func_001A1F18(value);
    }
    result = func_001A1F18((value >> 1) | (value & 1));
    return result + result;
}
