/* One fixed execution window for raw native (work, mode) DCo@ entries.
 * Does not use the old stock-member ABI or install an SDK ovl_slot on
 * the same reservation. Only the scene thread may touch this owner. */
#include "shared_effect_window.h"
#include "dotr_overlay_afs.generated.h"
#include "package.h"
#include "sha256.h"
#include "dreamcast/archive_directory.h"

#include <dc/fs_iso9660.h>
#include <kos/cache.h>
#include <kos/fs.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { RECORDS = 32, WINDOW_BYTES = DOTR_SHARED_WINDOW_BYTES, CACHE_BYTES = 1024 * 1024,
       PACKAGE_BYTES = 64 * 1024 };
_Static_assert(WINDOW_BYTES > 0 && WINDOW_BYTES % 32 == 0, "whole P1 cache lines required");

/* Defined by the same resident link that reserved .dco_effect_exec.
 * An old stock-pilot linker script cannot silently select this backend. */
#ifdef DOTR_SHARED_WINDOW_HOST_TEST
#ifdef __sh__
#error "The controlled host entry is not available on SH-4"
#endif
/* The focused host test verifies the real package bytes and copy, but
 * returns through a controlled entry in place of executing SH-4 opcodes. */
extern unsigned char dotr_test_window[];
extern int32_t dotr_test_enter(const void *, void *, int32_t);
#define EXEC_STORAGE dotr_test_window
#define EXEC_START ((uintptr_t)dco_project_slots[0].base)
#define EXEC_END (EXEC_START + WINDOW_BYTES)
#else
extern unsigned char dotr_shared_exec_start[], dotr_shared_exec_end[];
#define EXEC_STORAGE dotr_shared_exec_start
#define EXEC_START ((uintptr_t)dotr_shared_exec_start)
#define EXEC_END ((uintptr_t)dotr_shared_exec_end)
#endif

static struct record {
    const dotr_overlay_afs_member_t *row;
    uint8_t *bytes;
    ovl_package_t plan;
    uint64_t generation;
    unsigned loans;
} records[RECORDS];
static struct record *installed;
static uint64_t serial;
static size_t used;
static unsigned cursor, drawing;
static int prefetching, executing;

/* Sparse original slots survive on disc. Only admitted packages cost resident
 * RAM; the same-link catalogue already supplies their authenticated lengths. */
static uint32_t package_offsets[DCO_MEMBER_COUNT];
static int mounted;

int dotr_shared_effect_mount(void) {
    if (drawing || executing || prefetching || used) return -EBUSY;
    mounted = 0;
    memset(package_offsets, 0, sizeof(package_offsets));
    struct kosdec_afs_range *rows = malloc(1000 * sizeof(*rows));
    if (!rows) return -ENOMEM;
    int rc = -EBADMSG;
    unsigned found = 0;
    for (unsigned g = 0; g < 3; ++g) {
        const unsigned count = g == 0 ? 1000 : 683;
        const dotr_overlay_afs_archive_t *a = &dotr_overlay_afs_archives[g];
        if (!a->path || strncmp(a->path, "/cd/DATA/", 9)) goto end;
        rc = dotr_archive_directory(a->path + 4, a->bytes, count, NULL, NULL, count, rows);
        if (rc < 0) goto end;
        rc = -EBADMSG;
        for (unsigned card = 0; card < 1000; ++card) {
            const dotr_overlay_afs_member_t *r = dotr_overlay_afs_find(g, card);
            if (!r) continue;
            if ((unsigned)r->member >= DCO_MEMBER_COUNT || r->ordinal >= count ||
                r->selector != ((g << 16) | card) || package_offsets[r->member] ||
                !rows[r->ordinal].offset || rows[r->ordinal].bytes !=
                dco_project_members[r->member].expected.package_bytes) goto end;
            package_offsets[r->member] = rows[r->ordinal].offset;
            rows[r->ordinal].offset = 0;
            ++found;
        }
        for (unsigned j = 0; j < count; ++j) if (rows[j].offset) goto end;
    }
    if (found != DCO_MEMBER_COUNT) goto end;
    mounted = 1;
    rc = 0;
end:
    free(rows);
    return rc;
}

static int sys_error(void) {
    return -(errno ? errno : EIO);
}

