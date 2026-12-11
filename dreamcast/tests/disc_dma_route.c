/* Link with kos_disc.c and section GC. No drive or DMA engine is modeled. */
#include <dc/fs_iso9660.h>
#include <kos/fs.h>
#include <stddef.h>
#include <stdio.h>
#include "dreamcast/file_disc.h"

static unsigned char buffer[4096] __attribute__((aligned(32)));
static int seek_error, seeks, direct, partial, refuse;
static size_t units;
static void *target;
static off_t pos;
static char token;
volatile unsigned checks, failures;
static void check(int ok) { ++checks; if (!ok) ++failures; }
off_t fs_seek(file_t fd, off_t offset, int whence) {
    ++seeks; check(fd == 3 && whence == SEEK_SET && offset == pos);
    return seek_error ? -1 : offset;
}
static cdrom_request_t *record(file_t fd, void *dst, size_t n, uint32_t t,
                               cdrom_request_callback_t cb, void *arg) {
    check(fd == 3 && dst == target && n == units && !t && !cb && !arg);
    return refuse ? NULL : (cdrom_request_t *)&token;
}
cdrom_request_t *fs_iso9660_read_direct_async(file_t fd, void *dst, size_t n,
        uint32_t t, cdrom_request_callback_t cb, void *arg) {
    ++direct; return record(fd, dst, n, t, cb, arg);
}
cdrom_request_t *fs_iso9660_read_async(file_t fd, void *dst, size_t n,
        uint32_t t, cdrom_request_callback_t cb, void *arg) {
    ++partial; return record(fd, dst, n, t, cb, arg);
}
static void run_case(unsigned off, void *dst, unsigned bytes, int sector_api) {
    pos = off; target = dst; units = sector_api ? bytes / 2048u : bytes;
    seeks = direct = partial = 0;
    void *r = dotr_disc_submit(3, off, dst, bytes);
    check(r == (seek_error || refuse ? NULL : &token));
    check(seeks == 1 && direct == (!seek_error && sector_api) &&
          partial == (!seek_error && !sector_api));
}
__attribute__((noinline)) void route_result(void) { __asm__ volatile(""); }
int main(void) {
    run_case(0, buffer, 2048, 1); run_case(4096, buffer, 4096, 1);
    run_case(1, buffer, 2048, 0); run_case(0, buffer + 1, 2048, 0);
    run_case(2048, buffer, 2047, 0); run_case(0, buffer, 0, 0);
    refuse = 1; run_case(0, buffer, 2048, 1);
    seek_error = 1; run_case(2048, buffer, 2048, 1);
    route_result(); return failures != 0;
}
