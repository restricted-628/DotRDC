#ifndef DOTR_CAMPAIGN_FACE_H
#define DOTR_CAMPAIGN_FACE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t u0, v0, u1, v1; /* Source atlas texels. */
    int16_t x, y;           /* Playfield pixels before scanout's +16 Y. */
    uint8_t resource;
} dotr_campaign_face_part_t;

/* Report 0 for a texture generation held by the pending frame, -EAGAIN
 * while it is pending, or a terminal negative errno. One query per live slot. */
typedef int (*dotr_campaign_face_ready_t)(void *context, unsigned resource);

/* Call at the actual ShFace_Draw site in the campaign mode-after draw. On
 * success, the game's part clocks and RNG advance once. Keep the output
 * and its resource leases through replay and last render COMPLETE.
 * Readiness and capacity failure occur before any part or RNG advances. */
int dotr_campaign_face_capture(dotr_campaign_face_part_t *parts, size_t capacity,
    size_t *count, dotr_campaign_face_ready_t ready, void *context);

#endif
