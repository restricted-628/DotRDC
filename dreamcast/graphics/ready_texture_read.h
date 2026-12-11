#ifndef DOTR_GRAPHICS_READY_TEXTURE_READ_H
#define DOTR_GRAPHICS_READY_TEXTURE_READ_H

#include "model_range.h"
#include "sha256.h"
#include "vram_read.h"
#ifdef DOTR_DATA_AFS
#include "dreamcast/data_afs.h"
#endif

#include <dc/pvr.h>
#include <errno.h>
#include <string.h>

/* The unsampled allocation must own every transferred sector byte.
 * A padded member also retains its padding inside that allocation. */
static inline int dotr_ready_texture_begin(dotr_vram_read_t *read, const char *path,
                                           size_t file_bytes, const dotr_model_extent_t *extent,
                                           void *dest, size_t capacity) {
    if(!extent->logical_bytes || (extent->logical_bytes & 31u) ||
       extent->logical_bytes > extent->stored_bytes ||
       extent->stored_bytes - extent->logical_bytes >= 2048u)
        return -EINVAL;
    uint32_t offset = extent->offset;
#ifdef DOTR_DATA_AFS
    int rc = dotr_data_afs_resolve(path, file_bytes, offset, extent->logical_bytes,
                                   extent->stored_bytes, &offset);
    if(rc < 0) return rc;
#endif
    return dotr_vram_read_range_begin(read, path, file_bytes, offset, dest,
                                    extent->stored_bytes, capacity);
}

/* The reader already checked exact transfer and final file generation.
 * Hash the retired VRAM slice through aligned 32-bit reads. Keep this small
 * scratch private to the check and keep the destination unpublished. */
static inline int dotr_ready_texture_poll(dotr_vram_read_t *read,
                                           const dotr_model_extent_t *extent) {
    const volatile uint32_t *source = read->destination;
    const size_t bytes = read->bytes;
    const int status = dotr_vram_read_poll(read, NULL);
    if(status < 0)
        return status;
    if(bytes != extent->stored_bytes || (bytes & 31u))
        return -EBADMSG;

    uint32_t block[32];
    uint8_t digest[32];
    ovl_sha256_t sha;
    ovl_sha256_init(&sha);
    const size_t logical = extent->logical_bytes;
    for(size_t offset=0; offset<logical; offset+=sizeof(block)) {
        size_t count=(logical-offset)/sizeof(*block);
        if(count>sizeof(block)/sizeof(*block))
            count=sizeof(block)/sizeof(*block);
        for(size_t word=0; word<count; ++word)
            block[word]=*source++;
        ovl_sha256_update(&sha, block, count*sizeof(*block));
    }
    for(size_t offset = logical; offset < bytes; offset += sizeof(*source)) {
        if(*source++)
            return -EBADMSG;
    }
    ovl_sha256_final(&sha, digest);
    return memcmp(digest, extent->sha256, sizeof(digest)) ? -EBADMSG : 0;
}

static inline int dotr_ready_texture_step(dotr_vram_read_t *read, const char *path,
                                          size_t file_bytes, const dotr_model_extent_t *extent,
                                          pvr_txr_surface_t *surface, size_t offset) {
    if(read->request)
        return dotr_ready_texture_poll(read, extent);
    if(!surface->vram || offset >= surface->capacity ||
       offset >= surface->byte_size || extent->logical_bytes > surface->byte_size - offset)
        return -ERANGE;
    const int status = dotr_ready_texture_begin(read, path, file_bytes, extent,
        (uint8_t *)surface->vram + offset, surface->capacity - offset);
    return status == 0 || status == -EBUSY ? -EAGAIN : status;
}

/* Ordinary twiddled surfaces with a sector tail use caller-owned backing.
 * Release the bind before freeing that storage. */
static inline int dotr_ready_texture_alloc(pvr_txr_surface_t *surface, pvr_ptr_t *backing,
                                           unsigned width, unsigned height,
                                           pvr_txr_surface_format_t format,
                                           const dotr_model_extent_t *extent) {
    if(extent->stored_bytes == extent->logical_bytes) {
        if(pvr_txr_surface_alloc(surface, width, height, format, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -EIO;
    } else {
        *backing = pvr_mem_malloc(extent->stored_bytes);
        if(!*backing)
            return -ENOMEM;
        if(pvr_txr_surface_bind(surface, *backing, extent->stored_bytes, width, height, format,
                                PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -EIO;
    }
    return surface->byte_size == extent->logical_bytes ? 0 : -EBADMSG;
}

static inline void dotr_ready_texture_release(pvr_txr_surface_t *surface, pvr_ptr_t *backing) {
    if(surface->vram)
        pvr_txr_surface_release(surface);
    if(*backing) {
        pvr_mem_free(*backing);
        *backing = NULL;
    }
}

static inline int dotr_ready_texture_drain(dotr_vram_read_t *read) {
    if(!read->request)
        return 0;
    dotr_vram_read_cancel(read);
    return dotr_vram_read_poll(read, NULL) == -EAGAIN ? -EAGAIN : 0;
}

#endif
