#ifndef DOTR_NATIVE_WORLD_H
#define DOTR_NATIVE_WORLD_H

#include <dc/pvr.h>
#include "dreamcast/native_scene.h"

/* One replayable game frame and its unpublished successor. */
enum { DOTR_FLIP_WORLD_BANKS = 2 };

/* One Graphics owner, installed before the display opens. Only claim modes
 * for which capture supplies the complete visible scene. The display calls
 * capture on the scene thread after applying the game's view and clearing
 * the old text requests. Capture returns 0 and one immutable frame lease,
 * or a negative errno with no ownership transfer. It cannot enqueue PVR work.
 *
 * Submit consumes neither the lease nor the fades. It emits and finishes
 * the display scene with the supplied fades after the scene layers, returns
 * 0 and its display ticket, or a negative errno on failure. It does not
 * wait or change the PVR configuration. It may run again for the same frame
 * if the game asks to present that bank again. It may not retain the fade array.
 *
 * Frame leases retain the packet storage and every sampled binding, including
 * its texture address generation, through replay and the last render. Release
 * drops one lease without submitting work. The explicit submit-ahead
 * operation below can end CPU packet replay early, never texture custody.
 * At most three leases are held:
 * two replayable display banks and the next capture.
 */
typedef struct {
    bool (*accepts)(int mode);
    int (*capture)(int mode, const void **frame);
    int (*submit)(const void *frame, const dotr_fade_color_t *fades, size_t fade_count,
                  pvr_render_ticket_t *ticket);
    void (*release)(const void *frame);
    /* Reserve the mixed-sort, four-pass profile for this display lifetime. */
    bool tile_major;
    /* The game advances bank parity on successful flip. Release the old
     * frame at that point, after DISPLAYED, rather than one flip later.
     * Direct presentations can still replay until that commit. */
    bool retire_on_flip;
    /* Optional scene/media owner shutdown. Called on the scene thread
     * after every frame lease is released and before pvr_shutdown.
     * Stop admissions and return zero when all backing is retired.
     * Return -EAGAIN to keep the PVR and owner alive for another pump.
     * Other errors stop teardown with the surviving custody intact.
     * It also runs when an installed owner has no recorded frames. */
    int (*close)(void);
    int (*reopen)(void); /* Re-register the owner after a movie PVR handoff. */
    /* Optional preparation of the next private frame, before capture.
     * The applied game view and one authored actor update belong to this
     * frame. Retain the snapshot across -EAGAIN (media still pending) or
     * -EINPROGRESS (only a submitted render is outstanding). Display pumps
     * SzFile and yields between retries without another game act, new view
     * or capture call. Return zero after media and upload retirement, or a
     * terminal negative errno. A retry must progress through the file pump
     * or a device already submitted, independently of this frame's flip.
     * No bank, fades or display ticket exists until capture succeeds. */
    int (*prepare)(int mode);
    /* Full-scene TA vertex allocation per device bank, including pass and
     * list overhead. Zero retains the selected SDK's default. */
    int vertex_buffer_bytes;
    /* Once per new world frame, before applying the game view. Never called
     * on prepare retries or display replay. A failure stops this draw. */
    int (*before_view)(int mode);
    /* Only a complete mode-6 renderer with a resumable deck may opt in. */
    struct dotr_viewer_host *viewer;
    /* Non-world presentation can overwrite the CLUT even without producing
     * a ticket. Forget cached colors only; never touch the device here. */
    void (*invalidate_palette)(void);
} dotr_native_world_renderer_t;

enum dotr_world_list {
    DOTR_WORLD_OPAQUE,
    DOTR_WORLD_CUTOUT,
    DOTR_WORLD_ORDERED_FIELD,
    DOTR_WORLD_SORTED_WORLD,
    DOTR_WORLD_ORDERED_UI,
    DOTR_WORLD_LIST_COUNT
};

typedef struct {
    const void *packets;
    size_t bytes;
} dotr_world_span_t;

