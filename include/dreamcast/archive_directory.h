#ifndef DOTR_ARCHIVE_DIRECTORY_H
#define DOTR_ARCHIVE_DIRECTORY_H
#include <kosdec/afs.h>

/* Cold startup only. Read the directory prefix, never the payload. With ids,
 * retain only the named ordinals of an authenticated, nameless data archive.
 * With NULL ids, index all slots (including holes) of a fixed overlay archive. */
int dotr_archive_directory(const char *path, unsigned file_bytes, unsigned count,
                           const unsigned char *sha, const uint16_t *ids, unsigned keep,
                           struct kosdec_afs_range *rows);
#endif