static int layout_ok(void) {
    const uintptr_t start = EXEC_START;
    const uintptr_t end = EXEC_END;
    return DCO_SLOT_COUNT == 1 && dco_project_profiles[0] == OVL_PROFILE_P1 &&
           start == (uintptr_t)dco_project_slots[0].base &&
           start >= 0x8c000000u && end <= 0x8d000000u && end > start &&
           !(start & 31u) && end - start == WINDOW_BYTES &&
           dco_project_slots[0].bytes == WINDOW_BYTES;
}

static const dotr_overlay_afs_member_t *catalogue(unsigned group, unsigned card) {
    if (group >= 3 || card > UINT16_MAX)
        return NULL;
    const dotr_overlay_afs_member_t *row = dotr_overlay_afs_find(group, card);
    if (!row || row->selector != ((group << 16) | card) ||
        (unsigned)row->member >= DCO_MEMBER_COUNT || dco_project_members[row->member].slot != 0)
        return NULL;
    return row;
}

static struct record *find(const dotr_overlay_afs_member_t *row) {
    if (row)
        for (unsigned i = 0; i < RECORDS; ++i)
            if (records[i].row == row)
                return &records[i];
    return NULL;
}

static void retire(struct record *r) {
    if (installed == r)
        installed = NULL;
    if (r->row)
        used -= dco_project_members[r->row->member].expected.package_bytes;
    free(r->bytes);
    *r = (struct record){0};
}

int dotr_shared_effect_has(unsigned group, unsigned card) {
    return layout_ok() && catalogue(group, card) != NULL;
}

static int read_member(const dotr_overlay_afs_member_t *row, uint8_t *bytes, size_t length) {
    unsigned group = row->selector >> 16;
    if (!mounted || group >= 3 || (unsigned)row->member >= DCO_MEMBER_COUNT) return -EINVAL;
    const dotr_overlay_afs_archive_t *archive = &dotr_overlay_afs_archives[group];
    const uint32_t offset = package_offsets[row->member];
    if (fs_iso9660_get_backend() != FS_ISO9660_BACKEND_DIRECT)
        return -ENOTSUP;
    if (!archive->path || strncmp(archive->path, "/cd/DATA/", 9) ||
        archive->bytes > INT32_MAX || !offset ||
        offset >= archive->bytes || length > archive->bytes - offset)
        return -EINVAL;
    file_t fd = fs_open(archive->path, O_RDONLY);
    if (fd == FILEHND_INVALID)
        return sys_error();
    int error = 0;
    struct stat st;
    if (fs_fstat(fd, &st) < 0)
        error = sys_error();
    else if (!S_ISREG(st.st_mode) || st.st_size != (off_t)archive->bytes)
        error = -ENOEXEC;
    else {
        off_t seek = fs_seek(fd, (off_t)offset, SEEK_SET);
        if (seek != (off_t)offset)
            error = seek < 0 ? sys_error() : -EIO;
    }
    for (size_t i = 0; !error && i < length;) {
        ssize_t n = fs_read(fd, bytes + i, length - i);
        if (n < 0)
            error = sys_error();
        else if (!n || (size_t)n > length - i)
            error = -EIO;
        else
            i += (size_t)n;
    }
    if (fs_close(fd) < 0 && !error)
        error = sys_error();
    return error;
}

int dotr_shared_effect_prefetch(unsigned group, unsigned card) {
    if (!layout_ok())
        return -ENOTSUP;
    const dotr_overlay_afs_member_t *row = catalogue(group, card);
    if (!row)
        return -ENOENT;
    if (find(row))
        return 0;
    if (drawing || executing || prefetching)
        return -EAGAIN;
    if (serial == UINT64_MAX)
        return -EOVERFLOW;
    const ovl_expected_t *expected = &dco_project_members[row->member].expected;
    if (expected->package_bytes < OVL_HEADER_BYTES || expected->package_bytes > PACKAGE_BYTES)
        return -EFBIG;

    /* Authenticate first. A failed read/digest never evicts a prior record
     * or modifies the instruction window. One extra transient package. */
    prefetching = 1;
    uint8_t *body = malloc(expected->package_bytes);
    int ret = body ? read_member(row, body, expected->package_bytes) : -ENOMEM;
    ovl_package_t plan;
    if (!ret && (ovl_package_header(body, (uint32_t)EXEC_START,
                          WINDOW_BYTES, expected->package_bytes, &plan) < 0 ||
                 ovl_package_segments(body + OVL_HEADER_BYTES, &plan) < 0))
        ret = -ENOEXEC;
    if (!ret) {
        uint8_t sum[32];
        ovl_sha256_t hash;
        ovl_sha256_init(&hash);
        ovl_sha256_update(&hash, body, expected->package_bytes);
        ovl_sha256_final(&hash, sum);
        if (memcmp(sum, expected->sha256, sizeof(sum)))
            ret = -ENOEXEC;
    }
    if (!ret) {
        size_t pinned = 0;
        unsigned live = 0;
        for (unsigned i = 0; i < RECORDS; ++i)
            if (records[i].loans) {
                pinned += dco_project_members[records[i].row->member].expected.package_bytes;
                ++live;
            }
        if (live == RECORDS || pinned > CACHE_BYTES - expected->package_bytes)
            ret = -EBUSY;
    }
    if (!ret) {
        struct record *next = NULL;
        for (unsigned i = 0; i < RECORDS && !next; ++i)
            if (!records[i].row)
                next = &records[i];
        while (!next || used > CACHE_BYTES - expected->package_bytes) {
            struct record *candidate = &records[cursor++ % RECORDS];
            if (candidate->row && !candidate->loans) {
                retire(candidate);
                if (!next)
                    next = candidate;
            }
        }
        *next = (struct record){row, body, plan, ++serial, 0};
        used += expected->package_bytes;
        body = NULL;
    }
    free(body);
    prefetching = 0;
    return ret;
}

