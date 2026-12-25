/* Real title media, asset admission, named sector reader and SHA. Device
 * completions are controlled so reads and render tickets can be delayed. */
#include "title_media.h"
#include "title_chunks.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#include <errno.h>
#include <string.h>

extern const uint8_t title[], roses[];
static dotr_title_media_t media;
static uint8_t pixels[384 * 1024] __attribute__((aligned(32)));
static unsigned used, allocs, frees, reads, palette, mesh, cancels;
static bool pending, busy, corrupt;
static dotr_file_exact_complete_t callback;
static void *cookie;
static pvr_render_stage_t stage;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first=__LINE__; } while(0)

static int verify(const void *data, size_t n, const uint8_t expected[32]) {
    dotr_ram_sha256_t sha;
    uint8_t actual[32];
    dotr_ram_sha256_init(&sha);
    dotr_ram_sha256_update(&sha,data,n);
    dotr_ram_sha256_final(&sha,actual);
    return !memcmp(actual,expected,32);
}

int dotr_file_read_exact_sectors(const char *path, unsigned size, unsigned off, void *dest,
                                 unsigned bytes, dotr_file_exact_complete_t cb, void *ctx,
                                 uint32_t *ticket) {
    CHECK(!callback && bytes==2048 && !((uintptr_t)dest&31u));
    if(!strcmp(path,"UI/TITLE.PVR")) {
        CHECK(!off && size==title_package_bytes && dest==media.assets.palette);
        memcpy(dest,title,bytes);
    } else {
        CHECK(!strcmp(path,"MODEL/TROSES.BIN") && size==34816 && off==32768);
        CHECK(dest==(void *)media.roses.samples && bytes<=sizeof(media.roses.samples));
        memcpy(dest,roses+off,bytes);
    }
    callback=cb;
    cookie=ctx;
    *ticket=12;
    return 0;
}

static void finish_cpu(int result) {
    CHECK(callback!=NULL);
    callback(cookie,12,result);
    callback=NULL;
}
int dotr_file_cancel_exact(uint32_t ticket) {
    CHECK(ticket==12 && callback);
    ++cancels;
    return 0;
}

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,
        pvr_txr_surface_format_t fmt,pvr_txr_surface_layout_t layout,bool mip) {
    unsigned n=w*h*(fmt==PVR_TXR_SURFACE_PAL8BPP ? 1 : 2);
    CHECK(!s->vram && used+n<=sizeof(pixels) && !mip && layout==PVR_TXR_SURFACE_TWIDDLED);
    s->vram=pixels+used;
    s->capacity=s->byte_size=n;
    used+=n;
    ++allocs;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(s->vram && !media.direct.request && !callback);
    memset(s,0,sizeof(*s));
    ++frees;
}

int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *path,size_t size,
        size_t off,void *dest,size_t n,size_t capacity) {
    CHECK(!r->request && capacity>=n && !callback);
    if(busy) { busy=false; return -EBUSY; }
    if(!strcmp(path,"/cd/UI/TITLE.PVR")) {
        CHECK(size==title_package_bytes && off+n<=size && off>=2048);
        CHECK(dest==pixels+off-2048);
        memcpy(dest,title+off,n);
    } else {
        CHECK(!strcmp(path,"/cd/MODEL/TROSES.BIN") && size==34816 && !off && n==16384);
        CHECK(dest==media.texture.vram);
        memcpy(dest,roses,n);
    }
    if(corrupt) *(uint8_t *)dest^=1;
    *r=(dotr_vram_read_t){.request=dest,.destination=dest,.bytes=n};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verify_fn) {
    CHECK(r->request && !verify_fn);
    if(pending) return -EAGAIN;
    int status=r->cancelled ? -ECANCELED : 0;
    memset(r,0,sizeof(*r));
    return status;
}

int pvr_set_pal_entries(uint32_t bank,const uint32_t *data,size_t count) {
    CHECK(!bank && count==512 && data==media.assets.palette && !memcmp(data,title,2048));
    CHECK(!callback && !media.direct.request && media.assets.member==8);
    ++palette;
    return 0;
}
void pvr_set_pal_format(pvr_palfmt_t fmt) { CHECK(fmt==PVR_PAL_ARGB8888); }
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,pvr_render_stage_t *out) {
    CHECK(t->id==23);
    *out=stage;
    return 0;
}
int dotr_rose_pair_open(dotr_rose_pair_t *pair,const void *data,size_t n) {
    CHECK(media.reader.leased && data==media.roses.samples && n==1316);
    CHECK(!memcmp(data,roses+32768,n));
    pair->ready=true;
    ++mesh;
    return 0;
}
int dotr_rose_layers_open(dotr_rose_layers_t *o,const pvr_txr_surface_t *t) {
    CHECK(!media.reader.destination && !media.direct.request && !memcmp(t->vram,roses,16384));
    memset(o->samples,0xab,sizeof(o->samples));
    return 0;
}
int dotr_rose_layers_close(dotr_rose_layers_t *o) { (void)o; return 0; }

__attribute__((noinline)) void title_result(void) { for(;;) {} }

static int poll(bool want_roses) {
    return dotr_title_media_poll(&media,1,0,want_roses,verify);
}
int main(void) {
    CHECK(poll(false)==-EAGAIN && callback);
    CHECK(dotr_title_media_close(&media)==-EAGAIN && cancels==1);
    finish_cpu(-ECANCELED);
    CHECK(!dotr_title_media_close(&media));

    CHECK(poll(false)==-EAGAIN && callback);
    finish_cpu(2048);
    CHECK(poll(false)==-EAGAIN && !callback);
    CHECK(poll(false)==-EAGAIN && media.direct.request);
    pending=true;
    CHECK(dotr_title_media_poll(&media,2,0,false,verify)==-ESTALE);
    CHECK(dotr_title_media_close(&media)==-EAGAIN && !frees);
    pending=false;
    CHECK(!dotr_title_media_close(&media) && frees==1);

    used=0;
    corrupt=true;
    CHECK(poll(false)==-EAGAIN && callback);
    finish_cpu(2048);
    CHECK(poll(false)==-EAGAIN && poll(false)==-EAGAIN);
    CHECK(poll(false)==-EBADMSG && !palette);
    CHECK(!dotr_title_media_close(&media) && frees==2);

    used=reads=0;
    corrupt=false;
    busy=true;
    CHECK(poll(false)==-EAGAIN && callback);
    finish_cpu(2048);
    int rc=-EAGAIN;
    for(int i=0;i<100 && rc==-EAGAIN;++i) rc=poll(false);
    CHECK(!rc && palette==1 && !mesh && allocs-frees==7);
    CHECK(reads+1==sizeof(title_chunks)/sizeof(title_chunks[0]));
    CHECK(used==title_package_bytes-2048 && !memcmp(pixels,title+2048,used));
    CHECK(poll(true)==-EAGAIN && media.direct.request);
    CHECK(poll(true)==-EAGAIN && callback);
    finish_cpu(2048);
    CHECK(!poll(true) && mesh==1 && allocs-frees==8);
    CHECK(!memcmp(media.assets.palette,title,2048));
    CHECK(!dotr_title_assets_pin(&media.assets,1));
    pvr_render_ticket_t ticket={.id=23};
    CHECK(!dotr_title_assets_submitted(&media.assets,&ticket));
    stage=PVR_RENDER_STAGE_QUEUED;
    CHECK(dotr_title_media_close(&media)==-EAGAIN && frees==2);
    stage=PVR_RENDER_STAGE_COMPLETE;
    CHECK(!dotr_title_media_close(&media) && allocs==frees);
    title_result();
}
