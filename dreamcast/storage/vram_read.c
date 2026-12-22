#include "vram_read.h"
#ifdef DOTR_DATA_AFS
#include "dreamcast/file_disc.h"
#endif

#include <dc/fs_iso9660.h>
#include <dc/pvr/pvr_regs.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>

enum { cooked_sector_bytes = 2048, read_timeout_ms = 3000 };

static int file_extent(file_t fd, size_t bytes) {
    iso9660_file_info_t info;
    if(fs_iso9660_get_file_info(fd, &info) < 0)
        return errno ? -errno : -EIO;

    if(info.size != bytes || info.sector_count != bytes / cooked_sector_bytes +
            (bytes % cooked_sector_bytes != 0) ||
        info.flags & (ISO9660_FILE_DIRECTORY | ISO9660_FILE_MULTI_EXTENT) ||
        info.ext_attr_length || info.file_unit_size || info.interleave_gap ||
        !info.extent_lba || (uint64_t)info.extent_lba + 150u != info.extent_fad ||
        (uint64_t)info.extent_fad + info.sector_count - 1u > UINT32_MAX)
        return -EINVAL;

    return 0;
}

int dotr_vram_read_begin(dotr_vram_read_t *read, const char *path,
                         void *vram, size_t bytes, size_t capacity) {
    return dotr_vram_read_range_begin(read, path, bytes, 0, vram, bytes, capacity);
}

int dotr_vram_read_range_begin(dotr_vram_read_t *read, const char *path,
                               size_t file_bytes, size_t offset, void *vram,
                               size_t bytes, size_t capacity) {
    uintptr_t start = (uintptr_t)vram;
    uintptr_t limit = PVR_RAM_INT_TOP;
    if(!read || !path || strncmp(path, "/cd/", 4) || !path[4] ||
        !bytes || bytes % cooked_sector_bytes || bytes > capacity ||
        offset % cooked_sector_bytes || offset > INT32_MAX ||
        offset > file_bytes || bytes > file_bytes - offset ||
        start & 31u || start < PVR_RAM_INT_BASE || start >= limit ||
        capacity > limit - start)
        return -EINVAL;
    if(read->request)
        return -EBUSY;

#ifdef DOTR_DATA_AFS
    file_t fd = dotr_asset_open(path + 4);
#else
    file_t fd = fs_open(path, O_RDONLY);
#endif
    if(fd == FILEHND_INVALID)
        return errno ? -errno : -EIO;
    int error = file_extent(fd, file_bytes);
    /* Mount locks the backend. Never feed this VRAM pointer to BIOS. */
    if(!error && fs_iso9660_get_backend() != FS_ISO9660_BACKEND_DIRECT)
        error = -ENOTSUP;

    if(!error) {
        off_t pos = fs_seek(fd, (off_t)offset, SEEK_SET);
        if(pos != (off_t)offset)
            error = pos < 0 && errno ? -errno : -EIO;
    }
    if(!error) {
        cdrom_request_t *request = fs_iso9660_read_direct_async(
            fd, vram, bytes / cooked_sector_bytes, read_timeout_ms, NULL, NULL);
        if(request) {
            *read = (dotr_vram_read_t){
                .request = request, .destination = vram, .bytes = bytes,
                .file_bytes = file_bytes, .fd = fd
            };
            return 0;
        }
        error = errno ? -errno : -EIO;
    }

#ifdef DOTR_DATA_AFS
    dotr_asset_release(fd, 0);
#else
    fs_close(fd);
#endif
    return error;
}

int dotr_vram_read_poll(dotr_vram_read_t *read, dotr_vram_verify_t verify) {
    if(!read || !read->request)
        return -EINVAL;
    cdrom_request_status_t status;
    if(cdrom_request_get_status(read->request, &status) < 0 ||
        status.state == CDROM_REQUEST_QUEUED || status.state == CDROM_REQUEST_RUNNING ||
        cdrom_request_destroy(read->request) < 0)
        return -EAGAIN;

    size_t bytes = read->bytes;
    int error;
    if(read->cancelled)
        error = -ECANCELED;
    else if(status.state != CDROM_REQUEST_COMPLETE ||
            status.backend != CDROM_REQUEST_BACKEND_DIRECT ||
            status.requested_bytes != bytes || status.data_bytes != bytes ||
            status.completed_bytes != bytes || status.io_bytes != bytes ||
            status.io_completed_bytes != bytes)
        error = status.error ? -status.error : -EIO;
    else {
        error = verify ? verify(read->destination) : 0;
        if(!error)
            error = file_extent(read->fd, read->file_bytes);
    }

#ifdef DOTR_DATA_AFS
    dotr_asset_release(read->fd, !error);
#else
    fs_close(read->fd);
#endif
    *read = (dotr_vram_read_t){0};
    return error == -EAGAIN || error == -EINPROGRESS ? -EBUSY : error;
}

void dotr_vram_read_cancel(dotr_vram_read_t *read) {
    if(read && read->request && !read->cancelled) {
        read->cancelled = 1;
        cdrom_request_cancel(read->request);
    }
}
