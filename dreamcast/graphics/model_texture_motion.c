#include "model_texture_motion.h"
#include <errno.h>

static int active_cell(const dotr_texture_track_t *track, dotr_texture_cursor_t *cursor,
                       uint32_t frame) {
    switch(track->kind) {
        case 1:
            if(frame && frame % track->period == 0) {
                if(++cursor->cell == track->cells) cursor->cell = 0;
            }
            return cursor->cell;
        case 3: {
            unsigned span = cursor->direction > 0 ? track->period : track->second;
            if(frame && frame % span == 0) {
                int cell = cursor->cell + cursor->direction;
                if(cell < 0) cell = 0;
                if(cell >= track->cells) cell = track->cells - 1;
                cursor->cell = cell;
                if(cell == 0 || cell == track->cells - 1) {
                    cursor->direction = -cursor->direction;
                    cursor->counter = 1;
                }
            }
            return cursor->cell;
        }
        case 4:
            return frame >= track->period && frame <= track->second ? 0 : -1;
        case 5:
        case 6: {
            unsigned duration = track->second & 255u;
            if(cursor->enabled) {
                if(track->kind == 5 && frame == track->period) return 0;
                if(++cursor->time < duration) return 0;
                cursor->enabled = 0;
                return -1;
            }
            if(track->kind == 5 ? frame != track->period : frame % track->period != 0)
                return -1;
            if(duration) {
                cursor->enabled = 1;
                cursor->time = 0;
            }
            return 0;
        }
    }
    return -1;
}

int dotr_texture_motion_load(const dotr_texture_track_t *tracks, size_t count,
                             const dotr_atlas_point_t *cells, dotr_texture_cursor_t *cursors,
                             unsigned animation, uint32_t frame, int paused_or_stoned,
                             dotr_texture_copy_t *out, size_t capacity) {
    if(paused_or_stoned || count == 0) return 0;
    if(!tracks || !cells || !cursors || !out || capacity < count) {
        errno = capacity < count ? ENOSPC : EINVAL;
        return -1;
    }
    int emitted = 0;
    for(size_t i = 0; i < count; ++i) {
        const dotr_texture_track_t *track = &tracks[i];
        dotr_texture_cursor_t *cursor = &cursors[i];
        uint32_t tick = track->counted ? cursor->counter++ : frame;
        if(!(track->animation_mask & (1u << (animation & 31)))) continue;
        int cell = active_cell(track, cursor, tick);
        if(cell < 0) continue;
        dotr_atlas_point_t source = cells[track->first_cell + cell];
        if(!cell && source.x == track->dst_x && source.y == track->dst_y) continue;
        out[emitted++] = (dotr_texture_copy_t) {
            source.x, source.y, track->dst_x, track->dst_y, track->width, track->height
        };
    }
    return emitted;
}
