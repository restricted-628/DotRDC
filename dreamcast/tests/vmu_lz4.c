/* SH-4 simulator. Real save, block and VMS codecs, no VMU I/O. */
#include "../platform/kos_boot_services.c"

static volatile unsigned checks, failures, peak, state_bytes, attempts, compressed_blocks;
static unsigned live;
static int deny_state;
static uint8_t source[DOTR_SAVE_BYTES], restored[DOTR_SAVE_BYTES];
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
    uint8_t *file=build_save_package(source,&bytes);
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
    roundtrip("DRS2");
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
    return codec_done();
}
