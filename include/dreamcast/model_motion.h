#ifndef DOTR_MODEL_MOTION_H
#define DOTR_MODEL_MOTION_H

#include <stdint.h>

typedef struct {
    const void *keys;
    /* Board-only packed rotation tracks carry a model_rotation_keys.h
     * tag here. All other callers supply ordinary 16-byte key counts. */
    uint32_t count;
} dotr_model_motion_track_t;

/* Each key is a u32 tick followed by three binary32 position/scale values
 * or three signed fixed-angle words. Tracks are unsigned-tick ordered.
 * Absent channels leave the caller's seeded rest values and flags intact. */
typedef struct {
    dotr_model_motion_track_t position, rotation, scale;
} dotr_model_motion_tracks_t;

int dotr_model_motion_float(const dotr_model_motion_tracks_t *tracks, float time,
                            int flags, float position[3], int rotation[3],
                            float scale[3], float translation_factor);

int dotr_model_motion_pulse(const dotr_model_motion_tracks_t *tracks, uint32_t time,
                            int flags, float position[3], int rotation[3],
                            float scale[3], float translation_factor);

int dotr_model_motion_blend(const dotr_model_motion_tracks_t *first, float time0, float weight0,
                            const dotr_model_motion_tracks_t *second, float time1, float weight1,
                            int flags, float position[3], int rotation[3],
                            float scale[3], float translation_factor);

#endif
