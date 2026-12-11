#include "dreamcast/archive_directory.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct prefix { unsigned char *data; unsigned bytes; };
static ptrdiff_t read_at(void *arg, uint64_t pos, void *dst, size_t n) {
    const struct prefix *p = arg;
    if (pos > p->bytes || n > p->bytes - (unsigned)pos) return -1;
    memcpy(dst, p->data + (unsigned)pos, n);
    return (ptrdiff_t)n;
}

int dotr_archive_directory(const char *path, unsigned bytes, unsigned count,
                           const unsigned char *sha, const uint16_t *ids, unsigned keep,
                           struct kosdec_afs_range *rows) {
    if (!path || !rows || !count || count > 65536 || !keep || keep > count ||
        (!ids && keep != count) || (ids && !sha)) return -EINVAL;
    struct prefix p = {NULL, (16 + 8 * count + 2047u) & ~2047u};
    if (p.bytes > bytes || bytes > INT32_MAX || bytes % 2048) return -EINVAL;
    p.data = aligned_alloc(32, p.bytes);
    if (!p.data) return -ENOMEM;
    int rc = -EIO;
    if (!dotr_disc_read_prefix(path, bytes, p.data, p.bytes)) goto end;
    rc = -EBADMSG;
    if (sha) {
        ovl_sha256_t h;
        uint8_t actual[32];
        ovl_sha256_init(&h);
        ovl_sha256_update(&h, p.data, p.bytes);
        ovl_sha256_final(&h, actual);
        if (memcmp(sha, actual, 32)) goto end;
    }
    if (ids) {
        struct kosdec_afs a;
        if (kosdec_afs_open(&a, read_at, &p, bytes) != KOSDEC_AFS_OK ||
            a.count != count || a.names_offset) goto end;
        for (unsigned i = 0; i < keep; ++i) {
            struct kosdec_afs_member m;
            if (kosdec_afs_get(&a, ids[i], &m) != KOSDEC_AFS_OK || !m.bytes) goto end;
            rows[i] = (struct kosdec_afs_range){m.offset, m.bytes};
        }
    } else {
        struct kosdec_afs_partition a = {0};
        if (kosdec_afs_partition_load(&a, read_at, &p, bytes, path, NULL, rows, count)
            != KOSDEC_AFS_OK || a.archive.count != count) goto end;
    }
    unsigned next = p.bytes;
    for (unsigned i = 0; i < keep; ++i) {
        const struct kosdec_afs_range r = rows[i];
        if (!ids && !r.offset && !r.bytes) continue;
        if (!r.bytes || r.offset % 2048 || r.offset < next || r.offset > bytes ||
            r.bytes > bytes - r.offset) goto end;
        next = r.offset + ((r.bytes + 2047u) & ~2047u);
    }
    rc = 0;
end:
    free(p.data);
    return rc;
}
