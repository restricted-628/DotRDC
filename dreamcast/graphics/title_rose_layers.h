#ifndef DOTR_TITLE_ROSE_LAYERS_H
#define DOTR_TITLE_ROSE_LAYERS_H
#include "title_rose_light.h"

typedef struct {
    pvr_txr_surface_t sprites[2];
    pvr_poly_hdr_t composite[2];
    dotr_rose_batch_t batch[2];
    _Alignas(32) uint8_t samples[2048]; /* geometry sector only */
    pvr_render_ticket_t ticket;
    unsigned state, pending, visible, valid, active, alpha;
    bool prepared;
    int failure;
} dotr_rose_layers_t;

/* One drained RGB565, presorted display owner. Zero-initialize before opening,
 * and keep the shared ARGB1555 rose texture alive until close succeeds. */
int dotr_rose_layers_open(dotr_rose_layers_t *owner, const pvr_txr_surface_t *texture);
/* Capture into the game's recorded bank. Its next act can mutate either slot
 * before the bank is presented. No live object or Storage pointer is retained. */
typedef struct {
    dotr_title_rose_camera_t camera;
    dotr_title_rose_input_t slot[2];
    unsigned visible;
} dotr_rose_frame_t;
int dotr_rose_frame_capture(dotr_rose_frame_t *out);
/* Prepare before starting display and poll the same owner on RTT retries. */
int dotr_rose_layers_prepare(dotr_rose_layers_t *owner, const dotr_rose_pair_t *pair,
                            const dotr_rose_frame_t *frame);
int dotr_rose_layers_poll(dotr_rose_layers_t *owner);
int dotr_rose_layers_pin(dotr_rose_layers_t *owner, unsigned menu_alpha);
int dotr_rose_layers_emit(void *owner, unsigned selected);
int dotr_rose_layers_submitted(dotr_rose_layers_t *owner, const pvr_render_ticket_t *display);
int dotr_rose_layers_retire(dotr_rose_layers_t *owner);
int dotr_rose_layers_close(dotr_rose_layers_t *owner);
#endif
