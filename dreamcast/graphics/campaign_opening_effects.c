#include "campaign_opening_effects.h"
#include "dreamcast/campaign_effect_draw.h"

#include <errno.h>
#include <string.h>

typedef struct {
    const dotr_campaign_opening_view_t *assets;
    dotr_field_packet_buffer_t ordered;
    union {
        dotr_campaign_spark_capture_t sparks;
        dotr_campaign_ribbon_capture_t ribbon;
    } capture;
    float origin_x, origin_y;
    unsigned samples;
} opening_effects_t;

static int before(void *context, unsigned slot, unsigned card) {
    (void)slot;
    opening_effects_t *effects = context;
    uint8_t *next = (uint8_t *)effects->ordered.packets + effects->ordered.bytes;
    size_t remaining = effects->ordered.capacity - effects->ordered.bytes;
    switch(card) {
    case 400:
        return dotr_campaign_spark_capture_begin(&effects->capture.sparks,
            effects->assets->sparks, next, remaining);
    case 401:
        return dotr_campaign_ribbon_begin(&effects->capture.ribbon,
            effects->assets->ribbon, next, remaining, effects->origin_x, effects->origin_y);
    default:
        return -ENOTSUP;
    }
}

static int after(void *context, unsigned slot, unsigned card, int invocation) {
    (void)slot;
    opening_effects_t *effects = context;
    dotr_world_span_t span;
    int status;
    unsigned sampled;
    switch(card) {
    case 400:
        status = dotr_campaign_spark_capture_finish(&effects->capture.sparks, &span);
        sampled = DOTR_OPENING_SAMPLES_SPARKS;
        break;
    case 401:
        status = dotr_campaign_ribbon_finish(&effects->capture.ribbon, &span);
        sampled = DOTR_OPENING_SAMPLES_RIBBON;
        break;
    default:
        return -ENOTSUP;
    }
    if(invocation < 0)
        return invocation;
    if(status < 0 || !span.bytes)
        return status;
    /* C400 builds backwards inside the tail to preserve its OT order.
     * Slide its final span down without requiring separate scratch. */
    uint8_t *next = (uint8_t *)effects->ordered.packets + effects->ordered.bytes;
    if(span.packets != next)
        memmove(next, span.packets, span.bytes);
    effects->ordered.bytes += span.bytes;
    effects->samples |= sampled;
    return 0;
}

int dotr_campaign_opening_effects(const dotr_campaign_opening_view_t *assets,
    float gs_origin_x, float gs_origin_y, dotr_field_packet_buffer_t *ordered, unsigned *samples) {
    if(!assets || !ordered || !samples || !ordered->packets ||
       ((uintptr_t)ordered->packets | ordered->capacity | ordered->bytes) & 31u ||
       ordered->bytes > ordered->capacity)
        return -EINVAL;
    opening_effects_t effects = {
        .assets = assets, .ordered = *ordered, .origin_x = gs_origin_x, .origin_y = gs_origin_y,
    };
    const dotr_campaign_effect_capture_t scope = {.before = before, .after = after, .context = &effects};
    int status = dotr_campaign_effects_draw(&scope);
    if(status < 0)
        return status;
    ordered->bytes = effects.ordered.bytes;
    *samples = effects.samples;
    return 0;
}
