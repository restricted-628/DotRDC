#include "model_range.h"

#include <errno.h>
#include <string.h>

#include "dreamcast/file_disc.h"
#ifdef DOTR_DATA_AFS
#include "dreamcast/data_afs.h"
#define DOTR_DEFINE_MODEL_DIGEST
#include "model_digest.h"
#endif

enum { sector_mask = DOTR_MODEL_SECTOR_BYTES - 1, max_file = 0x3ffffff0u };

/* SzFile admits one exact ticket and prevents reentry through its retirement
 * callback. Only the accepted request can write here; rejected readers never
 * clear or inspect this sector. No tail data survives the callback. */
static _Alignas(32) uint8_t tail[DOTR_MODEL_SECTOR_BYTES];

#ifdef DOTR_DATA_AFS
/* The game pumps readers on one thread. Lend one context to a large
 * retired payload, not one context per resident actor. A different owner
 * can still finish independently with its normal verifier. */
static dotr_model_reader_t *hash_owner;
static ovl_sha256_t hash;

static int verify_slice(dotr_model_reader_t *reader) {
    if(!hash_owner) {
        hash_owner = reader;
        ovl_sha256_init(&hash);
    }
    const uint32_t offset = (uint32_t)hash.bytes;
    const uint32_t left = reader->committed - offset;
    ovl_sha256_update(&hash, reader->destination + offset,
                      left > DOTR_MODEL_READ_BYTES ? DOTR_MODEL_READ_BYTES : left);
    if(left > DOTR_MODEL_READ_BYTES)
        return -EAGAIN;
    uint8_t actual[32];
    ovl_sha256_final(&hash, actual);
    hash_owner = NULL;
    return memcmp(actual, reader->extent.sha256, sizeof(actual)) ? -EBADMSG : 0;
}
#endif

static int current(const dotr_model_reader_t *reader, uint32_t generation) {
    return reader && reader->destination && generation && reader->generation == generation;
}

int dotr_model_begin(dotr_model_reader_t *reader, const char *path, uint32_t package_bytes,
                     const dotr_model_extent_t *extent, void *destination, size_t capacity,
                     dotr_model_verify_t verify, uint32_t *generation) {
    if(!reader || !path || !*path || !extent || !destination || !verify || !generation)
        return -EINVAL;
    if(reader->destination)
        return -EBUSY;
    if(reader->generation == UINT32_MAX)
        return -EOVERFLOW;

    if((uintptr_t)destination & 31u)
        return -EINVAL;
    uint32_t offset = extent->offset;
#ifdef DOTR_DATA_AFS
    int located = dotr_data_afs_resolve(path, package_bytes, offset,
        extent->logical_bytes, extent->stored_bytes, &offset);
    if(located < 0) return located;
#endif
    if(!extent->logical_bytes || extent->logical_bytes > extent->stored_bytes ||
       extent->stored_bytes - extent->logical_bytes > sector_mask ||
       ((package_bytes | offset | extent->stored_bytes) & sector_mask) ||
       package_bytes > max_file || offset > package_bytes ||
       extent->stored_bytes > package_bytes - offset)
        return -EINVAL;
    if(capacity < extent->logical_bytes)
        return -ENOSPC;

    uintptr_t start = (uintptr_t)destination;
    uintptr_t owner = (uintptr_t)reader;
    uint32_t writable = capacity >= extent->stored_bytes ? extent->stored_bytes : extent->logical_bytes;
    if(writable > UINTPTR_MAX - start ||
       (start < owner + sizeof(*reader) && owner < start + writable))
        return -EINVAL;

    reader->extent = *extent;
    reader->extent.offset = offset;
    reader->path = path;
    reader->package_bytes = package_bytes;
    reader->destination = destination;
    reader->verify = verify;
    reader->committed = 0;
    reader->direct_bytes = writable & ~(uint32_t)sector_mask;
    reader->result = -EAGAIN;
    *generation = ++reader->generation;
    return 0;
}

