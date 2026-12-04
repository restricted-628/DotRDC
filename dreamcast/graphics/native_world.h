#ifndef DOTR_NATIVE_WORLD_H
#define DOTR_NATIVE_WORLD_H

#include <dc/pvr.h>
#include "dreamcast/native_scene.h"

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
 * drops one lease without submitting work. At most three leases are held:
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
    /* Optional scene/media owner shutdown. Called on the scene thread
     * after every frame lease is released and before pvr_shutdown.
     * Stop admissions and return zero when all backing is retired.
     * Return -EAGAIN to keep the PVR and owner alive for another pump.
     * Other errors stop teardown with the surviving custody intact.
     * It also runs when an installed owner has no recorded frames. */
    int (*close)(void);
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

/* Submit a captured frame prepared for the tile-major profile. The owner
 * supplies 32-byte aligned native TA spans (or empty spans) and retains the
 * associated packet storage and all sampled surfaces. This copies neither
 * the spans nor their payloads. The display admits and retires the ticket. */
int dotr_native_world_submit_spans(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                   const dotr_fade_color_t *fades, size_t fade_count,
                                   pvr_render_ticket_t *ticket);

/* Console-style return: 0 on success, -1 and errno on refusal. The renderer
 * descriptor and all callbacks must remain valid until uninstalled. */
int dotr_native_world_install(const dotr_native_world_renderer_t *renderer);

#endif
