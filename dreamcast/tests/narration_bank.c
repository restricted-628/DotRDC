/* Link real libOVL with a controlled drive and six final PVR allocations. */
#include "campaign_narration.h"
#include <dc/fs_iso9660.h>
#include <kos/thread.h>
#include <kos/timer.h>
#include <errno.h>
#include <string.h>

extern const uint8_t image[];
__asm__(".section .rodata\n.balign 32\n_image:\n.incbin \"UI/CAMNARR.PVR\"\n.text");
static _Alignas(32) uint8_t vram[851968], heap[1024];
static dotr_campaign_narration_t owner;
static unsigned allocated, released, offset, pending, requests, headers, opens, used;
static bool delayed, short_read, refused;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)
int *__errno(void) { static int error; return &error; }
int inside_int;
kthread_t *thd_current;
void thd_pass(void) { CHECK(false); }
timer_val_t __dreamcast_get_ticks(void) { return (timer_val_t){0}; }

void *calloc(size_t n, size_t size) {
    CHECK(!used && n && size <= sizeof(heap)/n);
    if(used || !n || size > sizeof(heap)/n) return NULL;
    used = n * size;
    return memset(heap, 0, used);
}
void *aligned_alloc(size_t alignment, size_t bytes) {
    (void)alignment; (void)bytes;
    CHECK(false);
    return NULL;
}
void free(void *p) {
    if(!p) return;
    CHECK(p == heap && used);
    used = 0;
}
fs_iso9660_backend_t fs_iso9660_get_backend(void) { return FS_ISO9660_BACKEND_DIRECT; }
file_t fs_open(const char *path, int mode) {
    CHECK(!opens && !strcmp(path, "/cd/UI/CAMNARR.PVR") && mode == 0);
    ++opens;
    return 7;
}
int fs_close(file_t fd) { CHECK(fd == 7 && opens && !pending); --opens; return 0; }
ssize_t fs_total(file_t fd) { CHECK(fd == 7); return sizeof(vram); }
off_t fs_seek(file_t fd, off_t at, int whence) {
    CHECK(fd == 7 && whence == 0 && !pending);
    return offset = at;
}
cdrom_request_t *fs_iso9660_read_direct_async(file_t fd, void *dst, size_t sectors, uint32_t timeout,
                                               cdrom_request_callback_t cb, void *data) {
    CHECK(fd == 7 && !pending && !cb && !data && timeout == 3000);
    CHECK(dst == vram + offset && sectors && offset + sectors*2048 <= sizeof(vram));
    pending = sectors * 2048;
    ++requests;
    return (cdrom_request_t *)&pending;
}
int cdrom_request_get_status(const cdrom_request_t *r, cdrom_request_status_t *s) {
    CHECK(r == (void *)&pending && pending);
    memcpy(vram+offset, image+offset, pending);
    unsigned actual = short_read ? pending - 1 : pending;
    *s = (cdrom_request_status_t){.state=CDROM_REQUEST_COMPLETE, .completed_bytes=actual,
        .data_bytes=pending, .io_completed_bytes=pending};
    return 0;
}
int cdrom_request_cancel(cdrom_request_t *r) { CHECK(r == (void *)&pending); return 0; }
int cdrom_request_destroy(cdrom_request_t *r) {
    CHECK(r == (void *)&pending && pending);
    if(delayed) { errno = EBUSY; return -1; }
    pending = 0;
    return 0;
}
int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h, pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout, bool mip) {
    CHECK(!s->vram && h == 256 && fmt == PVR_TXR_SURFACE_ARGB1555 &&
          layout == PVR_TXR_SURFACE_TWIDDLED && !mip);
    if(refused && allocated) { errno = ENOMEM; return -1; }
    CHECK(allocated + 2*w*h <= sizeof(vram));
    s->vram = (pvr_ptr_t)(vram+allocated);
    s->byte_size = s->capacity = w*h*2;
    allocated += s->byte_size;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(!pending);
    if(s->vram) released += s->byte_size;
    memset(s, 0, sizeof(*s));
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    CHECK(s->vram);
    return PVR_TXRFMT_ARGB1555;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c, pvr_list_t list, int fmt, int w, int h,
                      pvr_ptr_t address, pvr_filter_mode_t filter) {
    CHECK(!pending && !opens && owner.token.bank && address == owner.surfaces[headers].vram);
    CHECK(list == PVR_LIST_TR_POLY && fmt == PVR_TXRFMT_ARGB1555 && filter == PVR_FILTER_NONE);
    CHECK((unsigned)(w*h*2) == owner.surfaces[headers].byte_size);
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *dst, const pvr_poly_cxt_t *c) {
    CHECK(dst == owner.headers+headers && c->depth.write == PVR_DEPTHWRITE_DISABLE);
    ++headers;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { (void)r; CHECK(false); }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t v) {
    (void)r; (void)v; CHECK(false); return -EIO;
}
static int load(void) {
    for(int i=0;i<80;++i) {
        int rc = dotr_campaign_narration_poll(&owner,1);
        if(rc != -EAGAIN) return rc;
        CHECK(!headers && !owner.next_read);
    }
    return -ETIMEDOUT;
}
static void close_all(void) {
    CHECK(!dotr_campaign_narration_close(&owner));
    CHECK(!used && !opens && !pending && allocated == released && !owner.bank);
    allocated = released = requests = headers = 0;
}
volatile unsigned bank_bytes;
__attribute__((noinline)) void bank_result(void) { __asm__ volatile("" ::: "memory"); }
int main(void) {
    ovl_bank_stats_t stats;
    CHECK(load() == 0);
    CHECK(headers == 6 && requests == 6 && allocated == sizeof(vram));
    CHECK(!memcmp(image,vram,sizeof(vram)));
    CHECK(!ovl_bank_get_stats(owner.bank,&stats));
    CHECK(stats.direct_bytes == sizeof(vram) && stats.sectors == 416 && stats.ram_bytes == used);
    CHECK(!stats.scratch_bytes && !stats.staged_bytes);
    bank_bytes = used;
    CHECK(!dotr_campaign_narration_poll(&owner,1) && requests == 6);
    CHECK(dotr_campaign_narration_poll(&owner,2) == -ESTALE && !released);
    CHECK(ovl_bank_retire(&owner.bank) < 0 && errno == EBUSY);
    close_all();
    delayed = true;
    CHECK(dotr_campaign_narration_poll(&owner,1) == -EAGAIN && pending);
    CHECK(dotr_campaign_narration_close(&owner) == -EAGAIN && !released && pending);
    delayed = false;
    close_all();
    short_read = true;
    CHECK(load() == -EIO && !headers && !owner.next_read);
    close_all();
    refused = true;
    CHECK(load() == -ENOMEM && !headers && !requests);
    close_all();
    bank_result();
    return 0;
}
