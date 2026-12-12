/* The SzFile queue has settled I/O before handing this record to the
 * callback. On I/O failure the queue still owns its allocation; on success
 * the consumer must either keep it or free it before requesting fallback. */
static inline void dotr_model_discard_payload(u32 *r) {
    if (r[5] && (r[3] & 0x80000000u)) {
        SzMem_Free((s32)r[5]);
        r[5] = 0;
    }
}

static inline unsigned dotr_model_read_span(const u32 *r) {
    unsigned size = r[2] & 0x7fffffffu, bytes = r[4] & 0x7fffffffu;
    return bytes <= size ? bytes : 0;
}

static inline int dotr_model_accept_pack(void *request, int io_ok, int owner) {
    u32 *r = request;
    u32 *header = (void *)r[5];
    if (!io_ok) return 0;
    if (owner && header && !((u32)header & 3) && dotr_model_read_span(r) >= 0x54 &&
        header[0] == 0x304852) return 1;
    dotr_model_discard_payload(r);
    return 0;
}
