/* SH-4 test of the /cd extent -> direct-wave adapter with controlled hardware. */
#include <dc/cdrom.h>
#include <dc/fs_iso9660.h>
#include <dc/gdrom_direct.h>
#include "dreamcast/file_disc.h"

volatile unsigned checks,failures;
#define CHECK(x) do { ++checks; if(!(x)) ++failures; } while(0)
static iso9660_file_info_t info;
static unsigned queries,transfers,frees,fail_transfer,changed;
static int bios,disc;
fs_iso9660_backend_t fs_iso9660_get_backend(void) {
    return bios ? FS_ISO9660_BACKEND_BIOS : FS_ISO9660_BACKEND_DIRECT;
}
int fs_iso9660_get_file_info(file_t fd,iso9660_file_info_t *out) {
    CHECK(fd==8); *out=info;
    if(++queries==2 && changed) out->extent_fad++;
    return 0;
}
int gdrom_direct_probe(gdrom_direct_probe_result_t *out,uint32_t timeout) {
    CHECK(timeout>0); out->status_valid=true; out->status.disc_type=disc;
    out->result=ERR_OK; return 0;
}
int gdrom_direct_load_aica(uint32_t *dst,uint32_t fad,size_t n,gdrom_direct_sector_type_t t,
                           uint32_t ms,gdrom_direct_result_t *r) {
    CHECK(fad==1151 && n==2 && ms>0 && !r);
    CHECK(t==(disc==CD_CDI ? GDROM_DIRECT_SECTOR_MODE2_FORM1 : GDROM_DIRECT_SECTOR_MODE1));
    ++transfers; if(fail_transfer) return -1; *dst=0x30000; return 0;
}
void snd_mem_free(uint32_t addr) {CHECK(addr==0x30000);++frees;}
__attribute__((noinline,used)) void wave_result(void){__asm__ volatile("");}
int main(void) {
    unsigned dest=7;
    info=(iso9660_file_info_t){.extent_lba=1000,.extent_fad=1150,.size=6144,.sector_count=3};
    bios=1; CHECK(!dotr_disc_load_wave(8,6144,2048,4096,&dest)); bios=0;
    CHECK(!dotr_disc_load_wave(8,6144,32,4096,&dest));
    CHECK(!dotr_disc_load_wave(8,6144,4096,4096,&dest));
    info.flags=ISO9660_FILE_MULTI_EXTENT; CHECK(!dotr_disc_load_wave(8,6144,2048,4096,&dest)); info.flags=0;
    info.interleave_gap=1; CHECK(!dotr_disc_load_wave(8,6144,2048,4096,&dest)); info.interleave_gap=0;
    CHECK(!transfers && dest==7);
    fail_transfer=1;queries=0;CHECK(!dotr_disc_load_wave(8,6144,2048,4096,&dest) && dest==7 && !frees);
    fail_transfer=0;changed=1;queries=0;CHECK(!dotr_disc_load_wave(8,6144,2048,4096,&dest) && dest==7 && frees==1);
    changed=0;queries=0;disc=CD_CDI;CHECK(dotr_disc_load_wave(8,6144,2048,4096,&dest) && dest==0x30000 && transfers==3);
    wave_result();return !!failures;
}
