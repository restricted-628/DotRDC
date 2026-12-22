#include "common.h"
#include "dreamcast/battle_flare.h"
#include <errno.h>

/* Afx04's shared work layout. AdjustPoint can write the fourth lane too. */
typedef struct {
    uint8_t life, delay, span, step, flags, anchor, ref, pad;
    uint8_t scale, blend, mask, length;
    int32_t unit;
    uint8_t b2, g2, r2, a2, b, g, r, a;
    float position[4], velocity[4];
} emitter_t;

_Static_assert(sizeof(emitter_t) == 0x38 && offsetof(emitter_t, position) == 0x18,
               "Afx04 emitter layout");
static dotr_flare_capture_t *active;
enum { FLARE_IDLE, FLARE_DRAWING, FLARE_DRAWN };

void dotr_flare_ring(const dotr_flare_fan_t *fan, unsigned ring,
                     dotr_flare_point_t rim[8]) {
    /* The loop is bounded by the fan's byte-sized ring count. Avoid
     * switching FPSCR precision for an unsigned-word conversion. */
    const float h = 0.5f * (int)ring * fan->scale;
    /* Quantize before removing the original viewport bias. In particular
     * truncating the negative top offset directly is one subpixel off. */
    const int left = (int)(27648 - 16.0f * h) - 27648;
    const int right = (int)(37888 + 16.0f * h) - 27648;
    const int top = (int)(29184 - 11.2f * h) - 29184;
    const int bottom = (int)(36352 + 11.2f * h) - 29184;
    const int x = fan->x, y = fan->y;
    rim[0] = (dotr_flare_point_t){left, y, 0, y};
    rim[1] = (dotr_flare_point_t){left, top, 0, 0};
    rim[2] = (dotr_flare_point_t){x, top, x, 0};
    rim[3] = (dotr_flare_point_t){right, top, 10240, 0};
    rim[4] = (dotr_flare_point_t){right, y, 10240, y};
    rim[5] = (dotr_flare_point_t){right, bottom, 10240, 7168};
    rim[6] = (dotr_flare_point_t){x, bottom, x, 7168};
    rim[7] = (dotr_flare_point_t){left, bottom, 0, 7168};
}

int dotr_flare_begin(dotr_flare_capture_t *frame, dotr_flare_fan_t *fans, size_t capacity,
                     const dotr_model_shot_sink_t *sink) {
    if(active)
        return -EBUSY;
    if(!frame || !sink || !sink->record || (!fans && capacity))
        return -EINVAL;
    *frame = (dotr_flare_capture_t){.sink = *sink, .fans = fans, .capacity = capacity};
    int status = dotr_model_shots_begin(&frame->sink);
    if(!status)
        active = frame;
    return status;
}

static int project(emitter_t *e, dotr_flare_fan_t *fan) {
    _Alignas(16) float matrix[16], rotation[16];
    RhView_GetWorldScreenMatrix(matrix);
    const Vec4f *eye = SzView_GetSP(0);
    float direction[4] = {eye->x - e->position[0], eye->y - e->position[1],
                          eye->z - e->position[2], 0};
    ShFx_Vec2Mat(direction, rotation);
    float offset[4] = {0, (e->flags & 1) ? -5.0f : 5.0f, 0, 0};
    float point[4];
    RhGeom_MulMatrixVector(point, rotation, offset);
    for(int i = 0; i < 3; ++i)
        point[i] += e->position[i];

    /* The displaced point supplies depth; the anchor supplies screen XY.
     * The triangles are immediate inside the one key-zero anchor, not
     * separately depth-sorted. */
    struct { uint16_t x, y; uint32_t z; } front = {0}, center = {0};
    if(!Ex3d_RotTransPers(point, matrix, &front, NULL) ||
       !Ex3d_RotTransPers(e->position, matrix, &center, NULL) ||
       !ShFx_isClipSC(&center))
        return 0;
    int rings = e->span - e->life + 1;
    if(rings > e->length) rings = e->length;
    if(rings > e->life) rings = e->life;
    *fan = (dotr_flare_fan_t){
        .x = center.x - 27648, .y = center.y - 29184,
        .depth = e->flags & 0x80 ? 0xffffff : front.z & 0xffffff,
        .center = {e->r2, e->g2, e->b2, e->life < 8 ? (e->a2 >> 3) * e->life : e->a2},
        .rim = {e->r, e->g, e->b, e->life < 8 ? (e->a >> 3) * e->life : e->a},
        .mask = e->mask, .rings = rings > 0 ? rings : 0, .scale = e->scale, .blend = e->blend,
    };
    return 1;
}

int dotr_battle_flare_draw(void *emitters, int count) {
    dotr_flare_capture_t *frame = active;
    if(!frame)
        return -ENOTSUP;
    if(frame->phase != FLARE_IDLE)
        return frame->error = -EALREADY;
    frame->phase = FLARE_DRAWING;
    if(count > 0 && !emitters) {
        frame->phase = FLARE_DRAWN;
        return frame->error = -EINVAL;
    }

    for(int i = 0; i < count; ++i) {
        uint8_t *work = (uint8_t *)emitters + i * sizeof(emitter_t);
        if(!ShFx_isTimer(work))
            continue;
        emitter_t e;
        __builtin_memcpy(&e, work, sizeof(e));
        for(int j = 0; j < 3; ++j)
            e.position[j] += e.velocity[j];
        ShFx_AdjustPoint(&e, e.position);
        __builtin_memcpy(work + offsetof(emitter_t, position), e.position, sizeof(e.position));
        dotr_flare_fan_t fan;
        if(!project(&e, &fan) || frame->error)
            continue;
        /* Take exactly one image of the first visible unit even when this
         * emitter has an empty mask or just reached the end of its timer. */
        if(!frame->key.serial && !SzEffect_ModelShotTexture2(e.unit, 0, (s32)&frame->key,
                                                            (s32)&frame->key.filter)) {
            frame->error = -ENODATA;
            continue;
        }
        if(fan.rings && fan.mask) {
            if(frame->count == frame->capacity)
                frame->error = -ENOSPC;
            else
                frame->fans[frame->count++] = fan;
        }
    }
    frame->phase = FLARE_DRAWN;
    return 1;
}

int dotr_flare_finish(dotr_flare_capture_t *frame, int invocation) {
    if(!frame || frame != active)
        return -ESTALE;
    if(frame->phase == FLARE_DRAWING)
        return -EBUSY;
    const int status = dotr_model_shots_end(&frame->sink);
    active = NULL;
    frame->sink = (dotr_model_shot_sink_t){0};
    if(invocation < 0 || status || frame->error) {
        frame->count = 0;
        frame->error = invocation < 0 ? invocation : status ? status : frame->error;
    }
    return frame->error;
}
