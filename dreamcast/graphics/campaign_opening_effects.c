#include "campaign_opening_effects.h"
#include "effect_packet_move.h"
#include "dreamcast/campaign_effect_draw.h"

#include <errno.h>
#include <string.h>

typedef struct {
    const dotr_campaign_opening_view_t *assets;
    dotr_field_packet_buffer_t ordered;
    void *base;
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
    /* A second same-frame effect needs the unused space in front of a
     * backwards-built span. Restore the prefix only on that path. */
    if(effects->ordered.packets != effects->base) {
        effects->ordered.capacity += (uint8_t *)effects->ordered.packets - (uint8_t *)effects->base;
        dotr_packet_move(effects->base, effects->ordered.packets, effects->ordered.bytes);
        effects->ordered.packets = effects->base;
    }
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
    /* Move the smaller side of the gap. During narration this moves
     * only the curtain in front of C400 instead of copying every spark.
     * The end of the allocation remains the following UI bank's start. */
    uint8_t *next = (uint8_t *)effects->ordered.packets + effects->ordered.bytes;
    if(span.packets != next) {
        if(effects->ordered.bytes < span.bytes) {
            size_t gap = (const uint8_t *)span.packets - next;
            uint8_t *start = (uint8_t *)effects->ordered.packets + gap;
            dotr_packet_move(start, effects->ordered.packets, effects->ordered.bytes);
            effects->ordered.packets = start;
            effects->ordered.capacity -= gap;
        } else
            dotr_packet_move(next, span.packets, span.bytes);
    }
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
        .assets = assets, .ordered = *ordered, .base = ordered->packets,
        .origin_x = gs_origin_x, .origin_y = gs_origin_y,
    };
    const dotr_campaign_effect_capture_t scope = {.before = before, .after = after, .context = &effects};
    int status = dotr_campaign_effects_draw(&scope);
    if(status < 0)
        return status;
    *ordered = effects.ordered;
    *samples = effects.samples;
    return 0;
}
