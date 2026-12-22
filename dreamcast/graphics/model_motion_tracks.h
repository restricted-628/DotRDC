#ifndef DOTR_MODEL_MOTION_TRACKS_H
#define DOTR_MODEL_MOTION_TRACKS_H

#include "dreamcast/model_motion.h"
#include "dreamcast/model_rotation_keys.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* Like lRhModel_Setup{Float,Pulse,Multi}Motion, sample the intersection of
 * clip and skeleton traversal. Short clips leave the tail in its rest pose.
 * Validate any surplus rows too, without writing past the pose workspace. */
static inline size_t dotr_bind_motion_tracks(const void *data, size_t remaining,
                                             unsigned channels, bool board, size_t nodes,
                                             dotr_model_motion_tracks_t *tracks) {
    if(!channels || channels > 3) return 0;
    const uint8_t *cursor = data;
    size_t bound = 0;
    while(remaining) {
        dotr_model_motion_tracks_t extra;
        dotr_model_motion_tracks_t *row = bound < nodes ? &tracks[bound++] : &extra;
        *row = (dotr_model_motion_tracks_t){0};
        dotr_model_motion_track_t *const fields[] = {
            &row->position, &row->rotation, &row->scale};
        for(unsigned channel = 0; channel < channels; ++channel) {
            if(remaining < sizeof(uint32_t))
                return 0;
            uint32_t count;
            memcpy(&count, cursor, sizeof(count));
            cursor += sizeof(count);
            remaining -= sizeof(count);
            size_t bytes;
            if(count & DOTR_ROTATION_PACKED) {
                if(!board || channel != 1 || (count & 0x7ff80000u) ||
                   (uint16_t)count < 3 || ((uintptr_t)cursor & 3u))
                    return 0;
                bytes = dotr_rotation_bytes(count);
                if(bytes > remaining) return 0;
            } else {
                if(count > remaining / 16u) return 0;
                bytes = count * 16u;
            }
            *fields[channel] = (dotr_model_motion_track_t){count ? cursor : NULL, count};
            cursor += bytes;
            remaining -= bytes;
        }
    }
    return bound;
}
#endif
