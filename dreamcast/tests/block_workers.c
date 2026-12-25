/* SH-4 simulator: real game / SDK codec jobs, controlled executor turns.
 * No physical VMU or scheduler timing claims. */
#include "../graphics/actor_decode.h"
#include "dreamcast/media_executor.h"
#include "../platform/kos_boot_services.c"
#include <setjmp.h>

static volatile unsigned checks, failures, allocations, registrations, turns;
static void check(int ok) { ++checks; failures += !ok; }
static _Alignas(32) uint8_t heap[240000];
static size_t used;
void *__wrap_malloc(size_t n) {
    void *p=heap+used;
    n=(n+31u)&~31u;
    if(n>sizeof(heap)-used) return NULL;
    ++allocations;
    used+=n;
    return p;
}
void *__wrap_calloc(size_t n,size_t bytes) {
    void *p=__wrap_malloc(n*bytes);
    if(p) memset(p,0,n*bytes);
    return p;
}
static unsigned freed;
void __wrap_free(void *p) { if(p) ++freed; }

int inside_int;
static jmp_buf back;
static bool stopping;
static struct fake {
    fiber_service_entry_t entry;
    void *data;
    int awake;
} services[3];

kthread_t *thd_get_current(void) { return (void *)&services; }
fiber_service_executor_t *fiber_service_executor_create(void) { return (void *)&services; }
fiber_service_t *fiber_service_add(fiber_service_executor_t *e,void *stack,size_t bytes,
                                   fiber_service_entry_t entry,void *data) {
    check(e==(void *)&services && stack && bytes && registrations<3);
    struct fake *slot=&services[registrations++];
    *slot=(struct fake){entry,data,0};
    return (void *)slot;
}
int fiber_service_executor_start(fiber_service_executor_t *e,const kthread_attr_t *attr) {
    check(e==(void *)&services && !attr && registrations==3);
    return 0;
}
bool fiber_service_stop_requested(const fiber_service_t *s) { (void)s; return stopping; }
int fiber_service_wake(fiber_service_t *s) { ((struct fake *)s)->awake=1; return 0; }
int fiber_service_wait(fiber_service_t *s,uint64_t deadline) {
    (void)deadline;
    ((struct fake *)s)->awake=0;
    longjmp(back,1);
}
int fiber_service_yield(fiber_service_t *s) { (void)s; longjmp(back,1); }
static void run(struct fake *s) {
    ++turns;
    if(!setjmp(back)) s->entry((void *)s,s->data);
}
void thd_pass(void) {
    for(unsigned i=0;i<registrations;i++)
        if(services[i].awake) run(&services[i]);
}
int fiber_service_executor_destroy(fiber_service_executor_t *e) {
    check(e==(void *)&services);
    stopping=true;
    for(unsigned i=0;i<registrations;i++) run(&services[i]);
    return 0;
}

