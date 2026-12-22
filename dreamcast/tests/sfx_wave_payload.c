/* Feed an actual cooked bank at 0x500000 in GNU SH sim. Compile this fixture
 * with the selected pooled worker; only disc/DMA/allocator endpoints are fake. */
#include "../platform/kos_sfx.c"

static uint8_t *const input=(void *)0x500000;
static _Alignas(32) uint8_t heap[400000],wave_ram[1024*1024];
static unsigned top,io_bytes,pending,dma_bytes,cold_reads,live_writes;
volatile unsigned checks,failures,probe_slot,probe_member;
#define CHECK(x) do { ++checks; if(!(x)) ++failures; } while(0)
void *aligned_alloc(size_t align,size_t n) {
    top=(top+31)&~31u;
    if(align!=32 || n>sizeof(heap)-top) return NULL;
    void *p=heap+top;top+=n;return p;
}
void *calloc(size_t n,size_t size){return aligned_alloc(32,n*size);}
static void *released[2];
static unsigned releases;
void free(void *p){
    if(!p) return;
    if(releases<2) released[releases]=p;
    ++releases;
}
int dotr_disc_open(const char *p){
#ifdef DOTR_DC_SHARED_MONSTER_SFX
    if(probe_slot>=2) CHECK(!strcmp(p,"SFX/MONSTER.SFA"));
#endif
    (void)p;
    return 2;
}
int dotr_disc_size(int fd){CHECK(fd==2);return *(uint32_t *)(input+4);}
void dotr_disc_close(int fd){CHECK(fd==2 && !pending && !dma_bytes);}
void *dotr_disc_submit(int fd,unsigned off,void *p,unsigned n){
    CHECK(fd==2 && !pending && !dma_bytes && !((uintptr_t)p&31u));
#ifdef DOTR_DC_SHARED_MONSTER_SFX
    if(probe_slot>=2) CHECK(!(off%2048) && !(n%2048));
#endif
    if(off+n>(unsigned)dotr_disc_size(fd)) return NULL;
    memcpy(p,input+off,n);pending=1;io_bytes=n;return &pending;
}
int dotr_disc_retire(void *r,unsigned n){CHECK(r==&pending && pending && n==io_bytes);pending=0;return 1;}
uint32_t snd_mem_malloc(size_t n){CHECK(n && n<=sizeof(wave_ram));return 0x20000;}
void snd_mem_free(uint32_t addr){(void)addr;}
int dotr_disc_load_wave(int fd,unsigned bytes,unsigned off,unsigned n,unsigned *base){
    CHECK(bytes==(unsigned)dotr_disc_size(fd) && transfer.cold && !(off%2048) && !(n%2048));
    if(off+n>bytes || n>sizeof(wave_ram)) return 0;
    *base=0x20000;memcpy(wave_ram,input+off,n);++cold_reads;return 1;
}
int spu_memload_async(uintptr_t dest,const void *p,size_t n,spu_transfer_method_t how,uint32_t timeout,
                      spu_transfer_callback_t cb,void *context,spu_transfer_request_t **out){
    CHECK(how==SPU_TRANSFER_DMA && timeout && !cb && !context && !dma_bytes && !pending && n<=32768);
    if(dest<0x20000 || (dest-0x20000)+n>sizeof(wave_ram)) return -1;
    memcpy(wave_ram+(dest-0x20000),p,n);dma_bytes=n;++live_writes;*out=(void *)&dma_bytes;return 0;
}
int spu_transfer_get_status(const spu_transfer_request_t *r,spu_transfer_status_t *s) {
    CHECK(r==(const void *)&dma_bytes && dma_bytes);
    *s=(spu_transfer_status_t){.state=SPU_TRANSFER_COMPLETE,.requested_bytes=dma_bytes,.completed_bytes=dma_bytes};return 0;
}
int spu_transfer_destroy(spu_transfer_request_t *r){CHECK(r==(void *)&dma_bytes);dma_bytes=0;return 0;}
__attribute__((noinline,used)) void wave_payload_result(void){__asm__ volatile("");}
int main(void){
    unsigned slot=probe_slot&3u;
    transfer.slot=slot;
    transfer.cold=slot==0;
    transfer.bank.member=transfer.bank.group=probe_member;
    CHECK(dotr_sfx_meta_begin(&transfer.read,slot,probe_member));
    int rc=0;
    for(unsigned t=0;t<2048 && !rc;t++) rc=pump_bank();
    CHECK(rc==1);
    if(rc==1) {
        CHECK((cold_reads==1)==(slot==0 && input[3]=='2'));
        CHECK((live_writes!=0)==(cold_reads==0));
        for(unsigned i=0;i<transfer.bank.count;i++){
            struct dotr_sfx_cue c;
            CHECK(dotr_sfx_bank_cue(&transfer.read.bank,i,&c));
            const struct dotr_device_sample *v=&transfer.bank.cues[i];
            CHECK(v->frames==c.frames && v->loop_start==c.loop_start && !memcmp(v->policy,c.policy,6));
            if(v->address) CHECK(!memcmp(wave_ram+(v->address-0x20000),input+c.offset,c.bytes));
            else CHECK(c.adpcm && !memcmp(c.adpcm,input+c.offset,c.bytes));
        }
    }
    if(rc==1 && slot>=2) {
        const struct long_source_plan *plan=&transfer.source_plan;
        unsigned side=slot-2;
        uint32_t gen=0;
        CHECK(!long_source_install(side,plan,&gen,transfer.waves,transfer.read.bank.samples));
        for(unsigned i=0;i<plan->count;i++) {
            const struct long_source_entry *wave=&plan->entry[i];
            CHECK(!transfer.waves[wave->sample]);
            struct long_source_lease lease;
            CHECK(!long_source_pin(side,gen,wave->sample,0,&lease));
            CHECK(lease.source.adpcm==wave->adpcm);
            CHECK(long_source_freeze(side)==EBUSY);
            CHECK(long_source_install(side,&(struct long_source_plan){0},&gen,NULL,0)==EBUSY);
            CHECK(!releases && !memcmp(lease.source.adpcm,input+transfer.spans[wave->sample].file,
                                      wave->frames/2));
            CHECK(!long_source_unpin(&lease));
            CHECK(!long_source_resume(side,gen));
        }
        uint32_t old=gen;
        CHECK(!long_source_freeze(side));
        CHECK(!long_source_install(side,&(struct long_source_plan){0},&gen,NULL,0));
        CHECK(long_source_resume(side,old)==ESTALE);
        CHECK(releases==plan->count);
        for(unsigned i=0;i<plan->count;i++) CHECK(released[i]==plan->entry[i].adpcm);
    }
    wave_payload_result();return !!failures;
}
