/* Link with kos_disc.c and section GC. No drive or DMA engine is modeled. */
#include <dc/fs_iso9660.h>
#include <kos/fs.h>
#include <stddef.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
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
static const char *want_name="/cd/DATA/TABLE.AFS", *sound_dir;
static int opens, closes, sync_calls, byte_calls, size=8192, sync_result=4096, close_rc;
static int status_rc, destroy_rc, destroys;
static cdrom_request_state_t state;
static unsigned available;
char *getenv(const char *k){check(!strcmp(k,"SDDIR"));return (char *)sound_dir;}
file_t fs_open(const char *p,int f){
    ++opens;check(!strcmp(p,want_name) && f==O_RDONLY);return 3;
}
int fs_close(file_t fd){++closes;check(fd==3);return close_rc;}
ssize_t fs_total(file_t fd){check(fd==3);return size;}
ssize_t fs_iso9660_read_direct(file_t fd,void *p,size_t sectors){
    ++sync_calls;check(fd==3 && p==buffer && sectors==2);return sync_result;
}
ssize_t fs_read(file_t fd,void *p,size_t bytes){
    check(fd==3 && p==buffer+1+byte_calls && bytes==3u-(unsigned)byte_calls);
    ++byte_calls;return 1;
}
int cdrom_request_get_status(const cdrom_request_t *r,cdrom_request_status_t *out){
    check((void *)r==&token);
    if(!status_rc){out->state=state;out->data_bytes=available;}
    return status_rc;
}
int cdrom_request_destroy(cdrom_request_t *r){check((void *)r==&token);++destroys;return destroy_rc;}
static void metadata(void) {
    check(dotr_disc_read_prefix("DATA/TABLE.AFS",8192,buffer,4096));
    sync_result=2048;check(!dotr_disc_read_prefix("DATA/TABLE.AFS",8192,buffer,4096));
    sync_result=-1;check(!dotr_disc_read_prefix("DATA/TABLE.AFS",8192,buffer,4096));
    size=4096;check(!dotr_disc_read_prefix("DATA/TABLE.AFS",8192,buffer,4096));
    check(sync_calls==3 && !byte_calls && opens==4 && closes==4);
    size=8192;check(dotr_disc_read_prefix("DATA/TABLE.AFS",8192,buffer+1,3));
    check(sync_calls==3 && byte_calls==3);
    close_rc=-1;sync_result=4096;check(!dotr_disc_read_prefix("DATA/TABLE.AFS",8192,buffer,4096));
    close_rc=0;want_name="/cd/env00023.env";check(dotr_sound_file_exists("env00023.env"));
    sound_dir="SOUND";want_name="/cd/SOUND/env00023.env";check(dotr_sound_file_exists("env00023.env"));
    check(!dotr_sound_file_exists("../escape") && !dotr_sound_file_exists(""));
    static char long_name[258];memset(long_name,'X',sizeof(long_name)-1);
    check(!dotr_sound_file_exists(long_name) && opens==8 && closes==8);
}
static void retirement(void) {
    status_rc=-1;check(!dotr_disc_retire(&token,2048));
    status_rc=0;state=CDROM_REQUEST_QUEUED;check(!dotr_disc_retire(&token,2048));
    state=CDROM_REQUEST_RUNNING;check(!dotr_disc_retire(&token,2048) && !destroys);
    state=CDROM_REQUEST_COMPLETE;available=2048;destroy_rc=-1;check(!dotr_disc_retire(&token,2048));
    destroy_rc=0;check(dotr_disc_retire(&token,2048)==1);
    available=1024;check(dotr_disc_retire(&token,2048)==-1);
    state=CDROM_REQUEST_CANCELLED;check(dotr_disc_retire(&token,2048)==-1 && destroys==4);
}
__attribute__((noinline)) void route_result(void) { __asm__ volatile(""); }
int main(void) {
    run_case(0, buffer, 2048, 1); run_case(4096, buffer, 4096, 1);
    run_case(1, buffer, 2048, 0); run_case(0, buffer + 1, 2048, 0);
    run_case(2048, buffer, 2047, 0); run_case(0, buffer, 0, 0);
    refuse = 1; run_case(0, buffer, 2048, 1);
    seek_error = 1; run_case(2048, buffer, 2048, 1);
    metadata(); retirement();
    route_result(); return failures != 0;
}
