#include "practice_c513.h"

#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_practice_c513_t *active;

void dotr_practice_c513_begin(dotr_practice_c513_t *out, dotr_field_packet_buffer_t *span,
                              float x, float y) {
    out->span = span;
    out->start = span->bytes;
    out->x = x;
    out->y = y;
    out->count = 0;
    out->status = 0;
}

int dotr_practice_c513_open(dotr_practice_c513_t *out) {
    if(active)
        return -EBUSY;
    if(out->status)
        return out->status;
    if(out->span->bytes != out->start)
        return -ESTALE;
    active = out;
    return 0;
}

int dotr_practice_c513_close(dotr_practice_c513_t *out, int invocation) {
    if(out != active)
        return -ESTALE;
    active = NULL;
    return invocation < 0 ? invocation : out->status;
}

static const enum dotr_c604_glow_kind views[] = {
    [DOTR_C513_SPARK] = DOTR_C604_QUAD_SPARK,
    [DOTR_C513_RING] = DOTR_C604_QUAD_RING,
    [DOTR_C513_RADIAL0] = DOTR_C604_QUAD_RADIAL0,
    [DOTR_C513_RADIAL1] = DOTR_C604_QUAD_RADIAL1,
    [DOTR_C513_ROTATED] = DOTR_C604_QUAD_ROTATED,
};
enum { QUAD_BYTES = 4 * sizeof(pvr_vertex_t), LAST_OT_KEY = (1u << 12) - 2 };

void dotr_practice_c513_quad(enum dotr_c513_material material, const dotr_c513_quad_t *quad) {
    dotr_practice_c513_t *out = active;
    if(!out || out->status)
        return;
    if(!quad || quad->gain > 128 || (unsigned)material >= sizeof(views) / sizeof(views[0])) {
        out->status = -ENOTSUP;
        return;
    }
    if(!quad->gain)
        return;
    const size_t bytes = out->start + (out->count + 1) * QUAD_BYTES;
    if(out->count == DOTR_C513_BATCH_QUADS || bytes > out->span->capacity) {
        out->status = -ENOSPC;
        return;
    }
    const float *w = NULL;
    if(material == DOTR_C513_SPARK) {
        for(unsigned j = 0; j < 4; ++j) {
            if(!(quad->view_w[j] > 0.0f) || !isfinite(quad->view_w[j])) {
                out->status = -ERANGE;
                return;
            }
        }
        w = quad->view_w;
    }
    const unsigned index = out->count++;
    const unsigned key = quad->order_key;
    out->keys[index] = key > LAST_OT_KEY ? LAST_OT_KEY : key;
    out->kinds[index] = views[material];
    const dotr_c604_spark_t projected = {
        .x = {quad->x[0], quad->x[1], quad->x[2], quad->x[3]},
        .y = {quad->y[0], quad->y[1], quad->y[2], quad->y[3]},
        .gain = quad->gain,
    };
    dotr_practice_glow_vertices((void *)((uint8_t *)out->span->packets + bytes - QUAD_BYTES),
                                  views[material], &projected, w, out->x, out->y);
}

static void replay_order(const dotr_practice_c513_t *out, uint16_t *order) {
    /* Equal keys replay last inserted first. Most keys are zero.
     * Insert earlier draws while walking backwards so equal keys stay put. */
    for(unsigned i = out->count, used = 0; i; ++used) {
        const unsigned draw = --i;
        unsigned j = used;
        for(; j && out->keys[order[j - 1]] < out->keys[draw]; --j)
            order[j] = order[j - 1];
        order[j] = draw;
    }
}

static void permute_quads(uint8_t *base, uint16_t *order, unsigned count) {
    uint8_t saved[QUAD_BYTES];
    for(unsigned i = 0; i < count; ++i) {
        if(order[i] == i)
            continue;
        memcpy(saved, base + i * QUAD_BYTES, QUAD_BYTES);
        unsigned j = i;
        while(order[j] != i) {
            const unsigned source = order[j];
            memcpy(base + j * QUAD_BYTES, base + source * QUAD_BYTES, QUAD_BYTES);
            order[j] = j;
            j = source;
        }
        memcpy(base + j * QUAD_BYTES, saved, QUAD_BYTES);
        order[j] = j;
    }
}

int dotr_practice_c513_finish(dotr_practice_c513_t *out,
                               const pvr_poly_hdr_t materials[DOTR_C604_QUAD_COUNT],
                               const pvr_poly_hdr_t *spark) {
    if(active || out->span->bytes != out->start)
        return -ESTALE;
    if(out->status || !out->count)
        return out->status;

    uint16_t order[DOTR_C513_BATCH_QUADS];
    uint8_t kinds[DOTR_C513_BATCH_QUADS];
    replay_order(out, order);
    unsigned runs = 0;
    for(unsigned i = 0; i < out->count; ++i) {
        kinds[i] = out->kinds[order[i]];
        runs += !i || kinds[i] != kinds[i - 1];
    }

    const size_t end = out->start + out->count * QUAD_BYTES + runs * sizeof(pvr_poly_hdr_t);
    if(end > out->span->capacity)
        return -ENOSPC;
    uint8_t *base = (uint8_t *)out->span->packets + out->start;
    permute_quads(base, order, out->count);
    uint8_t *next = (uint8_t *)out->span->packets + end;
    for(unsigned i = out->count; i; --i) {
        const unsigned entry = i - 1;
        next -= QUAD_BYTES;
        memmove(next, base + entry * QUAD_BYTES, QUAD_BYTES);
        if(!entry || kinds[entry - 1] != kinds[entry]) {
            next -= sizeof(pvr_poly_hdr_t);
            const pvr_poly_hdr_t *material = kinds[entry] == DOTR_C604_QUAD_SPARK ? spark : &materials[kinds[entry]];
            memcpy(next, material, sizeof(*material));
        }
    }
    out->span->bytes = end;
    return 0;
}
