/* Copyright (C) 2026 Joseph Black */
#include "adx_buffered_input.h"

#include <errno.h>
#include <string.h>

int dotr_adx_input_init(struct dotr_adx_input *in, uint32_t generation, uint32_t extent,
                        uint8_t *window, size_t capacity, kosdec_adx_read_at fetch, void *context) {
    if(!in || !generation || !extent || !window || !capacity || !fetch) {
        errno = EINVAL;
        return -1;
    }
    *in = (struct dotr_adx_input){
        .fetch=fetch,.context=context,.window=window,.capacity=capacity,
        .extent=extent,.generation=generation,.terminal=KOSDEC_ADX_INPUT_WAIT
    };
    return 0;
}

struct kosdec_adx_input_result dotr_adx_input_read(void *context, uint32_t offset,
                                                   uint8_t *dst, size_t capacity) {
    struct dotr_adx_input *in = context;
    if(!in || !in->generation || !dst || !capacity)
        return (struct kosdec_adx_input_result){KOSDEC_ADX_INPUT_ERROR,0};
    if(offset >= in->extent)
        return (struct kosdec_adx_input_result){KOSDEC_ADX_INPUT_END,0};

    if(offset >= in->first && offset - in->first < in->ready) {
        size_t start = offset - in->first;
        size_t bytes = in->ready - start;
        if(bytes > capacity)
            bytes = capacity;
        memcpy(dst,in->window + start,bytes);
        return (struct kosdec_adx_input_result){KOSDEC_ADX_INPUT_DATA,bytes};
    }
    if(offset == in->first && in->terminal != KOSDEC_ADX_INPUT_WAIT)
        return (struct kosdec_adx_input_result){in->terminal,0};
    in->requested = offset;
    in->pending = true;
    return (struct kosdec_adx_input_result){KOSDEC_ADX_INPUT_WAIT,0};
}

int dotr_adx_input_refill(struct dotr_adx_input *in, uint32_t generation) {
    if(!in || !generation || in->generation != generation) {
        errno = ESTALE;
        return -1;
    }
    if(!in->pending)
        return 0;

    size_t bytes = in->extent - in->requested;
    if(bytes > in->capacity)
        bytes = in->capacity;
    in->first = in->requested;
    in->ready = 0;
    in->terminal = KOSDEC_ADX_INPUT_WAIT;
    struct kosdec_adx_input_result got = in->fetch(in->context,in->first,in->window,bytes);
    if(got.status == KOSDEC_ADX_INPUT_WAIT && !got.bytes)
        return 0;
    in->pending = false;
    if(got.status == KOSDEC_ADX_INPUT_DATA && got.bytes && got.bytes <= bytes) {
        in->ready = got.bytes;
    } else {
        in->terminal = got.status == KOSDEC_ADX_INPUT_END && !got.bytes ?
                       KOSDEC_ADX_INPUT_END : KOSDEC_ADX_INPUT_ERROR;
    }
    return 1;
}
