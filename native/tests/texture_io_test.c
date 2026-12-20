/* Exercise the actual application loader with cooperative host continuations
 * and a hostile mock transport. This does not execute KOS/SH-4 or real DMA. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {KFIBER_STATE_READY,KFIBER_STATE_WAITING,KFIBER_STATE_FINISHED};
enum {KFIBER_ATTACH_MATH_CONTEXT=1,ERR_OK=0,ERR_DISC_CHG=1,CD_CDROM_XA=32,CD_CDI=16,
      GDROM_DIRECT_SECTOR_MODE1,GDROM_DIRECT_SECTOR_MODE2_FORM1,ISO9660_FILE_HIDDEN=1,
      CDROM_REQUEST_QUEUED,CDROM_REQUEST_RUNNING,CDROM_REQUEST_COMPLETE,
      CDROM_REQUEST_CANCELLED,CDROM_REQUEST_ERROR};
typedef struct kfiber {pthread_t thread;int state;bool stop;void (*entry)(void *);void *data;} kfiber_t;
typedef struct {bool set;kfiber_t *waiter;} kfiber_event_t;
static pthread_mutex_t scheduler=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t selected=PTHREAD_COND_INITIALIZER;
static kfiber_t owner,*running=&owner;
static _Thread_local kfiber_t *current;
static kfiber_t *fiber_attach_ex(unsigned flags) {assert(flags==1);current=&owner;return &owner;}
static int fiber_switch(kfiber_t *to) {
    pthread_mutex_lock(&scheduler);assert(current==running&&to->state==KFIBER_STATE_READY);
    running=to;pthread_cond_broadcast(&selected);
    while(running!=current)pthread_cond_wait(&selected,&scheduler);
    pthread_mutex_unlock(&scheduler);return 0;
}
static void *run_child(void *p) {
    current=p;pthread_mutex_lock(&scheduler);
    while(running!=current&&!current->stop)pthread_cond_wait(&selected,&scheduler);
    bool stop=current->stop;pthread_mutex_unlock(&scheduler);
    if(!stop)current->entry(current->data);
    pthread_mutex_lock(&scheduler);current->state=KFIBER_STATE_FINISHED;
    if(running==current)running=&owner;
    pthread_cond_broadcast(&selected);pthread_mutex_unlock(&scheduler);return NULL;
}
static kfiber_t *fiber_create(void *stack,size_t bytes,void (*entry)(void *),void *data) {
    assert(!((uintptr_t)stack&31)&&bytes>=8192);
    kfiber_t *f=calloc(1,sizeof(*f));assert(f);f->entry=entry;f->data=data;
    assert(!pthread_create(&f->thread,NULL,run_child,f));return f;
}
static int fiber_get_state(kfiber_t *f) {return f->state;}
static int fiber_destroy(kfiber_t *f) {
    assert(f!=current&&f->state!=KFIBER_STATE_WAITING);
    pthread_mutex_lock(&scheduler);f->stop=true;pthread_cond_broadcast(&selected);pthread_mutex_unlock(&scheduler);
    pthread_join(f->thread,NULL);free(f);return 0;
}
static kfiber_event_t *fiber_event_create(bool set) {kfiber_event_t *e=calloc(1,sizeof(*e));assert(e);e->set=set;return e;}
static int fiber_event_destroy(kfiber_event_t *e) {assert(!e->waiter);free(e);return 0;}
static int fiber_event_clear(kfiber_event_t *e) {e->set=false;return 0;}
static int fiber_event_set(kfiber_event_t *e) {e->set=true;if(e->waiter)e->waiter->state=KFIBER_STATE_READY;return 0;}
static int fiber_event_wait(kfiber_event_t *e) {
    if(e->set)return 0;
    assert(current!=&owner&&!e->waiter);e->waiter=current;current->state=KFIBER_STATE_WAITING;
    fiber_switch(&owner);assert(e->set);e->waiter=NULL;return 0;
}
typedef void *pvr_ptr_t;
typedef int file_t;
typedef int gdrom_direct_sector_type_t;
typedef struct {int result;struct {int disc_type;} status;} gdrom_direct_probe_result_t;
typedef struct {size_t size,sector_count;unsigned extent_fad,flags,ext_attr_length,file_unit_size,interleave_gap;} iso9660_file_info_t;
typedef struct {int state;size_t completed_bytes;} cdrom_request_status_t;
typedef struct {void *destination;size_t bytes;unsigned polls,retirement_polls;bool cancelled;unsigned job;} cdrom_request_t;
static uint64_t now;
static unsigned submitted,destroyed,cancelled,early_destroy,checked,scenario;
static cdrom_request_t *live;
static bool retired[3];
static _Alignas(32) uint8_t destinations[3][8192];
static uint64_t timer_ms_gettime64(void) {return now;}
static void thd_sleep(unsigned ms) {now+=ms;}
static void thd_pass(void) {++now;}
static void arch_panic(const char *message) {fprintf(stderr,"unexpected panic: %s\n",message);abort();}
static int gdrom_direct_probe(gdrom_direct_probe_result_t *p,unsigned timeout) {(void)timeout;*p=(gdrom_direct_probe_result_t){0};return 0;}
static int fs_open(const char *path,int mode) {(void)mode;return path[0]-'0';}
static int fs_close(file_t fd) {(void)fd;return 0;}
static int fs_iso9660_get_file_info(file_t fd,iso9660_file_info_t *p) {
    *p=(iso9660_file_info_t){.size=8192,.sector_count=4,.extent_fad=150+4*fd};
    if(scenario==4)p->interleave_gap=1;
    return 0;
}
static cdrom_request_t *gdrom_direct_read_sectors_dma_async(void *destination,uint32_t fad,size_t sectors,
        gdrom_direct_sector_type_t type,unsigned timeout,void *result,void *callback,void *data) {
    (void)type;(void)timeout;assert(!result&&!callback&&!data&&!live&&sectors==4);
    if(scenario==5) {errno=ENOMEM;return NULL;}
    live=calloc(1,sizeof(*live));assert(live);live->destination=destination;live->bytes=sectors*2048;live->job=(fad-150)/4;
    assert(live->job<3);++submitted;return live;
}
static int cdrom_request_get_status(cdrom_request_t *r,cdrom_request_status_t *s) {
    assert(r==live);++r->polls;
    bool pending=scenario==3||r->polls<(r->job?30u:3u);
    *s=(cdrom_request_status_t){.state=r->cancelled?CDROM_REQUEST_CANCELLED:pending?CDROM_REQUEST_RUNNING:CDROM_REQUEST_COMPLETE};
    if(scenario==2&&!pending)s->state=CDROM_REQUEST_ERROR;
    if(s->state==CDROM_REQUEST_COMPLETE) {memset(r->destination,0x31+r->job,r->bytes);s->completed_bytes=r->bytes;}
    return 0;
}
static int cdrom_request_destroy(cdrom_request_t *r) {
    assert(r==live);
    /* Deliberately keep driver ownership after the first terminal status. */
    if(r->retirement_polls++<3) {++early_destroy;errno=EBUSY;return -1;}
    retired[r->job]=true;++destroyed;live=NULL;free(r);return 0;
}
static int cdrom_request_cancel(cdrom_request_t *r) {assert(r==live);r->cancelled=true;++cancelled;return 0;}
static uint32_t crc32_vram_update(uint32_t crc,const void *p,size_t n) {
    unsigned job=3;
    for(unsigned i=0;i<3;++i)if((uintptr_t)p>=(uintptr_t)destinations[i]&&(uintptr_t)p<(uintptr_t)destinations[i]+8192)job=i;
    assert(job<3&&retired[job]);++checked;
    const uint8_t *bytes=p;
    for(size_t i=0;i<n;++i) {crc^=bytes[i];for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
    return crc;
}
static unsigned presentation_checks,pending_checks;
static void presentation_checkpoint(void) {
    assert(running==&owner); /* No presentation from a child stack. */
    ++presentation_checks;
    if(live)++pending_checks;
}
#define TEXTURE_IO_BEGIN() presentation_checkpoint()
#define TEXTURE_IO_CHECKPOINT() presentation_checkpoint()
#include "../src/renderer/texture_io.inc"

int main(void) {
    for(scenario=0;scenario<6;++scenario) {
        now=0;submitted=destroyed=cancelled=early_destroy=checked=0;memset(retired,0,sizeof(retired));
        texture_read_t jobs[3];
        for(unsigned i=0;i<3;++i) {
            static const char *paths[]={"0","1","2"};memset(destinations[i],0x31+i,8192);retired[i]=true;
            jobs[i]=(texture_read_t){.path=paths[i],.bytes=8192,.crc=~crc32_vram_update(~0u,destinations[i],8192),.destination=destinations[i]};
            retired[i]=false;memset(destinations[i],0,8192);
        }
        checked=0;if(scenario==1)jobs[0].crc^=1;
        bool ok=load_direct_batch(jobs,3);
        assert(ok==(scenario==0)&&!live&&submitted==destroyed&&!texture_batch_active);
        if(scenario==0)assert(checked==12&&destroyed==3&&early_destroy==9);
        if(scenario==1)assert(cancelled==1&&destroyed==2&&checked==4);
        if(scenario==2)assert(checked==0&&destroyed==1);
        if(scenario==3)assert(cancelled==1&&checked==0&&now>=30000);
        if(scenario>=4)assert(submitted==0&&checked==0);
    }
    /* Compile and exercise the same single-texture entry used by other scenes. */
    scenario=0;now=0;submitted=0;memset(retired,0,sizeof(retired));retired[0]=true;
    memset(destinations[0],0x31,8192);uint32_t crc=~crc32_vram_update(~0u,destinations[0],8192);retired[0]=false;
    assert(load_direct("0",8192,crc,destinations[0]));
    assert(presentation_checks>0&&pending_checks>0);
    puts("DOTR TEXTURE IO HOST PASS overlap, late retirement, CRC failure cancellation, transport error, timeout, layout rejection, submission failure");
    return 0;
}
