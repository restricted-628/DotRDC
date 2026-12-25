/* Compare every production lookup to the host cooker's ordinal view. */
#include "dreamcast/archive_directory.h"
#include "dreamcast/data_afs.h"
#include <assert.h>
#include <stdio.h>

struct data_archive {
    const char *path;
    unsigned bytes, count, keep;
    uint8_t sha[32];
    const uint16_t *ids;
    struct kosdec_afs_range *rows;
};
#include "data_afs.generated.h"

static unsigned reads;
int dotr_disc_read_prefix(const char *path, unsigned bytes, void *dst, unsigned n) {
    FILE *file = fopen(path, "rb");
    assert(file && n <= bytes && fread(dst, 1, n, file) == n);
    fclose(file);
    ++reads;
    return 1;
}

int main(void) {
    unsigned total = 0, count = sizeof archives / sizeof *archives;
#ifdef DOTR_TEST_ASSET_HASHES
    const unsigned expected_reads = count;
#else
    const unsigned expected_reads = 0;
#endif
    assert(!dotr_data_afs_mount() && reads == expected_reads);
    for (unsigned i = 0; i < count; ++i) {
        const struct data_archive *a = archives+i;
        FILE *file = fopen(a->path, "rb");
        assert(file);
        for (unsigned key = 0; key < a->keep; ++key) {
            uint32_t raw[2], pos, ref = 0x80000000u | (key << 16);
            assert(!fseek(file, 8 + 8*a->ids[key], SEEK_SET));
            assert(fread(raw, sizeof raw, 1, file) == 1);
            unsigned stored = (raw[1]+2047u) & ~2047u;
            assert(!dotr_data_afs_resolve(a->path, a->bytes, ref, raw[1], stored, &pos));
            assert(pos == raw[0]);
            assert(dotr_data_afs_resolve(a->path, a->bytes, ref, raw[1]+1,
                                         (raw[1]+2048u) & ~2047u, &pos) < 0);
            unsigned size, offset, length;
            int rc = dotr_data_afs_member(a->path, key, &size, &offset, &length);
            if (a->keep == a->count)
                assert(!rc && size == a->bytes && offset == raw[0] && length == raw[1]);
            else assert(rc < 0);
            ++total;
        }
        fclose(file);
    }
    assert(reads == expected_reads);
    printf("%u archives, %u exact ranges, %u cold reads\n",count,total,reads);

    /* Force full-width storage against the same real directory. */
    const struct data_archive *a = archives;
    struct dotr_afs_run run = {a->ids[0], a->ids[0]};
    uint8_t bytes[sizeof(struct kosdec_afs_range)];
    struct dotr_afs_index index = {&run, 1, sizeof bytes, bytes};
    assert(!dotr_archive_index(a->path, a->bytes, a->count, a->sha, 1, &index));
    struct kosdec_afs_range r = dotr_archive_row(&index, 0);
    uint32_t pos;
    assert(!dotr_data_afs_resolve(a->path, a->bytes, 0x80000000u, r.bytes,
                                  (r.bytes+2047u) & ~2047u, &pos) && pos == r.offset);
    assert(dotr_archive_index(a->path, a->bytes, a->count, a->sha, 2, &index) < 0);
#ifdef DOTR_TEST_ASSET_HASHES
    assert(dotr_archive_index(a->path, a->bytes, a->count, (uint8_t[32]){0}, 1, &index) < 0);
#endif
}
