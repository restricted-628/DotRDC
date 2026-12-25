#include "gallery_window.h"

#include <errno.h>
#include <string.h>

_Static_assert(DOTR_GALLERY_ROW_BYTES % DOTR_GALLERY_SECTOR_BYTES == 0,
               "PICTURE rows occupy whole ISO sectors");
_Static_assert(DOTR_GALLERY_WINDOW_COUNT == 2, "two-window replacement order");

enum { invalid_window = 1u << DOTR_GALLERY_WINDOW_ROWS };

#ifdef DOTR_TEST_ASSET_HASHES
static inline uint32_t crc_byte(uint32_t crc, uint8_t byte) {
    static const uint32_t nibble[16] = {
        0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
        0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
        0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
        0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
    };
    crc ^= byte;
    crc = (crc >> 4) ^ nibble[crc & 15];
    return (crc >> 4) ^ nibble[crc & 15];
}

static uint32_t row_crc32(const uint8_t *row) {
    uint32_t crc = UINT32_MAX;
    for(unsigned i = 0; i < DOTR_GALLERY_ROW_BYTES; ++i)
        crc = crc_byte(crc, row[i]);
    return ~crc;
}

uint32_t dotr_gallery_vram_crc32(const volatile uint32_t *row) {
    uint32_t crc = UINT32_MAX;
    for(unsigned i = 0; i < DOTR_GALLERY_ROW_BYTES / sizeof(*row); ++i) {
        uint32_t word = row[i];
        for(unsigned j = 0; j < 4; ++j, word >>= 8)
            crc = crc_byte(crc, word);
    }
    return ~crc;
}
#endif

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int valid_row(const uint8_t *row) {
    const unsigned size = le32(row + 8);
    const unsigned table = le32(row + 16);
    const unsigned payload = le32(row + 20);
    const unsigned count = le32(row + 0x58);
    if(le32(row) != 0x324852 || le32(row + 12) ||
       size < 0x60 || size > DOTR_GALLERY_ROW_BYTES || (size & 15) ||
       table < 0x60 || table > size || (table & 3) ||
       !payload || payload > size - table || (payload & 15) ||
       count > (size - table) / 48)
        return 0;
    for(unsigned i = 0; i < count; ++i) {
        if(le32(row + table + i * 48 + 4) >= size)
            return 0;
    }
    return 1;
}

/* Clip windows to the retail 100-row request groups and the last 71-row group. */
static unsigned first_row(unsigned row) {
    const unsigned group_first = row / 100 * 100;
    return group_first + (row - group_first) / DOTR_GALLERY_WINDOW_ROWS *
                         DOTR_GALLERY_WINDOW_ROWS;
}

static unsigned window_count(unsigned first) {
    unsigned end = (first / 100 + 1) * 100;
    if(end > DOTR_GALLERY_ROWS)
        end = DOTR_GALLERY_ROWS;
    unsigned count = end - first;
    return count < DOTR_GALLERY_WINDOW_ROWS ? count : DOTR_GALLERY_WINDOW_ROWS;
}

static unsigned slot_count(const dotr_gallery_cache_t *cache) {
    return DOTR_GALLERY_WINDOW_COUNT * (cache->single_rows ? DOTR_GALLERY_WINDOW_ROWS : 1);
}

static uint8_t *slot_data(dotr_gallery_cache_t *cache, unsigned slot) {
    if(!cache->single_rows) return cache->data[slot];
    return cache->data[slot / DOTR_GALLERY_WINDOW_ROWS] +
        (slot % DOTR_GALLERY_WINDOW_ROWS) * DOTR_GALLERY_ROW_BYTES;
}

static int find_window(const dotr_gallery_cache_t *cache, unsigned first) {
    for(unsigned i = 0; i < slot_count(cache); ++i) {
        if(cache->slots[i].count && cache->slots[i].first == first)
            return (int)i;
    }
    return -1;
}

