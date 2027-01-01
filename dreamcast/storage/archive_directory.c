#include "dreamcast/archive_directory.h"
#include <string.h>

struct kosdec_afs_range dotr_archive_row(const struct dotr_afs_index *index, unsigned key) {
    const uint8_t *src = index->rows + key * index->stride;
    struct kosdec_afs_range r;
    if (index->stride == 5) {
        unsigned sector = src[0] | (src[1] << 8) | ((src[2] & 15u) << 16);
        r.offset = sector << 11;
        r.bytes = 1 + ((src[2] >> 4) | (src[3] << 4) | (src[4] << 12));
    } else memcpy(&r, src, sizeof r);
    return r;
}