void dotr_shared_effect_draw_scope(int entering) {
    if (entering)
        ++drawing;
    else
        --drawing;
}

int dotr_shared_effect_can_start(unsigned group, unsigned card) {
    if (executing || prefetching)
        return -EBUSY;
    return find(catalogue(group, card)) ? 0 : -EAGAIN;
}

static struct record *leased(const dotr_effect_image_t *image) {
    if (image)
        for (unsigned i = 0; i < RECORDS; ++i)
            if (image->loan == &records[i] && records[i].loans &&
                image->generation == records[i].generation)
                return &records[i];
    return NULL;
}

int dotr_shared_effect_matches(const dotr_effect_image_t *image, unsigned group, unsigned card) {
    const struct record *r = leased(image);
    return r && r->row->selector == ((group << 16) | card);
}

static int acquire(void *context, uint32_t selector, dotr_effect_image_t *image) {
    (void)context;
    if (executing || prefetching)
        return -EBUSY;
    struct record *r = find(catalogue(selector >> 16, selector & UINT16_MAX));
    if (!r)
        return -EAGAIN;
    if (r->loans == UINT_MAX)
        return -EOVERFLOW;
    ++r->loans;
    *image = (dotr_effect_image_t){r, r->generation};
    return 0;
}

static int release(void *context, const dotr_effect_image_t *image) {
    (void)context;
    struct record *r = leased(image);
    if (!r)
        return -ESTALE;
    if (executing && installed == r && r->loans == 1)
        return -EAGAIN;
    --r->loans;
    return 0;
}

const dotr_effect_provider_t dotr_shared_effect_provider = {acquire, release, NULL};

int dotr_shared_effect_call(void *work, const dotr_effect_image_t *image,
                           void *context, int32_t *result) {
    if (!work || !context || !result)
        return -EINVAL;
    if (executing || prefetching)
        return -EBUSY;
    struct record *r = leased(image);
    if (!r)
        return -ESTALE;
    executing = 1;
    if (installed != r) {
        const ovl_package_t *p = &r->plan;
        ovl_package_scatter(p, EXEC_STORAGE, 0, r->bytes + p->elf_offset, p->elf_bytes);
        ovl_package_zero(p, EXEC_STORAGE);
        icache_sync_range(EXEC_START, WINDOW_BYTES);
        installed = r;
    }
#ifdef DOTR_SHARED_WINDOW_HOST_TEST
    *result = dotr_test_enter(EXEC_STORAGE + r->plan.entry_offset, work, *(const int32_t *)context);
#else
    typedef int32_t (*entry_t)(void *, int32_t);
    const entry_t entry = (entry_t)(EXEC_START + r->plan.entry_offset);
    *result = entry(work, *(const int32_t *)context);
#endif
    executing = 0;
    return 0;
}

int dotr_shared_effect_close(void) {
    if (executing || drawing || prefetching)
        return -EBUSY;
    for (unsigned i = 0; i < RECORDS; ++i)
        if (records[i].loans)
            return -EBUSY;
    for (unsigned i = 0; i < RECORDS; ++i)
        retire(&records[i]);
    return 0;
}