typedef struct {
    /* Previous displayed image inserted between effects and field cards.
     * Zero level disables it; offset zero is a valid insertion point. */
    size_t offset;
    unsigned level;
    /* Optional tinted feedback, in pixels of the prior 640x448 viewport. */
    uint32_t argb;
    float rect[4];
} dotr_field_history_t;

/* A cursor move pulls one cell to the front and returns the old one to
 * terrain order: two singles and at most three uninterrupted ranges. */
typedef struct {
    size_t offset[2], bytes[2]; /* opaque, cutout */
} dotr_board_run_t;

typedef struct {
    dotr_world_span_t opaque, cutout;
    dotr_field_history_t history;
    /* Submit the final ui_insert_bytes at this earlier packet boundary.
     * Offsets stay valid when the replay bank relocates. Zero disables. */
    size_t ui_insert_at, ui_insert_bytes;
    unsigned run_count;
    dotr_board_run_t runs[5];
#ifdef DOTR_BOARD_SHADOWS
    size_t modifier_bytes; /* Tail of dynamic opaque span, included in replay and TA budgets. */
#endif
} dotr_world_base_t;

/* Submit a captured frame prepared for the tile-major profile. The owner
 * supplies 32-byte aligned native TA spans (or empty spans) and retains the
 * associated packet storage and all sampled surfaces. This copies neither
 * the spans nor their payloads. The display admits and retires the ticket. */
int dotr_native_world_submit_spans(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                   const dotr_fade_color_t *fades, size_t fade_count,
                                   pvr_render_ticket_t *ticket);

/* Mask the rows outside the centered 640-by-448 game viewport. */
int dotr_native_world_submit_letterboxed(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                         const dotr_fade_color_t *fades, size_t fade_count,
                                         pvr_render_ticket_t *ticket);

/* As above, with the authored 0..6 display-feedback level. Sample the
 * preceding displayed frame of the installed owner before applying fades. */
int dotr_native_world_submit_history(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                     const dotr_fade_color_t *fades, size_t fade_count,
                                     unsigned blur_level, pvr_render_ticket_t *ticket);

/* Submit a shared opaque/cutout prefix before each corresponding frame span.
 * The same frame lease keeps the prefix bytes and texture bindings alive. */
int dotr_native_world_submit_base(const dotr_world_base_t *base,
                                  const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                  const dotr_fade_color_t *fades, size_t fade_count,
                                  unsigned blur_level, pvr_render_ticket_t *ticket);

/* Read the exact preceding display submission for offscreen preparation.
 * A zero id means the display has not submitted a tracked render yet.
 * This copies the ticket and does not change display or render custody. */
int dotr_native_world_preceding_ticket(pvr_render_ticket_t *ticket);

/* During prepare only, for retire-on-flip frames whose submit consumes
 * all CPU spans synchronously. 1: the exact preceding bank was submitted;
 * its packets can be reused, but its lease stays live through DISPLAYED.
 * 0: no overlap, preserve replay. Negative: stop, retaining the old bank. */
int dotr_native_world_submit_ahead(const void *frame);

/* During submit only: no other presentation owner has had access to the
 * palette since this renderer's last tracked submission. The renderer must
 * still validate its own leases and any overlapping writes within the world. */
bool dotr_native_world_palette_retained(void);

/* Console-style return: 0 on success, -1 and errno on refusal. The renderer
 * descriptor and all callbacks must remain valid until uninstalled. */
int dotr_native_world_install(const dotr_native_world_renderer_t *renderer);

/* At an authored black transition, retire the outgoing display ticket and
 * discard its replay banks before closing the owner. Retry -EAGAIN while the
 * outgoing owner drains. The PVR and its fixed layout stay live. */
int dotr_native_world_switch(const dotr_native_world_renderer_t *renderer);

/* Same-owner board/arena handoff at full black. Poll the last COMPLETE
 * before dropping replay banks. Neither the renderer nor its assets close. */
int dotr_native_world_drain(const dotr_native_world_renderer_t *renderer);

#endif
