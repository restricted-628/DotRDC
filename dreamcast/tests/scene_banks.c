/* Real libOVL + private media. Only the disc and device allocations are simulated. */
#include "scene_bank.h"
#include <dc/fs_iso9660.h>
#include <kos/thread.h>
#include <kos/timer.h>
#include <errno.h>
#include <string.h>

#define ASSET(name, file) \
    extern const uint8_t name[]; \
    __asm__(".section .rodata\n.balign 32\n_" #name ":\n.incbin \"" file "\"\n.text")
ASSET(stone, "DATA/CAMSTONE.AFS");
ASSET(title, "UI/TITLE.PVR");
ASSET(simon, "UI/CAMSELIM.PVR");
ASSET(kaiba, "UI/CAMKAIBA.PVR");
ASSET(windows, "UI/DUELHUD.PVR");
ASSET(name_font, "UI/CAMNAME.PVR");
ASSET(tiles, "UI/NAMETILE.PVR");
ASSET(map_font, "UI/MAPFONT.PVR");
#ifdef DOTR_DUEL_BANKS
ASSET(curse, "UI/DUELCRS.PVR");
ASSET(numerals, "UI/DUELNUM.PVR");
ASSET(fan, "UI/DUELFAN.PVR");
ASSET(seals, "UI/SEALS.PVR");
#endif

typedef struct {
    const dotr_scene_recipe_t *recipe;
    const uint8_t *image;
    unsigned prefix, colors, bytes, count;
} fixture_t;
static const fixture_t cases[] = {
    {&dotr_bank_title, title, 2048, 2048, 354304, 7},
    {&dotr_bank_stone, stone, 4096, 1024, 495616, 9},
    {&dotr_bank_simon, simon, 0, 0, 131072, 1},
    {&dotr_bank_kaiba, kaiba, 0, 0, 131072, 1},
    {&dotr_bank_windows, windows, 2048, 2048, 133120, 2},
    {&dotr_bank_name, name_font, 2048, 64, 34816, 1},
    {&dotr_bank_tiles, tiles, 2048, 1024, 18432, 1},
    {&dotr_bank_map_font, map_font, 0, 0, 131072, 1},
#ifdef DOTR_DUEL_BANKS
    {&dotr_bank_curse, curse, 2048, 127*4, 6144, 2},
    {&dotr_bank_numerals, numerals, 2048, 16*4, 4096, 1},
    {&dotr_bank_fan, fan, 0, 0, 4096, 2},
    {&dotr_bank_seals, seals, 0, 0, 49152, 2},
#endif
};
static _Alignas(32) uint8_t vram[491520], heap[1024], prefix[4096], palette[2048];
static unsigned used, reserved, opened, offset, pending, allocated, requests;
static bool delayed, short_read, refuse;
static const fixture_t *test;
static uint8_t *target;
volatile unsigned checks, failures, first, peak, total;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)
int *__errno(void) { static int error; return &error; }
int inside_int;
kthread_t *thd_current;
void thd_pass(void) { CHECK(false); }
timer_val_t __dreamcast_get_ticks(void) { return (timer_val_t){0}; }

