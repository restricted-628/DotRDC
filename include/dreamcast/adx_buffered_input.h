/* Copyright (C) 2026 Joseph Black */
#ifndef DOTR_ADX_BUFFERED_INPUT_H
#define DOTR_ADX_BUFFERED_INPUT_H

#include <kosdec/adx_stream.h>

typedef struct kosdec_adx_input_result (*dotr_adx_window_fn)(
    void *context, uint32_t offset, const uint8_t **view);

struct dotr_adx_input {
    dotr_adx_window_fn fetch;
    void *context;
    const uint8_t *window;
    size_t ready;
    uint32_t extent, generation, first, requested;
    enum kosdec_adx_input_status terminal;
    bool pending;
};

/* Bind before scheduling the first decoder slice. The owner keeps each view
 * immutable until the next refill or retirement of the matching worker. */
int dotr_adx_input_init(struct dotr_adx_input *, uint32_t generation, uint32_t extent,
                        dotr_adx_window_fn fetch, void *context);

/* Worker callback. A miss records an offset and returns WAIT without I/O. */
struct kosdec_adx_input_result dotr_adx_input_read(void *context, uint32_t offset,
                                                   uint8_t *dst, size_t capacity);

/* Producer only, between decoder slices of the matching binding.
 * 1 supplies a reply, 0 means no work or the provider is still waiting.
 * A stale generation fails with ESTALE before issuing its read. */
int dotr_adx_input_refill(struct dotr_adx_input *, uint32_t generation);

#endif
