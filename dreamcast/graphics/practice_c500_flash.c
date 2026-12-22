#include "practice_c500_flash.h"
#include "dreamcast/c500_draw.h"

#include <errno.h>
#include <math.h>
#include <sh4zam/shz_scalar.h>

static dotr_practice_c500_flash_t *active;

int dotr_practice_c500_flash_begin(dotr_practice_c500_flash_t *capture,
                                  const sh4der_kos_overlay_t *materials,
                                  dotr_field_packet_buffer_t *ordered,
                                  float origin_x, float origin_y, const float viewport[4]) {
    if(!capture || !materials || !ordered || !ordered->packets || !viewport ||
       ordered->bytes > ordered->capacity || (((uintptr_t)ordered->packets | ordered->bytes) & 31u) ||
       !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    for(unsigned i = 0; i < 4; ++i)
        if(!isfinite(viewport[i]))
            return -EINVAL;
    if(viewport[0] >= viewport[2] || viewport[1] >= viewport[3])
        return -EINVAL;

    /* C500 emits a constant GS 12.4 rectangle with test depth 0xffffff. */
    const float left = shz_fmaxf(1536.0f - origin_x, viewport[0]);
    const float top = shz_fmaxf(1792.0f - origin_y, viewport[1]);
    const float right = shz_fminf(2560.0f - origin_x, viewport[2]);
    const float bottom = shz_fminf(2304.0f - origin_y, viewport[3]);
    *capture = (dotr_practice_c500_flash_t){
        .materials = materials, .span = ordered, .rect = {left, top, right - left, bottom - top},
        .original_bytes = ordered->bytes, .bytes = ordered->bytes,
    };
    active = capture;
    return 0;
}

static unsigned scale_add(unsigned color, unsigned alpha) {
    unsigned value = color * alpha / 128;
    return value > 255 ? 255 : value;
}

void dotr_practice_c500_flash(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
    dotr_practice_c500_flash_t *capture = active;
    if(!capture || capture->error || !alpha || capture->rect[2] <= 0 || capture->rect[3] <= 0)
        return;
    if(sizeof(sh4der_kos_screen_packet_t) > capture->span->capacity - capture->bytes) {
        capture->error = -ENOSPC;
        return;
    }
    const uint32_t color = 0xff000000u | scale_add(red, alpha) << 16 |
                           scale_add(green, alpha) << 8 | scale_add(blue, alpha);
    void *packet = (uint8_t *)capture->span->packets + capture->bytes;
    if(sh4der_kos_overlay_quad(capture->materials, SH4DER_KOS_OVERLAY_ADD, capture->rect,
                               0xffffff * 0x1p-24f, color, packet) < 0) {
        capture->error = errno ? -errno : -EIO;
        return;
    }
    capture->bytes += sizeof(sh4der_kos_screen_packet_t);
}

int dotr_practice_c500_flash_finish(dotr_practice_c500_flash_t *capture, int invocation) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    if(invocation < 0)
        return invocation;
    if(capture->error)
        return capture->error;
    if(capture->span->bytes != capture->original_bytes)
        return -ESTALE;
    capture->span->bytes = capture->bytes;
    return 0;
}
