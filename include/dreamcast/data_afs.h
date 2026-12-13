#ifndef DOTR_DATA_AFS_H
#define DOTR_DATA_AFS_H
#include <stdint.h>
int dotr_data_afs_mount(void);
/* Direct ordinal lookup for archives retained in full, without a slice key. */
int dotr_data_afs_member(const char *path, unsigned ordinal, unsigned *file_bytes,
                         unsigned *offset, unsigned *bytes);
/* A cooked AFS reference identifies a mounted ordinal and sector within it.
 * Loose non-AFS assets retain their file-relative offset. */
int dotr_data_afs_resolve(const char *path, uint32_t bytes, uint32_t reference,
                          uint32_t logical, uint32_t stored, uint32_t *offset);
#endif
