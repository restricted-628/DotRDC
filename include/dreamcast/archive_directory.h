#ifndef DOTR_ARCHIVE_DIRECTORY_H
#define DOTR_ARCHIVE_DIRECTORY_H
#include <kosdec/afs.h>

/* Retained data ordinals in ascending inclusive runs. Five-byte rows
 * encode a 20-bit sector and exact byte length minus one. A recipe with
 * larger members selects the ordinary full width representation instead. */
struct dotr_afs_run { uint16_t first, last; };
struct dotr_afs_index {
    const struct dotr_afs_run *runs;
    unsigned run_count, stride;
    const uint8_t *rows;
};
struct kosdec_afs_range dotr_archive_row(const struct dotr_afs_index *index, unsigned key);

#endif
