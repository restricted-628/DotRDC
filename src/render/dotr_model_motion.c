#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/model_motion.h"
#include "dreamcast/model_rotation_keys.h"

#include <stdbool.h>

extern long long RhGeom_RotationInterpolate(int from, int to,
                                            float before, float after);
extern void RhGeom_RoationComplexInterpolate(int *out, int *from, int *to,
                                             float before, float after);

typedef struct {
    uint32_t tick;
    union {
        float coordinate[3];
        int angle[3];
    } value;
} motion_key_t;
_Static_assert(sizeof(motion_key_t) == 16, "MOT key stride");

typedef struct {
    bool pulse;
    uint32_t tick;
    float time;
} motion_time_t;

/* SH-4 has a signed single-precision conversion. Keep the rounding bit
 * when an unsigned tick difference needs to be halved to fit that input. */
static float tick_float(uint32_t tick)
{
    if (tick <= 0x7fffffffu)
        return (float)(int)tick;
    return (float)(int)((tick >> 1) | (tick & 1)) * 2.0f;
}

/* Packed tracks have at least three keys. Locate the interval and decode
 * its two endpoints together: the row stride and axis minima are shared. */
static bool packed_keys(const dotr_model_motion_track_t *track, motion_time_t time,
                        motion_key_t *left, motion_key_t *right)
{
    const unsigned tag = track->count;
    const unsigned count = (uint16_t)tag;
    const unsigned stride = dotr_rotation_stride(tag);
    const uint16_t *rows = track->keys;
    /* Packed ticks fit exactly in binary32. A larger pulse still sorts last. */
    const float target = time.pulse ? tick_float(time.tick) : time.time;
    unsigned low = 0, high = count;
    while (low < high) {
        const unsigned mid = (low + high) / 2;
        if ((float)rows[mid * stride] <= target)
            low = mid + 1;
        else
            high = mid;
    }

    const unsigned index = low ? low - 1 : 0;
    const uint16_t *row = rows + index * stride;
    left->tick = row[0];
    const bool single = index + 1 == count || (time.pulse && left->tick == time.tick);
    if (!single)
        right->tick = row[stride];
    ++row;
    int base[3];
    __builtin_memcpy(base, rows + dotr_rotation_base_offset(count, stride), sizeof(base));
    for (unsigned a = 0; a < 3; ++a) {
        const bool varying = tag & (1u << (16 + a));
        left->value.angle[a] = base[a] + (varying ? *row : 0);
        if (!single)
            right->value.angle[a] = base[a] + (varying ? row[stride] : 0);
        if (varying)
            ++row;
    }
    return single;
}

static uint32_t left_key(const dotr_model_motion_track_t *track, motion_time_t time,
                         uint32_t count)
{
    uint32_t low = 0, high = count;
    while (low < high) {
        const uint32_t mid = low + (high - low) / 2;
        const unsigned char *keys = track->keys;
        uint32_t tick;
        __builtin_memcpy(&tick, keys + mid * sizeof(motion_key_t), sizeof(tick));
        const bool passed = time.pulse ? tick <= time.tick : tick_float(tick) <= time.time;
        if (passed)
            low = mid + 1;
        else
            high = mid;
    }
    return low ? low - 1 : 0;
}

static bool single_key(const dotr_model_motion_track_t *track, motion_time_t time,
                       motion_key_t *left, motion_key_t *right)
{
    if (track->count & DOTR_ROTATION_PACKED)
        return packed_keys(track, time, left, right);

    /* The retail float and pulse functions both read key zero for a
     * channel with fewer than three keys, even for a two-key channel. */
    const uint32_t count = track->count;
    const unsigned char *keys = track->keys;
    const uint32_t index = count < 3 ? 0 : left_key(track, time, count);
    __builtin_memcpy(left, keys + index * sizeof(*left), sizeof(*left));
    if (count < 3 || index + 1 == count ||
        (time.pulse && left->tick == time.tick))
        return true;
    __builtin_memcpy(right, keys + (index + 1) * sizeof(*right), sizeof(*right));
    return false;
}