int dotr_gallery_prepare(dotr_gallery_cache_t *cache, unsigned row,
                         dotr_gallery_fetch_t *fetch) {
    if(!cache || !cache->initialized || !fetch || row >= DOTR_GALLERY_ROWS)
        return -EINVAL;
    if(cache->loading)
        return -EBUSY;

    unsigned first = cache->single_rows ? row : first_row(row);
    int found = find_window(cache, first);
    if(found >= 0 && !(cache->slots[found].verified & invalid_window))
        return 1;
    if(cache->issued == UINT32_MAX)
        return -EOVERFLOW;

    unsigned slot = (unsigned)found;
    if(found < 0 && cache->single_rows) {
        /* Rotate past pinned rows; never evict a reader's backing. */
        slot = cache->older;
        for(unsigned n = slot_count(cache); n && cache->slots[slot].refs; --n)
            slot = (slot + 1) % slot_count(cache);
    } else if(found < 0) {
        slot = cache->older;
        unsigned peer = slot ^ 1u;
        if(cache->slots[slot].refs ||
           (cache->slots[slot].count && !cache->slots[peer].count))
            slot = peer;
    }
    if(cache->slots[slot].refs)
        return -EBUSY;

    const unsigned count = cache->single_rows ? 1 : window_count(first);
    cache->slots[slot] = (dotr_gallery_slot_t){.first = first};
    cache->loading = slot + 1;
    cache->loading_rows = count;
    cache->loading_ticket = ++cache->issued;
    *fetch = (dotr_gallery_fetch_t){slot_data(cache, slot), first * DOTR_GALLERY_ROW_BYTES,
        cache->loading_ticket, count * DOTR_GALLERY_ROW_BYTES};
    return 0;
}

int dotr_gallery_finish(dotr_gallery_cache_t *cache, uint32_t ticket,
                        int transferred) {
    if(!cache || !cache->initialized || !cache->loading ||
       ticket != cache->loading_ticket)
        return -EINVAL;

    unsigned slot = cache->loading - 1;
    unsigned count = cache->loading_rows;
    cache->loading = 0;
    cache->loading_rows = 0;
    cache->loading_ticket = 0;
    if(transferred < 0)
        return transferred;
    if((unsigned)transferred != count * DOTR_GALLERY_ROW_BYTES)
        return -EIO;
    if(!cache->native_vq) {
        for(unsigned i = 0; i < count; ++i) {
            if(!valid_row(cache->data[slot] + i * DOTR_GALLERY_ROW_BYTES))
                return -EIO;
        }
    }
    cache->slots[slot].count = count;
    if(cache->single_rows) cache->older = (slot + 1) % slot_count(cache);
    return 0;
}

int dotr_gallery_init_queued(dotr_gallery_cache_t *cache, size_t file_bytes) {
    if(!cache || file_bytes != DOTR_GALLERY_FILE_BYTES)
        return -EINVAL;
    if(cache->initialized)
        return -EBUSY;

    cache->source = NULL;
    cache->read = NULL;
    cache->native_vq = 0;
    cache->native_crc32 = NULL;
    cache->older = 0;
    cache->loading = 0;
    cache->loading_rows = 0;
    cache->loading_ticket = 0;
    cache->initialized = 1;
    cache->single_rows = 0;
    memset(cache->slots, 0, sizeof(cache->slots));
    for(unsigned i = 0; i < DOTR_GALLERY_LEASE_COUNT; ++i)
        cache->leases[i] = (dotr_gallery_lease_t){0};
    return 0;
}

int dotr_gallery_init_native_queued(dotr_gallery_cache_t *cache, size_t file_bytes,
                                     const uint32_t *checksums, size_t rows) {
#ifdef DOTR_TEST_ASSET_HASHES
    if(!checksums) return -EINVAL;
#endif
    if(rows != DOTR_GALLERY_ROWS)
        return -EINVAL;
    int result = dotr_gallery_init_queued(cache, file_bytes);
    if(!result) {
        cache->native_vq = 1;
        cache->native_crc32 = checksums;
    }
    return result;
}

int dotr_gallery_init_duel(dotr_gallery_cache_t *cache, size_t file_bytes,
                           const uint32_t *checksums, size_t rows) {
    int rc = dotr_gallery_init_native_queued(cache, file_bytes, checksums, rows);
    if(!rc) cache->single_rows = 1;
    return rc;
}