static void read_complete(void *context, uint32_t ticket, int transferred) {
    dotr_model_reader_t *reader = context;
    if(ticket != reader->file_ticket)
        return;

    reader->file_ticket = 0;
    if(transferred < 0) {
        reader->result = transferred == -EAGAIN ? -EIO : transferred;
        return;
    }
    if((uint32_t)transferred != reader->read_bytes) {
        reader->result = -EIO;
        return;
    }

    uint32_t remaining = reader->extent.logical_bytes - reader->committed;
    if(remaining < reader->read_bytes) {
        const uint8_t *data = reader->direct_bytes > reader->committed
            ? reader->destination + reader->committed : tail;
        for(uint32_t i = remaining; i < reader->read_bytes; ++i) {
            if(data[i]) {
                reader->result = -EBADMSG;
                return;
            }
        }
        if(data == tail)
            memcpy(reader->destination + reader->committed, tail, remaining);
        reader->committed += remaining;
        return;
    }
    reader->committed += reader->read_bytes;
}

int dotr_model_poll(dotr_model_reader_t *reader, uint32_t generation) {
    if(!current(reader, generation))
        return -EINVAL;
    if(reader->result != -EAGAIN || reader->file_ticket)
        return reader->result;
    if(reader->committed == reader->extent.logical_bytes) {
#ifdef DOTR_DATA_AFS
        if(reader->verify == dotr_model_sha256 && reader->committed > DOTR_MODEL_READ_BYTES &&
           (!hash_owner || hash_owner == reader))
            return reader->result = verify_slice(reader);
#endif
        reader->result = reader->verify(reader->destination, reader->committed,
                                         reader->extent.sha256) ? 0 : -EBADMSG;
        return reader->result;
    }

    /* One logical direct read: KOS splits and requeues at the backend's
     * command boundary. Only a tail without owned padding needs a second ticket. */
    uint32_t bytes = reader->direct_bytes - reader->committed;
    void *buffer = reader->destination + reader->committed;
    if(!bytes) {
        bytes = DOTR_MODEL_SECTOR_BYTES;
        buffer = tail;
    }
    reader->read_bytes = bytes;
    int status = dotr_file_read_exact_sectors(reader->path, reader->package_bytes,
        reader->extent.offset + reader->committed, buffer, bytes, read_complete,
        reader, &reader->file_ticket);
    if(status < 0 && status != -EBUSY && status != -EAGAIN)
        reader->result = status;
    return reader->result;
}

int dotr_model_cancel(dotr_model_reader_t *reader, uint32_t generation) {
    if(!current(reader, generation))
        return -EINVAL;
    if(reader->result != -EAGAIN)
        return -EALREADY;
    if(reader->file_ticket)
        return dotr_file_cancel_exact(reader->file_ticket);
#ifdef DOTR_DATA_AFS
    if(hash_owner == reader)
        hash_owner = NULL;
#endif
    reader->result = -ECANCELED;
    return 0;
}

int dotr_model_acquire(dotr_model_reader_t *reader, uint32_t generation,
                       const void **data, size_t *bytes) {
    if(!current(reader, generation) || !data || !bytes)
        return -EINVAL;
    if(reader->result)
        return reader->result;
    if(reader->leased)
        return -EBUSY;
    reader->leased = 1;
    *data = reader->destination;
    *bytes = reader->extent.logical_bytes;
    return 0;
}

int dotr_model_release(dotr_model_reader_t *reader, uint32_t generation) {
    if(!current(reader, generation) || !reader->leased)
        return -EINVAL;
    reader->leased = 0;
    reader->destination = NULL;
    return 0;
}

int dotr_model_discard(dotr_model_reader_t *reader, uint32_t generation) {
    if(!current(reader, generation))
        return -EINVAL;
    if(reader->result == -EAGAIN || reader->leased)
        return -EBUSY;
    reader->destination = NULL;
    return 0;
}