void *calloc(size_t n, size_t size) {
    CHECK(!used && n && size <= sizeof(heap)/n);
    if(used || !n || size > sizeof(heap)/n) return NULL;
    used = n*size;
    if(used > peak) peak = used;
    return memset(heap,0,used);
}
void *aligned_alloc(size_t alignment, size_t bytes) {
    CHECK(alignment == 32 && !reserved && bytes == test->prefix && bytes <= sizeof(prefix));
    if(reserved || bytes > sizeof(prefix)) return NULL;
    reserved = bytes;
    if(used+reserved > peak) peak = used+reserved;
    return prefix;
}
void free(void *p) {
    if(!p) return;
    if(p == prefix) { CHECK(reserved && !pending); reserved = 0; return; }
    CHECK(p == heap && used && !pending);
    used = 0;
}
fs_iso9660_backend_t fs_iso9660_get_backend(void) { return FS_ISO9660_BACKEND_DIRECT; }
file_t fs_open(const char *path, int mode) {
    CHECK(!opened && !strcmp(path,test->recipe->path) && mode == 0);
    ++opened;
    return 7;
}
int fs_close(file_t fd) { CHECK(fd == 7 && opened && !pending); --opened; return 0; }
ssize_t fs_total(file_t fd) { CHECK(fd == 7); return test->bytes; }
off_t fs_seek(file_t fd, off_t at, int whence) {
    CHECK(fd == 7 && whence == 0 && !pending);
    return offset = at;
}
cdrom_request_t *fs_iso9660_read_direct_async(file_t fd, void *dst, size_t sectors, uint32_t timeout,
                                               cdrom_request_callback_t cb, void *data) {
    CHECK(fd == 7 && !pending && !cb && !data && timeout == 3000);
    CHECK(sectors && offset + sectors*2048 <= test->bytes);
    if(offset < test->prefix)
        CHECK(dst == prefix && !offset && sectors*2048 == test->prefix);
    else
        CHECK(dst == vram + (offset - test->prefix));
    pending = sectors*2048;
    target = dst;
    ++requests;
    return (cdrom_request_t *)&pending;
}
int cdrom_request_get_status(const cdrom_request_t *r, cdrom_request_status_t *s) {
    CHECK(r == (void *)&pending && pending);
    memcpy(target,test->image+offset,pending);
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

int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h,
                          pvr_txr_surface_format_t fmt, pvr_txr_surface_layout_t layout,
                          bool mip) {
    CHECK(!s->vram && !mip && layout == PVR_TXR_SURFACE_TWIDDLED);
    unsigned bytes = w*h*(fmt == PVR_TXR_SURFACE_PAL4BPP ? 4 :
                          fmt == PVR_TXR_SURFACE_PAL8BPP ? 8 : 16)/8;
    CHECK(bytes && allocated + bytes <= sizeof(vram));
    if((refuse && allocated) || bytes > sizeof(vram)-allocated) {
        errno = ENOMEM;
        return -1;
    }
    *s = (pvr_txr_surface_t){.vram=(pvr_ptr_t)(vram+allocated), .width=w, .height=h,
        .byte_size=bytes, .capacity=bytes, .format=fmt, .layout=layout};
    allocated += bytes;
    return 0;
}
static pvr_txr_surface_t surfaces[9];
static dotr_scene_writer_t writer;
static int step(void) {
    return dotr_scene_bank_step(&writer, test->recipe, surfaces, test->count,
                                test->colors ? palette : NULL, test->colors);
}
static int load(void) {
    int rc = -EAGAIN;
    for(unsigned i=0; i<70 && rc == -EAGAIN; ++i) rc = step();
    return rc;
}
static void reset(void) {
    CHECK(!used && !reserved && !opened && !pending && !writer.bank);
    memset(surfaces, 0, sizeof(surfaces));
    memset(palette, 0xa5, sizeof(palette));
    allocated = requests = offset = 0;
    delayed = short_read = refuse = false;
}
__attribute__((noinline)) void bank_result(void) { __asm__ volatile("" ::: "memory"); }
int main(void) {
    for(unsigned i=0; i<sizeof(cases)/sizeof(*cases); ++i) {
        test = &cases[i];
        reset();
        /* Name entry has already allocated both textures before its first poll. */
        if(test->recipe == &dotr_bank_name || test->recipe == &dotr_bank_tiles) {
            const unsigned side = test->recipe == &dotr_bank_name ? 256 : 128;
            CHECK(!pvr_txr_surface_alloc(surfaces, side, side, test->recipe->format,
                                         PVR_TXR_SURFACE_TWIDDLED, false));
        }
        CHECK(!load());
        CHECK(requests == test->count + !!test->prefix);
        CHECK(allocated == test->bytes - test->prefix);
        CHECK(!memcmp(vram, test->image + test->prefix, allocated));
        if(test->colors)
            CHECK(!memcmp(palette, test->image + (test->prefix == 4096 ? 2048 : 0), test->colors));
        total += requests;
    }
#ifdef DOTR_DUEL_BANKS
    CHECK(total == 37);
#else
    CHECK(total == 28);
#endif
    test = &cases[0];
    reset();
    CHECK(step() == -EAGAIN && pending == 2048);
    CHECK(step() == -EAGAIN && !pending);
    CHECK(step() == -EAGAIN && pending);
    delayed = true;
    CHECK(dotr_scene_bank_drain(&writer) == -EAGAIN && pending && allocated && writer.bank);
    delayed = false;
    CHECK(!dotr_scene_bank_drain(&writer));
    reset();
    short_read = true;
    CHECK(load() == -EIO && palette[0] == 0xa5);
    CHECK(!dotr_scene_bank_drain(&writer));
    reset();
    refuse = true;
    CHECK(load() == -ENOMEM && !requests && allocated);
    CHECK(!dotr_scene_bank_drain(&writer));
    reset();
    bank_result();
    return 0;
}
