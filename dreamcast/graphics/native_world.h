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
} dotr_native_world_renderer_t;

/* Console-style return: 0 on success, -1 and errno on refusal. The renderer
 * descriptor and all callbacks must remain valid until uninstalled. */
int dotr_native_world_install(const dotr_native_world_renderer_t *renderer);

#endif
