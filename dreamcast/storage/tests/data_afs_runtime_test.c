#include "dreamcast/archive_directory.h"
#include "dreamcast/data_afs.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned reads, fault;
#include "afs_vectors.inc"

int dotr_disc_read_prefix(const char *path, unsigned bytes, void *dst, unsigned n) {
    ++reads;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fseek(f, 0, SEEK_END) == 0 && ftell(f) == (long)bytes &&
        fseek(f, 0, SEEK_SET) == 0 && fread(dst, 1, n, f) == n;
    fclose(f);
    if (fault && strcmp(path, "UI/POSTDIAL.AFS") == 0) {
        if (fault == 1) return 0;
        ((unsigned char *)dst)[0] ^= 1;
    }
    return ok;
}

int main(void) {
    uint32_t pos = 0, first = vectors[0].ref;
    for (fault = 1; fault <= 2; ++fault) {
        assert(dotr_data_afs_mount() == (fault == 1 ? -EIO : -EBADMSG));
        assert(dotr_data_afs_resolve(vectors[0].name, vectors[0].bytes, first, 1, 2048, &pos) < 0);
    }
    fault = reads = 0;
    assert(!dotr_data_afs_mount() && reads == 6);
    for (unsigned i = 0; i < sizeof(vectors)/sizeof(*vectors); ++i) {
        const struct vector *v = vectors+i;
        assert(!dotr_data_afs_resolve(v->name, v->bytes, v->ref, v->logical, v->stored, &pos));
        assert(pos == v->offset);
        assert(dotr_data_afs_resolve(v->name, v->bytes+1, v->ref, v->logical, v->stored, &pos) < 0);
        assert(dotr_data_afs_resolve(v->name, v->bytes, v->ref, v->logical, v->stored+2048, &pos) < 0);
        assert(dotr_data_afs_resolve(v->name, v->bytes, v->offset, v->logical, v->stored, &pos) < 0);
        assert(dotr_data_afs_resolve(v->name, v->bytes, v->ref | 65535, v->logical, v->stored, &pos) < 0);
    }
    assert(reads == 6);
    assert(dotr_data_afs_resolve("DATA/MONSTER.afs;1", 8192, 4096, 2048, 2048, &pos) < 0);
    assert(dotr_data_afs_resolve("UI/LOOSE.PVR", 8192, first, 2048, 2048, &pos) < 0);
    assert(!dotr_data_afs_resolve("UI/LOOSE.PVR", 8192, 4096, 2048, 2048, &pos) && pos == 4096);
    unsigned live = 0;
    for (unsigned g = 0; g < 3; ++g) {
        const struct overlay *a = overlays+g;
        struct kosdec_afs_range rows[1000];
        assert(!dotr_archive_directory(a->path, a->bytes, a->count, NULL, NULL, a->count, rows));
        for (unsigned i = 0; i < a->count; ++i) {
            assert(rows[i].offset == a->rows[i].offset && rows[i].bytes == a->rows[i].bytes);
            live += !!rows[i].bytes;
        }
    }
    assert(live == 762 && reads == 9);
    printf("PASS: %zu scene recipes, 762 populated overlay slots and all holes; no hot-path directory reads\n",
           sizeof(vectors)/sizeof(*vectors));
}
