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
    uint8_t *rows;
};
int dotr_archive_index(const char *path, unsigned bytes, unsigned count,
                       const unsigned char *sha, unsigned keep,
                       const struct dotr_afs_index *index);
struct kosdec_afs_range dotr_archive_row(const struct dotr_afs_index *index, unsigned key);

/* Cold startup only. Read the directory prefix, never the payload. With ids,
 * retain only the named ordinals of an authenticated, nameless data archive.
 * With NULL ids, index all slots (including holes) of a fixed overlay archive. */
int dotr_archive_directory(const char *path, unsigned file_bytes, unsigned count,
                           const unsigned char *sha, const uint16_t *ids, unsigned keep,
                           struct kosdec_afs_range *rows);
#endif
