#ifndef DOTR_GRAPHICS_GALLERY_TEXTURE_H
#define DOTR_GRAPHICS_GALLERY_TEXTURE_H

#include <dc/pvr.h>
#include "../storage/vram_read.h"

/* Serialized display-owner context. Zero initialize, and keep at its address
 * through close. Only the prepared NTSC-U picture pack uses this cache. */
enum { DOTR_PICTURE_SLOTS = 3, DOTR_PICTURE_MAX_SLOTS = 4, DOTR_PICTURE_BYTES = 18432, DOTR_PICTURE_COUNT = 871 };

typedef struct {
    unsigned row;
    uint64_t session;
    pvr_txr_residency_handle_t handle;
} dotr_picture_binding_t;

typedef struct {
    pvr_txr_residency_t cache;
    pvr_txr_residency_slot_t slots[DOTR_PICTURE_MAX_SLOTS];
    pvr_txr_surface_t surfaces[DOTR_PICTURE_MAX_SLOTS];
    dotr_picture_binding_t held[DOTR_PICTURE_MAX_SLOTS];
    dotr_picture_binding_t pending;
    dotr_vram_read_t read;
    unsigned count, state;
    uint64_t session;
    pvr_render_ticket_t ticket;
} dotr_picture_frame_t;

int dotr_picture_open(dotr_picture_frame_t *frame);
/* Choose the whole scene's working set at entry. Deck detail can remain
 * visible behind all three reincarnation rewards in the same frame. */
int dotr_picture_open_count(dotr_picture_frame_t *frame, unsigned capacity);
/* On ENOENT acquire the same row from the prepared file, call upload, then
 * release its live Storage lease on return, including errors. */
int dotr_picture_acquire(dotr_picture_frame_t *frame, unsigned row,
                         dotr_picture_binding_t *binding);
int dotr_picture_upload(dotr_picture_frame_t *frame, unsigned row,
                        const void *aligned_source, size_t bytes,
                        dotr_picture_binding_t *binding);
/* Deck art is already hardware VQ. Retry the same row on -EAGAIN; on
 * shutdown drain its writer before discarding any prepared frame pins.
 * Unlike the PVR wrappers these return negative errno directly. */
int dotr_picture_read(dotr_picture_frame_t *frame, unsigned row,
                      const uint32_t *checksums, dotr_picture_binding_t *binding);
int dotr_picture_cancel(dotr_picture_frame_t *frame);
/* The display owner may discard prepared pins until it begins the scene.
 * Begin only after pvr_wait_ready. It owns the sole PVR scene and list calls. */
int dotr_picture_discard(dotr_picture_frame_t *frame);
/* Retained UI only: hold all pins until matching completion and last replay.
 * The display, not this cache, owns begin/finish in that case. */
const pvr_txr_surface_t *dotr_picture_prepared(const dotr_picture_frame_t *frame,
                                               dotr_picture_binding_t binding);
int dotr_picture_begin(dotr_picture_frame_t *frame);
const pvr_txr_surface_t *dotr_picture_surface(const dotr_picture_frame_t *frame,
                                              dotr_picture_binding_t binding);
/* Finish all lists before finish. A failed tracked submit leaves pins held.
 * The display owner keeps its returned ticket for the separate DISPLAYED gate. */
int dotr_picture_finish(dotr_picture_frame_t *frame, pvr_render_ticket_t *ticket);
int dotr_picture_retire(dotr_picture_frame_t *frame);
int dotr_picture_close(dotr_picture_frame_t *frame);

#endif