static void sample_coordinate(const dotr_model_motion_track_t *track,
                              motion_time_t time, float out[3], bool position,
                              float translation_factor)
{
    motion_key_t left, right;
    if (single_key(track, time, &left, &right)) {
        __builtin_memcpy(out, left.value.coordinate, sizeof(left.value.coordinate));
    } else {
        /* The pulse position path divides after accumulation. All scale
         * sampling normalizes each weight before multiplying. */
        const float duration = tick_float(right.tick - left.tick);
        const bool accumulate_first = time.pulse && position;
        float before = time.pulse ? tick_float(right.tick - time.tick) : tick_float(right.tick) - time.time;
        float after = time.pulse ? tick_float(time.tick - left.tick) : time.time - tick_float(left.tick);
        if (!accumulate_first) {
            before /= duration;
            after /= duration;
        }
        for (int i = 0; i < 3; ++i) {
            const float value = before * left.value.coordinate[i] + after * right.value.coordinate[i];
            out[i] = accumulate_first ? value / duration : value;
        }
    }
    if (position)
        for (int i = 0; i < 3; ++i)
            out[i] *= translation_factor;
}

static void sample_rotation(const dotr_model_motion_track_t *track,
                            motion_time_t time, int out[3])
{
    motion_key_t left, right;
    if (single_key(track, time, &left, &right)) {
        __builtin_memcpy(out, left.value.angle, sizeof(left.value.angle));
    } else {
        const float duration = tick_float(right.tick - left.tick);
        const float before = (time.pulse ? tick_float(right.tick - time.tick)
                                         : tick_float(right.tick) - time.time) / duration;
        const float after = (time.pulse ? tick_float(time.tick - left.tick)
                                        : time.time - tick_float(left.tick)) / duration;
        for (int i = 0; i < 3; ++i)
            out[i] = (int)RhGeom_RotationInterpolate(left.value.angle[i],
                                                          right.value.angle[i], before, after);
    }
}

static int sample(const dotr_model_motion_tracks_t *tracks, motion_time_t time,
                  int flags, float position[3], int rotation[3], float scale[3], float factor)
{
    if (tracks->position.count) {
        sample_coordinate(&tracks->position, time, position, true, factor);
        flags &= ~1;
    }
    if (tracks->rotation.count) {
        sample_rotation(&tracks->rotation, time, rotation);
        flags &= ~2;
    }
    if (tracks->scale.count) {
        sample_coordinate(&tracks->scale, time, scale, false, factor);
        flags &= ~4;
    }
    return flags;
}

int dotr_model_motion_float(const dotr_model_motion_tracks_t *tracks, float time,
                            int flags, float position[3], int rotation[3],
                            float scale[3], float translation_factor)
{
    return sample(tracks, (motion_time_t){.time = time},
                  flags, position, rotation, scale, translation_factor);
}

int dotr_model_motion_pulse(const dotr_model_motion_tracks_t *tracks, uint32_t time,
                            int flags, float position[3], int rotation[3],
                            float scale[3], float translation_factor)
{
    return sample(tracks, (motion_time_t){.pulse = true, .tick = time},
                  flags, position, rotation, scale, translation_factor);
}

int dotr_model_motion_blend(const dotr_model_motion_tracks_t *first, float time0, float weight0,
                            const dotr_model_motion_tracks_t *second, float time1, float weight1,
                            int flags, float position[3], int rotation[3],
                            float scale[3], float translation_factor)
{
    float right_position[3], right_scale[3];
    int right_rotation[3];
    __builtin_memcpy(right_position, position, sizeof(right_position));
    __builtin_memcpy(right_rotation, rotation, sizeof(right_rotation));
    __builtin_memcpy(right_scale, scale, sizeof(right_scale));

    flags = dotr_model_motion_float(first, time0, flags, position, rotation, scale,
                                    translation_factor);
    flags = dotr_model_motion_float(second, time1, flags, right_position, right_rotation,
                                    right_scale, translation_factor);
    for (int i = 0; i < 3; ++i)
        position[i] = position[i] * weight0 + right_position[i] * weight1;
    RhGeom_RoationComplexInterpolate(rotation, rotation, right_rotation, weight0, weight1);
    if (!(flags & 4))
        for (int i = 0; i < 3; ++i)
            scale[i] = scale[i] * weight0 + right_scale[i] * weight1;
    return flags;
}
#endif
