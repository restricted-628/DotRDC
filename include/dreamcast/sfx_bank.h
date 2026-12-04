#ifndef DOTR_SFX_BANK_H
#define DOTR_SFX_BANK_H
#include <stdint.h>

/* Immutable CPU-side image, not an AICA lease. Keep storage alive through
 * the last cue lookup and any pending upload which borrows its payload. */
struct dotr_sfx_bank {
    const uint8_t *image;
    uint32_t cues, samples;
};
struct dotr_sfx_cue {
    const uint8_t *policy, *adpcm;
    uint32_t sample, bytes, frames, loop_start; /* UINT32_MAX: finite */
};
int dotr_sfx_bank_open(struct dotr_sfx_bank *out, const void *data, uint32_t bytes);
int dotr_sfx_bank_cue(const struct dotr_sfx_bank *, unsigned cue, struct dotr_sfx_cue *out);

/* Single caller, zero-initialize before first use. Slot 2/3 accept the
 * already-remapped monster archive index, not the title's model ID.
 * Poll: 0 in flight, 1 CPU image available, -1 error. Never indicates
 * waveform upload/device readiness. Do not move/copy the owning record. */
struct dotr_sfx_read {
    struct dotr_sfx_bank bank;
    uint8_t *storage;
    void *request;
    unsigned bytes;
    int fd;
};
int dotr_sfx_read_begin(struct dotr_sfx_read *, unsigned slot, unsigned member);
int dotr_sfx_read_poll(struct dotr_sfx_read *);
/* Caller must retire all CPU readers/uploads first. Refuses active disc I/O. */
int dotr_sfx_read_drop(struct dotr_sfx_read *);
#endif
