/* The SzFile queue has settled I/O before handing this record to the
 * callback. On I/O failure the queue still owns its allocation; on success
 * the consumer must either keep it or free it before requesting fallback. */
static inline int dotr_model_accept_pack(void *request, int io_ok, int owner) {
    u32 *r = request;
    u32 *header = (void *)r[5];
    if (!io_ok) return 0;
    if (owner && header && (r[4] & 0x7fffffffu) >= 0x54 &&
        header[0] == 0x304852) return 1;
    if (header && (r[3] & 0x80000000u)) {
        SzMem_Free((s32)header);
        r[5] = 0;
    }
    return 0;
}
