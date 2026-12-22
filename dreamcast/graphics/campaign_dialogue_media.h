#ifndef DOTR_CAMPAIGN_DIALOGUE_MEDIA_H
#define DOTR_CAMPAIGN_DIALOGUE_MEDIA_H

#include "vram_read.h"

#include "dreamcast/campaign_dialogue.h"
#include "model_range.h"
#include "retained_field.h"

enum { DOTR_CAMPAIGN_DIALOGUE_PACKETS = (1 + 3 * 4) * 32 };

struct dotr_campaign_dialogue_state;
typedef struct {
    struct dotr_campaign_dialogue_state *state;
    uint32_t last_lease;
} dotr_campaign_dialogue_media_t;

/* One immutable PAL4 font for dialogue, captions and speaker labels.
 * The caller keeps the bank and colors live until all three retire. */
typedef struct {
    const uint32_t *colors;
    unsigned bank;
    bool active;
} dotr_campaign_font_t;
int dotr_campaign_font_activate(dotr_campaign_font_t *font);

/* The choice owner supplies the font. Scratch is for live name rasterization. */
int dotr_campaign_dialogue_begin(dotr_campaign_dialogue_media_t *owner, uint32_t medium,
    dotr_campaign_font_t *font, void *scratch, size_t capacity, dotr_model_verify_t verify);

/* Prepare the captured page while the normal game thread pumps SzFile.
 * Retry -EAGAIN using the same captured frame. Keep a nonzero output lease
 * through replay and exact render retirement. Empty frames yield zero. */
int dotr_campaign_dialogue_acquire(dotr_campaign_dialogue_media_t *owner, uint32_t medium,
    const dotr_campaign_dialogue_frame_t *frame, uint32_t *lease);
int dotr_campaign_dialogue_append(const dotr_campaign_dialogue_media_t *owner,
    uint32_t lease, const dotr_campaign_dialogue_frame_t *frame, dotr_field_packet_buffer_t *ordered);
int dotr_campaign_dialogue_activate(const dotr_campaign_dialogue_media_t *owner, uint32_t lease);
int dotr_campaign_dialogue_release(dotr_campaign_dialogue_media_t *owner, uint32_t lease);

/* Retry -EAGAIN with all backing live until outstanding reads and leases retire. */
int dotr_campaign_dialogue_close(dotr_campaign_dialogue_media_t *owner);

typedef struct {
    unsigned width, height, text_width, text_height;
} dotr_campaign_label_shape_t;

/* Choice captions use the dialogue palette. The caller owns the direct
 * reader and retains the surface and any sector padding through last use. */
int dotr_campaign_label_shape(unsigned message, dotr_campaign_label_shape_t *shape);
int dotr_campaign_label_read(dotr_vram_read_t *read, unsigned message,
                             pvr_txr_surface_t *surface, pvr_ptr_t *backing);

#endif
