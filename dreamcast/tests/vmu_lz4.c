/* SH-4 simulator. Real save, block and VMS codecs, no VMU I/O. */
#include "../platform/kos_boot_services.c"

static volatile unsigned checks, failures, peak, state_bytes, attempts, compressed_blocks;
static unsigned live;
static int deny_state;
static uint8_t source[DOTR_SAVE_BYTES], restored[DOTR_SAVE_BYTES];
static uint8_t capture[DOTR_SAVE_BYTES], spare[DOTR_SAVE_BYTES];
static volatile unsigned collection_blocks[3];
static _Alignas(8) uint8_t slots[3][(DOTR_SAVE_MAX+sizeof(vmu_hdr_t)+7)&~7u];
static size_t sizes[3];
static void check(int ok) { ++checks; failures+=!ok; }

/* Account for simultaneously live requests, not allocator overhead. */
void *__wrap_malloc(size_t n) {
    for(unsigned i=0;i<3;i++) {
        if(sizes[i] || n>sizeof(slots[i])) continue;
        sizes[i]=n;
        live+=n;
        if(live>peak) peak=live;
        return slots[i];
    }
    check(0);
    return NULL;
}
void *__wrap_aligned_alloc(size_t align,size_t size) {
    ++attempts;
    check(align==8 && size==(size_t)LZ4_sizeofState());
    state_bytes=size;
    return deny_state ? NULL : __wrap_malloc(size);
}
void __wrap_free(void *p) {
    if(!p) return;
    for(unsigned i=0;i<3;i++) {
        if(p!=slots[i]) continue;
        check(sizes[i]!=0);
        live-=sizes[i];
        sizes[i]=0;
        return;
    }
    check(0);
}

static void roundtrip(const char *magic) {
    int bytes=0;
    vmu_pkg_t pkg;
    unsigned blocks=dotr_vms_blocks(source);
    check(blocks && !live);
    uint8_t *file=build_save_package(source,&bytes,NULL,NULL);
    if(!file) { check(0); return; }
    check(live==(size_t)bytes && blocks==((unsigned)bytes+511)/512);
    if(vmu_pkg_parse(file,bytes,&pkg)!=0) { check(0); free(file); return; }
    check(!memcmp(pkg.data,magic,4));
    memset(restored,0x55,sizeof(restored));
    check(decode_vms_payload(pkg.data,pkg.data_len,restored,NULL));
    check(!memcmp(source,restored,sizeof(source)));
    check(decode_vms_payload(pkg.data,pkg.data_len,NULL,source));
    source[0]^=1;
    check(!decode_vms_payload(pkg.data,pkg.data_len,NULL,source));
    source[0]^=1;
    if(!memcmp(pkg.data,"DRL1",4)) {
        compressed_blocks=blocks;
        check(blocks<vms_blocks(dotr_save_encode(source,NULL,0)));
        check(!decode_vms_payload(pkg.data,pkg.data_len-1,restored,NULL));
        file[sizeof(vmu_hdr_t)+7]^=0x80;
        check(!decode_vms_payload(pkg.data,pkg.data_len,restored,NULL));
    }
    file[bytes-1]^=1;
    check(vmu_pkg_parse(file,bytes,&pkg)!=0);
    free(file);
    check(!live);
}

static unsigned picker_roundtrip(void) {
    unsigned blocks=0;
    for(int overwrite=0;overwrite<=1;overwrite++) {
        int bytes=0;
        vmu_pkg_t pkg;
        memcpy(capture,source,sizeof(source));
        memset(spare,0x5a,sizeof(spare));
        unsigned before=attempts;
        uint8_t *file=build_save_package(capture,&bytes,overwrite ? NULL : spare,capture);
        check(file && attempts-before<=1);
        if(!file) return 0;
        check(live==(unsigned)bytes);
        if(overwrite) {
            unsigned bad=0;
            for(unsigned i=0;i<sizeof(spare);++i) bad+=spare[i]!=0x5a;
            check(!bad && blocks==(bytes+511u)/512);
        }
        blocks=(bytes+511u)/512;
        memset(capture,0xff,sizeof(capture));
        memset(spare,0xff,sizeof(spare));
        int valid=!vmu_pkg_parse(file,bytes,&pkg);
        check(valid && decode_vms_payload(pkg.data,pkg.data_len,restored,NULL) &&
              !memcmp(restored,source,sizeof(source)));
        free(file);
        check(!live && blocks<=200);
    }
    return blocks;
}

static void collections(void) {
    /* SzData_AddBag layout: nine owner/serial pairs per card, 30-bit
     * serials from the game RNG. 0x29f is not obtainable. */
    uint64_t rng=1977;
    uint32_t owner=0x12345678;
    memcpy(source+4+0xff98,&owner,4);
    for(unsigned copy=0;copy<9;copy++) {
        for(unsigned id=0;id<854;id++) {
            if(id==0x29f) continue;
            uint8_t *card=source+4+76*id;
            rng=rng*UINT64_C(0x5851f42d4c957f2d)+1;
            uint32_t serial=0xc0000000u | (uint32_t)(rng>>32);
            memcpy(card+copy*8,&owner,4);
            memcpy(card+copy*8+4,&serial,4);
            card[73]|=0x40;
        }
        if(copy==0 || copy==2 || copy==8)
            collection_blocks[copy==0?0:copy==2?1:2]=picker_roundtrip();
    }
}

#include "vmu_picker_io.inc"
__attribute__((noinline)) int codec_done(void) { return failures!=0; }
int main(void) {
    const uint8_t empty[]={'D','R','S','1',0,0x3c,0x40};
    check(dotr_save_decode(empty,sizeof(empty),source));
    roundtrip("DRS1");
    check(!attempts);
    memset(source,0x42,4096);
    roundtrip("DRL1");
    deny_state=1;
    roundtrip("DRS1");
    memset(source,0,sizeof(source));
    roundtrip("DRS3");
    deny_state=0;
    roundtrip("DRL1");
    uint32_t seed=1977;
    for(size_t i=0;i<sizeof(source);i++) {
        seed=seed*1664525u+1013904223u;
        source[i]=(uint8_t)(seed>>24);
    }
    roundtrip("DRS1");
    check(attempts==10 && state_bytes && compressed_blocks);
    check(peak<=DOTR_SAVE_MAX+128*512-sizeof(vmu_hdr_t)+state_bytes);
    check(picker_roundtrip()==129);
    check(dotr_save_decode(empty,sizeof(empty),source));
    check(picker_roundtrip()==1);
    collections();
    picker_io();
    check(3*collection_blocks[2]<=200 && 4*collection_blocks[1]<=200);
    /* Pre-picker DRS2: one own copy in row zero followed by interleaved
     * empty rows. The serial is deliberately not a table descriptor. */
    unsigned prefix=8+DOTR_SAVE_BYTES-4-854*76;
    memset(spare,0,sizeof(spare));
    memcpy(spare,"DRS2",4);
    spare[prefix]=1;
    spare[prefix+7]=0xaa;
    check(dotr_save_decode(spare,prefix+854*7+4,restored));
    check(restored[8]==0xaa && restored[19]==0xc0 && restored[4+76+7]==0xc0);
    check(dotr_save_matches(spare,prefix+854*7+4,restored));
    check(!dotr_save_decode(spare,prefix+854*7+3,restored));
    spare[3]='3';
    check(!dotr_save_decode(spare,prefix+854*7+3,restored));
    spare[prefix+2]=4;
    check(!dotr_save_decode(spare,prefix+854*7+4,restored));
    return codec_done();
}
