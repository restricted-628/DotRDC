/* Exercise the game's shared archive cursors with a controlled G1 lifetime. */
#include <dc/fs_iso9660.h>
#include <dc/pvr/pvr_regs.h>
#include <kos/fs.h>
#include <errno.h>
#include <string.h>
#include "dreamcast/file_disc.h"
#include "vram_read.h"

static volatile unsigned checks, failures;
static int opens, closes, cursor, busy, delayed, cancelled;
static void check(int ok) { ++checks; failures += !ok; }
int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }

file_t fs_open(const char *path, int mode) {
    check(!strncmp(path, "/cd/DATA/", 9));
    return ++opens;
}
int fs_close(file_t fd) {
    check(fd != busy);
    ++closes;
    return 0;
}
off_t fs_seek(file_t fd, off_t off, int whence) {
    check(fd != busy && whence == SEEK_SET);
    return cursor = off;
}
int fs_iso9660_get_file_info(file_t fd, iso9660_file_info_t *info) {
    *info = (iso9660_file_info_t){.size=4096, .sector_count=2,
                                  .extent_lba=30, .extent_fad=180};
    return 0;
}
fs_iso9660_backend_t fs_iso9660_get_backend(void) {
    return FS_ISO9660_BACKEND_DIRECT;
}
cdrom_request_t *fs_iso9660_read_direct_async(file_t fd, void *dst, size_t sectors,
        uint32_t timeout, cdrom_request_callback_t cb, void *ctx) {
    check(!busy && sectors == 1);
    busy = fd;
    return (cdrom_request_t *)&busy;
}
int cdrom_request_get_status(const cdrom_request_t *req, cdrom_request_status_t *s) {
    *s = (cdrom_request_status_t){.state=CDROM_REQUEST_COMPLETE,
        .backend=CDROM_REQUEST_BACKEND_DIRECT, .requested_bytes=2048,
        .data_bytes=2048, .completed_bytes=2048, .io_bytes=2048,
        .io_completed_bytes=2048};
    return 0;
}
int cdrom_request_cancel(cdrom_request_t *req) { ++cancelled; return 0; }
int cdrom_request_destroy(cdrom_request_t *req) {
    if(delayed) { delayed=0; return -1; }
    busy=0;
    return 0;
}

__attribute__((noinline)) void handle_result(void) { __asm__ volatile("nop"); }

int main(void) {
    dotr_vram_read_t r={0};
    const char *path="/cd/DATA/MODEL.AFS";
    void *dst=(void *)PVR_RAM_INT_BASE;
    for(unsigned i=0;i<80;i++) {
        int fd=dotr_asset_open(path+4);
        check(fd==1);
        dotr_asset_release(fd,1);
        int offset=i&1 ? 0 : 2048;
        check(!dotr_vram_read_range_begin(&r,path,4096,offset,dst,2048,2048));
        check(cursor==offset && busy==fd);
        check(!dotr_vram_read_poll(&r,NULL));
    }
    check(opens==1 && !closes);
    check(!dotr_vram_read_range_begin(&r,path,4096,2048,dst,2048,2048));
    dotr_vram_read_cancel(&r);
    delayed=1;
    check(dotr_vram_read_poll(&r,NULL)==-EAGAIN && busy==1);
    int fd=dotr_asset_open(path+4);
    check(fd==2);
    dotr_asset_release(fd,1);
    dotr_asset_shutdown();
    check(closes==1 && cancelled==1);
    check(dotr_vram_read_poll(&r,NULL)==-ECANCELED && closes==2);
    check(dotr_vram_read_begin(&r,path,dst,2048,2048)==-EINVAL);
    check(opens==3 && closes==3);
    dotr_asset_release(dotr_asset_open(path+4),1);
    dotr_asset_release(dotr_asset_open("DATA/MONSTER.AFS"),1);
    dotr_asset_release(dotr_asset_open("DATA/ACTORS.BIN"),1);
    check(opens==6 && closes==3);
    dotr_asset_shutdown();
    check(opens==closes);
    handle_result();
    return failures!=0;
}
