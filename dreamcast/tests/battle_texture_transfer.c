/* Device completion is controlled. Use the actual KOS texture descriptor,
 * post-transfer SHA and game's named palette reader. No simulated PVR draw. */
#include "battle_texture_transfer.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#include <errno.h>
#include <string.h>
#define VRAM ((void *)0xa4010000u)
static volatile unsigned checks, errors, reads, palette_reads;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static _Alignas(32) uint8_t samples[32768], palette_media[2048];
static _Alignas(32) uint32_t palette[256];
static dotr_file_exact_complete_t completion;
static void *context;
static unsigned corrupt, wait_io, cancelled;
static size_t expected_offset;
static dotr_battle_texture_transfer_t transfer;
static pvr_txr_surface_t dst;
static dotr_model_extent_t e[] = {
    {0,32768,32768,{0}}, {32768,32768,32768,{0}},
    {65536,1024,2048,{0}}, {67584,1024,2048,{0}}, {69632,288,2048,{0}},
};
static const dotr_battle_image_t images[] = {
    {.width=256,.height=128,.bands=2,.palette=UINT16_MAX,.format=DOTR_BTX_1555},
    {.width=32,.height=32,.bands=1,.first_band=2,.palette=3,.format=DOTR_BTX_PAL8},
    {.width=32,.height=32,.bands=1,.first_band=4,.palette=UINT16_MAX,.index_base=252,.format=DOTR_BTX_VQ1555},
};
static const dotr_battle_slots_t model={0,7};
static const uint8_t binds[]={0,1,2};
static const dotr_battle_texture_plan_t plan={e,images,&model,binds,71680,5,3,1,3};

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
void pvr_mem_free(pvr_ptr_t p) { (void)p; ++errors; }
int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *p,size_t file,size_t off,
                              void *dest,size_t bytes,size_t cap) {
    CHECK(!r->request && !strcmp(p,"/cd/DATA/BATLFX.PVR") && file==71680 && cap>=bytes);
    CHECK((uintptr_t)dest==(uintptr_t)VRAM+expected_offset);
    expected_offset+=bytes;
    const dotr_model_extent_t *t=NULL;
    for(unsigned i=0;i<5;++i) if(e[i].offset==off && i!=3) t=&e[i];
    CHECK(t && bytes==t->stored_bytes);
    if(!t) return -EINVAL;
    memset(samples,(off/2048)+17,t->logical_bytes);
    memset(samples+t->logical_bytes,0,bytes-t->logical_bytes);
    if(corrupt) samples[0]^=1;
    *r=(dotr_vram_read_t){.destination=samples,.bytes=bytes,.request=samples};
    ++reads;
    return 0;
}
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    CHECK(r->request && !v); if(wait_io) return -EAGAIN;
    int rc=r->cancelled ? -ECANCELED : 0; *r=(dotr_vram_read_t){0}; return rc;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled=1; }
int dotr_file_read_exact_sectors(const char *p,unsigned size,unsigned off,void *target,unsigned n,
        dotr_file_exact_complete_t cb,void *ctx,uint32_t *ticket) {
    CHECK(!completion && !strcmp(p,"DATA/BATLFX.PVR") && size==71680 && off==67584 && n==2048);
    memcpy(target,palette_media,2048);
    completion=cb; context=ctx; *ticket=99; ++palette_reads; return 0;
}
int dotr_file_cancel_exact(uint32_t ticket) { CHECK(ticket==99); ++cancelled; return 0; }
static void complete(int result) {
    CHECK(completion!=NULL); if(!completion) return;
    dotr_file_exact_complete_t cb=completion; completion=NULL; cb(context,99,result);
}
static int begin(unsigned s,size_t bytes) {
    expected_offset=0;
    return dotr_battle_texture_begin(&transfer,&plan,0,s,VRAM,bytes,palette,sizeof(palette));
}
static void until_palette(void) {
    for(unsigned i=0;i<4;++i) CHECK(dotr_battle_texture_poll(&transfer)==-EAGAIN);
    CHECK(completion!=NULL);
}
__attribute__((noinline)) void transfer_result(void) { __asm__ volatile(""); }
int main(void) {
    for(unsigned i=0;i<5;++i) {
        memset(samples,e[i].offset/2048+17,e[i].logical_bytes);
        dotr_ram_sha256_t h; dotr_ram_sha256_init(&h); dotr_ram_sha256_update(&h,samples,e[i].logical_bytes);
        dotr_ram_sha256_final(&h,e[i].sha256);
    }
    memset(palette_media,67584/2048+17,1024);
    CHECK(begin(4,65536)==-ENOENT && begin(0,65535)==-ENOSPC && !reads);
    CHECK(!begin(0,65536) && begin(1,2048)==-EBUSY);
    for(unsigned i=0;i<3;++i) CHECK(dotr_battle_texture_poll(&transfer)==-EAGAIN);
    CHECK(dotr_battle_texture_take(&transfer,&dst)==-EAGAIN);
    CHECK(!dotr_battle_texture_poll(&transfer) && !dotr_battle_texture_take(&transfer,&dst));
    CHECK(dst.byte_size==65536 && dst.vram==VRAM && !dst.owns_vram && reads==2);
    pvr_txr_surface_release(&dst);
    CHECK(begin(2,288)==-ENOSPC && !begin(2,2048));
    CHECK(dotr_battle_texture_poll(&transfer)==-EAGAIN && !dotr_battle_texture_poll(&transfer));
    CHECK(!dotr_battle_texture_take(&transfer,&dst) && dst.byte_size==288);
    void *sample=NULL;
    CHECK(!pvr_txr_surface_get_texture_address(&dst,&sample) && (uintptr_t)sample==(uintptr_t)VRAM-2016);
    pvr_txr_surface_release(&dst);
    CHECK(!begin(1,2048)); until_palette(); complete(2048);
    CHECK(!dotr_battle_texture_poll(&transfer) && !dotr_battle_texture_take(&transfer,&dst));
    CHECK(dst.byte_size==1024 && !memcmp(palette,palette_media,1024));
    pvr_txr_surface_release(&dst);
    CHECK(!begin(1,2048)); until_palette();
    CHECK(dotr_battle_texture_abort(&transfer)==-EAGAIN && cancelled && transfer.pending.vram==VRAM);
    CHECK(dotr_battle_texture_take(&transfer,&dst)==-EINVAL); complete(-ECANCELED);
    CHECK(!dotr_battle_texture_abort(&transfer));
    CHECK(!begin(0,65536) && dotr_battle_texture_poll(&transfer)==-EAGAIN);
    wait_io=1; CHECK(dotr_battle_texture_abort(&transfer)==-EAGAIN && transfer.pending.vram==VRAM);
    wait_io=0; CHECK(!dotr_battle_texture_abort(&transfer));
    CHECK(!begin(2,2048)); corrupt=1; CHECK(dotr_battle_texture_poll(&transfer)==-EAGAIN);
    CHECK(dotr_battle_texture_poll(&transfer)==-EBADMSG && dotr_battle_texture_take(&transfer,&dst)==-EBADMSG);
    CHECK(!dotr_battle_texture_abort(&transfer)); corrupt=0;
    CHECK(!begin(1,2048)); palette_media[1024]=1; until_palette(); complete(2048);
    CHECK(dotr_battle_texture_poll(&transfer)==-EBADMSG && !dst.vram && !dotr_battle_texture_abort(&transfer));
    transfer_result(); return errors!=0;
}
