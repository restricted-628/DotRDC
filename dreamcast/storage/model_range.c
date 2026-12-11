#include "model_range.h"

#include <errno.h>
#include <string.h>

#include "dreamcast/file_disc.h"
#ifdef DOTR_DATA_AFS
#include "dreamcast/data_afs.h"
#endif

enum { sector_mask = DOTR_MODEL_SECTOR_BYTES - 1, max_file = 0x3ffffff0u };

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
    if(extent->logical_bytes > UINTPTR_MAX - start ||
       (start < owner + sizeof(*reader) && owner < start + extent->logical_bytes))
        return -EINVAL;

    reader->extent = *extent;
    reader->extent.offset = offset;
    reader->path = path;
    reader->package_bytes = package_bytes;
    reader->destination = destination;
    reader->verify = verify;
    reader->committed = 0;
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
    if(remaining < DOTR_MODEL_SECTOR_BYTES) {
        for(uint32_t i = remaining; i < DOTR_MODEL_SECTOR_BYTES; ++i) {
            if(reader->tail[i]) {
                reader->result = -EBADMSG;
                return;
            }
        }
        memcpy(reader->destination + reader->committed, reader->tail, remaining);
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
        reader->result = reader->verify(reader->destination, reader->committed,
                                         reader->extent.sha256) ? 0 : -EBADMSG;
        return reader->result;
    }

    uint32_t remaining = reader->extent.logical_bytes - reader->committed;
    uint32_t sectors = remaining & ~(uint32_t)sector_mask;
    void *buffer = reader->destination + reader->committed;
    if(sectors > DOTR_MODEL_READ_BYTES)
        sectors = DOTR_MODEL_READ_BYTES;
    if(!sectors) {
        sectors = DOTR_MODEL_SECTOR_BYTES;
        buffer = reader->tail;
    }
    reader->read_bytes = sectors;
    int status = dotr_file_read_exact_sectors(reader->path, reader->package_bytes,
        reader->extent.offset + reader->committed, buffer, sectors, read_complete,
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
