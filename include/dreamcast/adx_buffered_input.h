/* Copyright (C) 2026 Joseph Black */
#ifndef DOTR_ADX_BUFFERED_INPUT_H
#define DOTR_ADX_BUFFERED_INPUT_H

#include <kosdec/adx_stream.h>

struct dotr_adx_input {
    kosdec_adx_read_at fetch;
    void *context;
    uint8_t *window;
    size_t capacity, ready;
    uint32_t extent, generation, first, requested;
    enum kosdec_adx_input_status terminal;
    bool pending;
};

/* The game binds this before scheduling the first decoder slice. The supplied
 * window, fetch context and record stay live through worker retirement. */
int dotr_adx_input_init(struct dotr_adx_input *, uint32_t generation, uint32_t extent,
                        uint8_t *window, size_t capacity, kosdec_adx_read_at fetch, void *context);

/* Worker callback. A miss records an offset and returns WAIT without I/O. */
struct kosdec_adx_input_result dotr_adx_input_read(void *context, uint32_t offset,
                                                   uint8_t *dst, size_t capacity);

/* Game thread only, between completed slices of the matching binding.
 * 1 supplies a reply, 0 means no work or the provider is still waiting.
 * A stale generation fails with ESTALE before issuing its read. */
int dotr_adx_input_refill(struct dotr_adx_input *, uint32_t generation);

#endif
