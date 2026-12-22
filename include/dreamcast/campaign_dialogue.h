#ifndef DOTR_CAMPAIGN_DIALOGUE_H
#define DOTR_CAMPAIGN_DIALOGUE_H

#include <stdint.h>

typedef struct {
    int16_t x, y;             /* Playfield pixels, before the scanout's +16 Y. */
    uint8_t first_row, rows; /* Source rows in the cooked message page. */
    uint8_t opacity[4];      /* Original GS vertex alpha with 128 as unity. */
} dotr_campaign_dialogue_quad_t;

enum { DOTR_DIALOGUE_NAME_WORDS = 14 };

typedef struct {
    uint16_t message;
    uint16_t player_name[DOTR_DIALOGUE_NAME_WORDS];
    uint8_t count;
    dotr_campaign_dialogue_quad_t quads[3];
    uint16_t next_message; /* Optional immutable-page hint, never a draw request. */
} dotr_campaign_dialogue_frame_t;

/* Capture once at Taku_Camp_TEXT_SHOW's mode-after phase. The original
 * draw-time conversation advance is part of this call. Keep the result
 * across media retries and retain it with the rendered bank. */
int dotr_campaign_dialogue_capture(dotr_campaign_dialogue_frame_t *out);

/* Authenticated dimensions are available before the page is resident. */
int dotr_campaign_dialogue_measure(unsigned message, unsigned *width, unsigned *height);

/* Set message identity and capture the live name words if the recipe uses
 * them. The snapshot stays authoritative during upload and replay. */
int dotr_campaign_dialogue_capture_page(dotr_campaign_dialogue_frame_t *frame,
                                        unsigned message, unsigned *width, unsigned *height);

#endif
