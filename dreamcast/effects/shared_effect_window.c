/* One fixed execution window for raw native (work, mode) DCo@ entries.
 * Does not use the old stock-member ABI or install an SDK ovl_slot on
 * the same reservation. Only the scene thread may touch this owner. */
#include "shared_effect_window.h"
#include "dreamcast/file_disc.h"
#include "dotr_overlay_afs.generated.h"
#include "package.h"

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

/* The immutable offsets and ordinals come from the same packer as the
 * executable catalogue. Keep per-open file-size and package checks. */
static int mounted;
int dotr_shared_effect_mount(void) {
    if (drawing || executing || prefetching || used) return -EBUSY;
    mounted = 1;
    return 0;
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

int dotr_shared_effect_range(unsigned group, unsigned card, dotr_effect_range_t *range) {
    const dotr_overlay_afs_member_t *row = catalogue(group, card);
    if (!mounted || !row || !range || !layout_ok()) return -EINVAL;
    const dotr_overlay_afs_archive_t *file = &dotr_overlay_afs_archives[group];
    unsigned length = dco_project_members[row->member].expected.package_bytes;
    if (length < OVL_HEADER_BYTES || length > PACKAGE_BYTES) return -EFBIG;
    length = (length + 2047u) & ~2047u;
    if (!file->path || strncmp(file->path, "/cd/DATA/", 9) ||
        !row->offset || (row->offset & 2047u) || row->offset >= file->bytes ||
        length > file->bytes - row->offset)
        return -EBADMSG;
    *range = (dotr_effect_range_t){file->path + 4, file->bytes, row->offset, length};
    return 0;
}

static int cache_member(unsigned group, unsigned card, const uint8_t *staged) {
    if (!layout_ok())
        return -ENOTSUP;
    const dotr_overlay_afs_member_t *row = catalogue(group, card);
    if (!row)
        return -ENOENT;
    if (find(row))
        return 0;
    /* World preparation pumps SzFile while a frame is open. A completed
     * demand read owns its staging buffer only until its callback returns.
     * Cache it now on the scene thread. Loans protect live records and
     * only dotr_shared_effect_call installs code in the execution window. */
    if (executing || prefetching)
        return -EAGAIN;
    if (serial == UINT64_MAX)
        return -EOVERFLOW;
    const ovl_expected_t *expected = &dco_project_members[row->member].expected;
    if (expected->package_bytes < OVL_HEADER_BYTES || expected->package_bytes > PACKAGE_BYTES)
        return -EFBIG;

    /* The host checks the package bytes. Reject a misrouted member before
     * evicting a prior record or touching the instruction window. */
    prefetching = 1;
    uint8_t *body = malloc(expected->package_bytes);
    int ret = 0;
    if (!body) ret = -ENOMEM;
    else memcpy(body, staged, expected->package_bytes);
    ovl_package_t plan;
    if (!ret && (ovl_package_header(body, (uint32_t)EXEC_START,
                          WINDOW_BYTES, expected->package_bytes, &plan) < 0 ||
                 plan.member_id != expected->member_id ||
                 ovl_package_segments(body + OVL_HEADER_BYTES, &plan) < 0))
        ret = -ENOEXEC;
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

int dotr_shared_effect_publish(unsigned group, unsigned card, const void *data,
                               unsigned offset, unsigned bytes) {
    dotr_effect_range_t range;
    if (!data || dotr_shared_effect_range(group, card, &range) ||
        offset != range.offset || bytes != range.bytes)
        return -EBADMSG;
    return cache_member(group, card, data);
}

/* The fixed link can change the member offsets. Derive the span from
 * this resident's catalogue, and only merge two adjacent sector ranges.
 * Staging never becomes executable or aliases an active cache loan. */
static struct {
    void *request;
    uint8_t *buffer;
    file_t fd;
    unsigned split, bytes;
} clash;

static int collect_clash(int cancel) {
    if (!clash.request) return 0;
    if (cancel) dotr_disc_cancel(clash.request);
    int done = dotr_disc_retire(clash.request, clash.bytes);
    if (!done) return 1;
    fs_close(clash.fd);
    if (done > 0 && !cancel) {
        /* A speculative miss, including memory pressure, follows the
         * ordinary demand path. Never publish an unvalidated package. */
        (void)cache_member(0, 604, clash.buffer);
        (void)cache_member(0, 605, clash.buffer + clash.split);
    }
    free(clash.buffer);
    memset(&clash, 0, sizeof clash);
    return 0;
}

int dotr_shared_clash_drain(void) {
    return collect_clash(1);
}

int dotr_shared_clash_step(void) {
    if (clash.request) return collect_clash(0);
    if (!mounted || !layout_ok() || drawing || executing || prefetching) return 0;
    const dotr_overlay_afs_member_t *a = catalogue(0, 604), *b = catalogue(0, 605);
    if (!a || !b || find(a) || find(b)) return 0;
    const dotr_overlay_afs_archive_t *file = &dotr_overlay_afs_archives[0];
    unsigned first = dco_project_members[a->member].expected.package_bytes;
    unsigned second = dco_project_members[b->member].expected.package_bytes;
    if (!first || !second || first > PACKAGE_BYTES || second > PACKAGE_BYTES ||
        !a->offset || (a->offset & 2047u) || a->offset >= file->bytes ||
        file->bytes > INT32_MAX || fs_iso9660_get_backend()!=FS_ISO9660_BACKEND_DIRECT)
        return 0;
    unsigned split = (first + 2047u) & ~2047u;
    unsigned bytes = split + ((second + 2047u) & ~2047u);
    if (b->offset != a->offset + split || bytes > PACKAGE_BYTES ||
        bytes > file->bytes - a->offset) return 0;
    file_t fd = fs_open(file->path, O_RDONLY);
    if (fd == FILEHND_INVALID) return 0;
    uint8_t *buffer = fs_total(fd)==(ssize_t)file->bytes ? aligned_alloc(32, bytes) : NULL;
    void *request = buffer ? dotr_disc_submit(fd, a->offset, buffer, bytes) : NULL;
    if (!request) {
        free(buffer);
        fs_close(fd);
        return 0;
    }
    clash = (typeof(clash)){request, buffer, fd, split, bytes};
    return 1;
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
    if (executing || drawing || prefetching || clash.request)
        return -EBUSY;
    for (unsigned i = 0; i < RECORDS; ++i)
        if (records[i].loans)
            return -EBUSY;
    for (unsigned i = 0; i < RECORDS; ++i)
        retire(&records[i]);
    return 0;
}
