#ifndef DOTR_VIEWER_ROOM_H
#define DOTR_VIEWER_ROOM_H

#include "viewer_slot.h"
#include "dreamcast/native_scene.h"

typedef struct {
    pvr_poly_hdr_t invert, add;
} dotr_viewer_fade_materials_t;

typedef struct {
    struct dotr_viewer_room_state *state;
    uint32_t last_lease;
} dotr_viewer_room_t;

typedef struct {
    const dotr_practice_model_draw_t *const *models;
    uint32_t lease;
    const dotr_viewer_fade_materials_t *materials;
} dotr_viewer_room_view_t;

/* Zero initialize. Drive on the file owner thread outside the queue pump.
 * Release each room view after the corresponding slot 29 bank's last COMPLETE. */
int dotr_viewer_room_begin(dotr_viewer_room_t *room, uint32_t medium, dotr_model_verify_t verify);
int dotr_viewer_room_poll(dotr_viewer_room_t *room, uint32_t medium);
int dotr_viewer_room_acquire(dotr_viewer_room_t *room, uint32_t medium, dotr_viewer_room_view_t *view);
int dotr_viewer_room_release(dotr_viewer_room_t *room, uint32_t lease);
int dotr_viewer_room_close(dotr_viewer_room_t *room);

/* Exclusive, game-thread mode owner. All three objects start zeroed and
 * stay at fixed addresses until close returns 0. Begin only after the
 * previous mode drains. Poll once per update outside SzFile. A poll error
 * other than -EAGAIN requires close; never fall through to packed reads. */
typedef struct {
    dotr_viewer_room_t *room;
    dotr_viewer_slot_t *monster;
    unsigned xax;
    uint32_t medium;
    int failure;
    bool published, closing;
} dotr_viewer_mode_t;

int dotr_viewer_mode_begin(dotr_viewer_mode_t *mode, dotr_viewer_room_t *room,
                           dotr_viewer_slot_t *monster, unsigned xax, uint32_t medium,
                           dotr_model_verify_t verify);
int dotr_viewer_mode_poll(dotr_viewer_mode_t *mode, uint32_t medium);
int dotr_viewer_mode_close(dotr_viewer_mode_t *mode);

/* Once per admitted texture load, not per draw or replay. Paused loads
 * use the original base cell without consuming the counted cycle. */
int dotr_viewer_room_texture_load(dotr_viewer_room_t *room, unsigned slot, unsigned animation,
                                  int paused_or_stoned, unsigned *cell);

/* One zero-initialized bank per in-flight draw. Begin once before applying
 * view 0, using the previous accepted bank's center (if any) and the two
 * admitted texture cells. Record after applying the view. On a short buffer
 * retry record only, without advancing the game or loading textures again.
 * A recorded bank is immutable through replay. Release an unsubmitted bank
 * on abandonment, or a submitted bank only after its final COMPLETE. */
typedef struct {
    dotr_viewer_room_t *room;
    dotr_viewer_slot_t *slot;
    dotr_viewer_room_view_t view;
    const dotr_viewer_assets_t *assets;
    uint32_t monster_lease;
    unsigned cells[2];
    dotr_viewer_frame_t frame;
} dotr_viewer_bank_t;

int dotr_viewer_bank_begin(dotr_viewer_bank_t *bank, dotr_viewer_room_t *room,
                           dotr_viewer_slot_t *slot, unsigned xax, uint32_t medium,
                           const unsigned cells[2], const dotr_viewer_bank_t *previous);
int dotr_viewer_bank_record(dotr_viewer_bank_t *bank, uint32_t medium,
                            const dotr_field_packet_buffer_t lists[3],
                            const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work);
int dotr_viewer_bank_release(dotr_viewer_bank_t *bank);

/* Append the contiguous board run to the ordered translucent list. No
 * prefix is changed and bytes advances only on complete success. */
void dotr_viewer_fade_materials(dotr_viewer_fade_materials_t *out);
int dotr_viewer_append_fades(const dotr_viewer_fade_materials_t *materials,
                             const dotr_model_view_t *view, dotr_viewer_frame_t *frame);
/* As with other worlds, the display owns the returned ticket. Replaying
 * this bank must never re-project a board or move either texture clock. */
int dotr_viewer_bank_submit(const dotr_viewer_bank_t *bank, const dotr_fade_color_t *fades,
                            size_t fade_count, pvr_render_ticket_t *ticket);
#endif
