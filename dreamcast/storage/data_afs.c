#include "dreamcast/data_afs.h"
#include "dreamcast/archive_directory.h"
#include <errno.h>
#include <string.h>

struct data_archive {
    const char *path;
    unsigned bytes, count, keep;
    uint8_t sha[32];
    const uint16_t *ordinals;
    struct kosdec_afs_range *rows;
};
#include "data_afs.generated.h"
static int mounted;

int dotr_data_afs_mount(void) {
    mounted = 0;
    for (unsigned i = 0; i < sizeof(archives)/sizeof(*archives); ++i) {
        const struct data_archive *a = archives+i;
        int rc = dotr_archive_directory(a->path, a->bytes, a->count, a->sha,
                                       a->ordinals, a->keep, a->rows);
        if (rc < 0) return rc;
    }
    mounted = 1;
    return 0;
}

int dotr_data_afs_member(const char *path, unsigned ordinal, unsigned *file_bytes,
                         unsigned *offset, unsigned *bytes) {
    if (!mounted || !path || !file_bytes || !offset || !bytes) return -EINVAL;
    for (unsigned i = 0; i < sizeof(archives)/sizeof(*archives); ++i) {
        const struct data_archive *a = archives+i;
        if (strcmp(path, a->path)) continue;
        if (a->keep != a->count || ordinal >= a->keep || a->ordinals[ordinal] != ordinal)
            return -ERANGE;
        *file_bytes = a->bytes;
        *offset = a->rows[ordinal].offset;
        *bytes = a->rows[ordinal].bytes;
        return 0;
    }
    return -ENOENT;
}

int dotr_data_afs_resolve(const char *path, uint32_t bytes, uint32_t ref,
                          uint32_t logical, uint32_t stored, uint32_t *offset) {
    if (!path || !offset) return -EINVAL;
    if (!strncmp(path, "/cd/", 4)) path += 4;
    size_t n = strlen(path);
    if (n >= 2 && !strcmp(path+n-2, ";1")) n -= 2;
    /* Reject noncanonical ISO aliases of an archive, never treat them as
     * loose files with caller-supplied offsets. Only a manifest path binds. */
    if (n < 4 || path[n-4] != '.' || (path[n-3] | 32) != 'a' ||
        (path[n-2] | 32) != 'f' || (path[n-1] | 32) != 's') {
        if (ref & 0x80000000u) return -EINVAL;
        *offset = ref;
        return 0;
    }
    if (!mounted || !(ref & 0x80000000u)) return -EINVAL;
    for (unsigned i = 0; i < sizeof(archives)/sizeof(*archives); ++i) {
        const struct data_archive *a = archives+i;
        if (strcmp(path, a->path)) continue;
        unsigned key = (ref >> 16) & 0x7fff, within = (ref & 0xffff) * 2048u;
        if (bytes != a->bytes || key >= a->keep) return -EINVAL;
        const struct kosdec_afs_range r = a->rows[key];
        if (!logical || within > r.bytes || logical > r.bytes-within ||
            stored != ((logical+2047u) & ~2047u) || stored > bytes-r.offset-within)
            return -ERANGE;
        *offset = r.offset + within;
        return 0;
    }
    return -ENOENT;
}