static uint8_t record[DOTR_SAVE_BYTES], restored[DOTR_SAVE_BYTES];
static uint8_t packed[DOTR_SAVE_MAX], body[DOTR_SAVE_MAX];
static uint32_t motion[1+1+4]={1,1,0,0,0,0};
static uint8_t clip[128], out[5][20];
static dotr_actor_decode_t op[5];
static _Alignas(32) uint8_t staging[8448];
static void inplace_motion(void) {
    /* One 512-key tile. Every key must emerge with lanes 0..15 in order. */
    uint32_t count=512, tracks=1;
    memcpy(body,&count,4);
    for(unsigned lane=0;lane<16;lane++)
        memset(body+4+lane*512,lane,512);
    memcpy(packed,&tracks,4);
    lz4_block_job_t encode={.source=body,.source_bytes=8196,
        .destination=packed+4,.destination_bytes=sizeof(packed)-4};
    int len=vms_codec(LZ4_BLOCK_ENCODE,&encode);
    dotr_model_extent_t wire, page={.logical_bytes=8196,
        .stored_bytes=DOTR_ACTOR_LZ4_TAG|DOTR_ACTOR_LANES_TAG|(unsigned)(len+4)};
    size_t offset, allocation;
    if(len<=0 || dotr_actor_block_layout(&page,&wire,&offset,&allocation) ||
       allocation>sizeof(staging)) {
        check(0);
        return;
    }
    memcpy(staging+offset,packed,len+4);
    check(!actor_decode_begin(op,staging,8196,staging+offset,len+4,true));
    check(actor_decode_step(op,false)==-EAGAIN);
    thd_pass();
    check(!actor_decode_step(op,false) && !memcmp(staging,&count,4));
    for(unsigned i=0;i<8192;i++) check(staging[i+4]==(i&15));
}
__attribute__((noinline)) int codec_done(void) { return failures!=0; }
int main(void) {
    static _Alignas(32) uint8_t adx[8192];
    struct dotr_media_stack stacks[DOTR_MEDIA_SERVICES]={
        [DOTR_MEDIA_ADX]={adx,sizeof(adx)}
    };
    struct dotr_media_executor *owner=dotr_media_executor_create(stacks);
    check(owner && registrations==3);
    check(!dotr_media_executor_create(stacks) && errno==EBUSY);
    const uint8_t empty[]={'D','R','S','1',0,0x3c,0x40};
    check(dotr_save_decode(empty,sizeof(empty),record));
    memset(record,0x42,16384);
    size_t n=dotr_save_encode(record,body,sizeof(body));
    check(n>512);
    uint8_t *payload=compress_vms_payload(body,&n,NULL);
    check(payload && !memcmp(payload,"DRL1",4) && n<sizeof(packed));
    memcpy(packed,payload,n);
    free(payload);
    /* Fresh picker save: only the final VMS allocates. Scratch is dead
     * as soon as the package builder returns, even before submission. */
    unsigned start=allocations;
    memcpy(restored,record,sizeof(record));
    int bytes=0;
    uint8_t *file=build_save_package(restored,&bytes,body,restored);
    check(file && allocations==start+1);
    memset(restored,0,sizeof(restored));
    memset(body,0,sizeof(body));
    vmu_pkg_t pkg;
    check(file && !vmu_pkg_parse(file,bytes,&pkg) && pkg.data_len==(int)n &&
          !memcmp(packed,pkg.data,n) && decode_vms_payload(pkg.data,n,NULL,record));
    free(file);
    check(vms_buffer && vms_capacity>DOTR_BLOCK_SCRATCH);
    unsigned baseline=allocations;
    memcpy(clip,motion,4);
    lz4_block_job_t encode={.source=motion+1,.source_bytes=20,
        .destination=clip+4,.destination_bytes=sizeof(clip)-4};
    int len=vms_codec(LZ4_BLOCK_ENCODE,&encode);
    check(len>0);
    for(unsigned i=0;i<5;i++) {
        check(!actor_decode_begin(op+i,out[i],20,clip,len+4,true));
        check(actor_decode_step(op+i,false)==-EAGAIN);
        check(op[i].submitted==(i<4));
    }
    check(actor_decode_step(op,true)==-EAGAIN);
    thd_pass();
    check(!actor_decode_step(op,true));
    check(actor_decode_step(op+4,false)==-EAGAIN && op[4].submitted);
    for(unsigned i=1;i<5;i++) {
        thd_pass();
        check(!actor_decode_step(op+i,false) && !memcmp(out[i],motion+1,20));
        check(decode_vms_payload(packed,n,restored,NULL));
        check(!memcmp(record,restored,sizeof(record)));
        check(decode_vms_payload(packed,n,NULL,record));
    }
    check(!decode_vms_payload(packed,n-1,restored,NULL));
    inplace_motion();
    clip[0]=0;
    check(!actor_decode_begin(op,out[0],20,clip,len+4,true));
    check(actor_decode_step(op,false)==-EAGAIN);
    thd_pass();
    check(actor_decode_step(op,false)==-EBADMSG);
    check(!actor_decode_begin(op,out[0],20,clip+4,len,false));
    check(actor_decode_step(op,false)==-EAGAIN);
    check(!dotr_media_executor_destroy(owner));
    check(!actor_decode_step(op,true));
    check(dotr_block_submit(LZ4_BLOCK_ENCODE,&encode)<0 && errno==ENODEV);
    release_vms_buffer();
    check(allocations==baseline && freed==allocations && registrations==3);
    return codec_done();
}
