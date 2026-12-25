#include "dreamcast/archive_directory.h"
#include "dreamcast/file_disc.h"
#ifdef DOTR_TEST_ASSET_HASHES
#include "sha256.h"
#endif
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

static int read_index(const struct dotr_afs_index *index, struct kosdec_afs *a,
                      unsigned bytes, unsigned keep, unsigned next) {
    unsigned i = 0;
    for (unsigned j = 0; j < index->run_count; ++j) {
        struct dotr_afs_run run = index->runs[j];
        if (run.first > run.last || (j && run.first <= index->runs[j-1].last))
            return -EBADMSG;
        for (unsigned id = run.first; id <= run.last; ++id) {
            struct kosdec_afs_member m;
            if (i >= keep || kosdec_afs_get(a, id, &m) != KOSDEC_AFS_OK ||
                !m.bytes || m.offset % 2048 || m.offset < next || m.offset > bytes ||
                m.bytes > bytes - m.offset) return -EBADMSG;
            next = m.offset + ((m.bytes + 2047u) & ~2047u);
            uint8_t *dst = index->rows + i++ * index->stride;
            if (index->stride == 5) {
                unsigned sector = m.offset >> 11, size = m.bytes - 1;
                if (size >= (1u << 20)) return -EBADMSG;
                dst[0] = sector;
                dst[1] = sector >> 8;
                dst[2] = (sector >> 16) | (size << 4);
                dst[3] = size >> 4;
                dst[4] = size >> 12;
            } else {
                struct kosdec_afs_range row = {m.offset, m.bytes};
                memcpy(dst, &row, sizeof row);
            }
        }
    }
    return i == keep ? 0 : -EBADMSG;
}

static int directory(const char *path, unsigned bytes, unsigned count,
                     const unsigned char *sha, const uint16_t *ids, unsigned keep,
                     struct kosdec_afs_range *rows, const struct dotr_afs_index *index) {
    if (!path || !count || count > 65536 || !keep || keep > count) return -EINVAL;
    struct prefix p = {NULL, (16 + 8 * count + 2047u) & ~2047u};
    if (p.bytes > bytes || bytes > INT32_MAX || bytes % 2048) return -EINVAL;
    p.data = aligned_alloc(32, p.bytes);
    if (!p.data) return -ENOMEM;
    int rc = -EIO;
    if (!dotr_disc_read_prefix(path, bytes, p.data, p.bytes)) goto end;
    rc = -EBADMSG;
#ifdef DOTR_TEST_ASSET_HASHES
    if (sha) {
        dotr_ram_sha256_t h;
        uint8_t actual[32];
        dotr_ram_sha256_init(&h);
        dotr_ram_sha256_update(&h, p.data, p.bytes);
        dotr_ram_sha256_final(&h, actual);
        if (memcmp(sha, actual, 32)) goto end;
    }
#else
    (void)sha;
#endif
    if (ids || index) {
        struct kosdec_afs a;
        if (kosdec_afs_open(&a, read_at, &p, bytes) != KOSDEC_AFS_OK ||
            a.count != count || a.names_offset) goto end;
        if (index) {
            rc = read_index(index, &a, bytes, keep, p.bytes);
            goto end;
        }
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

int dotr_archive_directory(const char *path, unsigned bytes, unsigned count,
                           const unsigned char *sha, const uint16_t *ids, unsigned keep,
                           struct kosdec_afs_range *rows) {
    if (!rows || (!ids && keep != count) || (ids && !sha)) return -EINVAL;
    return directory(path, bytes, count, sha, ids, keep, rows, NULL);
}

int dotr_archive_index(const char *path, unsigned bytes, unsigned count,
                       const unsigned char *sha, unsigned keep,
                       const struct dotr_afs_index *index) {
    if (!sha || !index || !index->rows || !index->runs ||
        (index->stride != 5 && index->stride != sizeof(struct kosdec_afs_range))) return -EINVAL;
    return directory(path, bytes, count, sha, NULL, keep, NULL, index);
}
