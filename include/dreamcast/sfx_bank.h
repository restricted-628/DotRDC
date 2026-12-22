#ifndef DOTR_SFX_BANK_H
#define DOTR_SFX_BANK_H
#include <stdint.h>

/* Immutable CPU-side directory, not an AICA lease. The full-image reader
 * is for inspection; the device worker uses directory-only views. */
struct dotr_sfx_bank {
    const uint8_t *image;
    uint32_t cues, samples;
    /* Non-NULL for a directory-only view; only software-played samples
     * have an SH-4 address. Every sample still has a validated file offset. */
    const uint8_t *const *waves;
};
struct dotr_sfx_cue {
    const uint8_t *policy, *adpcm;
    uint32_t sample, bytes, frames, loop_start; /* UINT32_MAX: finite */
    uint32_t offset;
};
unsigned dotr_sfx_directory_size(const uint8_t *header,unsigned file_bytes);
int dotr_sfx_bank_directory(struct dotr_sfx_bank *,const uint8_t *,unsigned,unsigned,
                            const uint8_t *const *waves);
enum { DOTR_SFX_MONSTERS = 683, DOTR_SFX_SECTOR = 2048 };
int dotr_sfx_pool_directory(struct dotr_sfx_bank *,const uint8_t *sector,unsigned bytes,
                            unsigned member,const uint8_t *const *waves);
int dotr_sfx_bank_open(struct dotr_sfx_bank *out, const void *data, uint32_t bytes);
int dotr_sfx_bank_cue(const struct dotr_sfx_bank *, unsigned cue, struct dotr_sfx_cue *out);
int dotr_sfx_sample_span(const struct dotr_sfx_bank *,unsigned sample,unsigned *offset,unsigned *bytes);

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
    unsigned directory_bytes;
    unsigned pool_index; /* zero for standalone banks, physical monster + 1 otherwise */
};
int dotr_sfx_meta_begin(struct dotr_sfx_read *,unsigned slot,unsigned member);
int dotr_sfx_meta_poll(struct dotr_sfx_read *,const uint8_t *const *waves);
void dotr_sfx_meta_close(struct dotr_sfx_read *);
int dotr_sfx_read_begin(struct dotr_sfx_read *, unsigned slot, unsigned member);
int dotr_sfx_read_poll(struct dotr_sfx_read *);
/* Caller must retire all CPU readers/uploads first. Refuses active disc I/O. */
int dotr_sfx_read_drop(struct dotr_sfx_read *);
#endif