int dotr_gallery_init(dotr_gallery_cache_t *cache, dotr_gallery_read_fn read,
                      void *source, size_t file_bytes) {
    if(!read)
        return -EINVAL;
    int result = dotr_gallery_init_queued(cache, file_bytes);
    if(result < 0)
        return result;
    cache->source = source;
    cache->read = read;
    return 0;
}

int dotr_gallery_acquire(dotr_gallery_cache_t *cache, unsigned row,
                         dotr_gallery_row_t *result) {
    if(!cache || !cache->initialized || !result || row >= DOTR_GALLERY_ROWS)
        return -EINVAL;
    if(cache->loading && !cache->native_vq)
        return -EBUSY;
    if(cache->issued == UINT32_MAX)
        return -EOVERFLOW;

    unsigned lease = 0;
    while(lease < DOTR_GALLERY_LEASE_COUNT && cache->leases[lease].ticket)
        ++lease;
    if(lease == DOTR_GALLERY_LEASE_COUNT)
        return -ENOSPC;

    unsigned first = cache->single_rows ? row : first_row(row);
    int slot = find_window(cache, first);
    if(slot < 0) {
        if(!cache->read)
            return -EAGAIN;
        if(cache->issued == UINT32_MAX - 1)
            return -EOVERFLOW;
        dotr_gallery_fetch_t fetch;
        int status = dotr_gallery_prepare(cache, row, &fetch);
        if(status < 0)
            return status;
        int transferred = cache->read(cache->source, fetch.offset,
                                      fetch.destination, fetch.bytes);
        status = dotr_gallery_finish(cache, fetch.ticket, transferred);
        if(status < 0)
            return status;
        slot = find_window(cache, first);
    }

    const uint8_t *data = slot_data(cache, slot) + (row - first) * DOTR_GALLERY_ROW_BYTES;
#ifdef DOTR_TEST_ASSET_HASHES
    if(cache->native_crc32) {
        unsigned verified = cache->slots[slot].verified;
        unsigned bit = 1u << (row - first);
        if(verified & invalid_window)
            return -EAGAIN;
        if(!(verified & bit)) {
            if(row_crc32(data) != cache->native_crc32[row]) {
                cache->slots[slot].verified |= invalid_window;
                return -EBADMSG;
            }
            cache->slots[slot].verified |= bit;
        }
    }
#endif
    uint32_t ticket = ++cache->issued;
    ++cache->slots[slot].refs;
    if(!cache->single_rows) cache->older = slot ^ 1u;
    cache->leases[lease] = (dotr_gallery_lease_t){ticket, (unsigned)slot};
    *result = (dotr_gallery_row_t){
        data, DOTR_GALLERY_ROW_BYTES, ticket
    };
    return 0;
}

int dotr_gallery_release(dotr_gallery_cache_t *cache, uint32_t ticket) {
    if(!cache || !cache->initialized || !ticket)
        return -EINVAL;
    if(cache->loading && !cache->native_vq)
        return -EBUSY;
    for(unsigned i = 0; i < DOTR_GALLERY_LEASE_COUNT; ++i) {
        if(cache->leases[i].ticket == ticket) {
            --cache->slots[cache->leases[i].slot].refs;
            cache->leases[i].ticket = 0;
            return 0;
        }
    }
    return -EINVAL;
}

int dotr_gallery_evict(dotr_gallery_cache_t *cache, unsigned row) {
    if(!cache || !cache->initialized || row >= DOTR_GALLERY_ROWS)
        return -EINVAL;
    if(cache->loading)
        return -EBUSY;
    int slot = find_window(cache, cache->single_rows ? row : first_row(row));
    if(slot < 0)
        return 0;
    if(cache->slots[slot].refs)
        return -EBUSY;
    cache->slots[slot] = (dotr_gallery_slot_t){0};
    return 0;
}

int dotr_gallery_close(dotr_gallery_cache_t *cache) {
    if(!cache || !cache->initialized)
        return -EINVAL;
    if(cache->loading) return -EBUSY;
    for(unsigned i=0; i<slot_count(cache); ++i)
        if(cache->slots[i].refs) return -EBUSY;
    cache->read = NULL;
    cache->source = NULL;
    cache->native_vq = 0;
    cache->native_crc32 = NULL;
    cache->initialized = 0;
    memset(cache->slots, 0, sizeof(cache->slots));
    return 0;
}
