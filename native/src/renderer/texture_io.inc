/* Owner-thread texture loading. The loader awaits fully retired direct DMA;
 * the verifier consumes only retired destinations, in bounded CRC slices.
 * These fibers share the renderer thread's TLS/errno and preserve XMTRX.
 * No scene may reference any destination until the entire batch succeeds. */
#include <kos/fiber.h>
#include <kos/fiber_sync.h>
#ifndef TEXTURE_IO_BEGIN
#define TEXTURE_IO_BEGIN() ((void)0)
#define TEXTURE_IO_CHECKPOINT() ((void)0)
#endif

typedef struct {
    const char *path;
    size_t bytes;
    uint32_t crc;
    pvr_ptr_t destination;
    uint32_t fad;
    size_t source_offset, source_bytes;
} texture_read_t;

typedef struct {
    texture_read_t *jobs;
    size_t count, retired, verified, overlap_slices;
    cdrom_request_t *request;
    cdrom_request_status_t status;
    kfiber_t *owner;
    kfiber_event_t *available, *retirement;
    gdrom_direct_sector_type_t type;
    uint64_t progress_ms;
    bool failed, loading_done, dma_pending;
} texture_batch_t;

_Alignas(32) static uint8_t texture_loader_stack[8192];
_Alignas(32) static uint8_t texture_verifier_stack[8192];
static bool texture_batch_active;

static void texture_loader(void *data) {
    texture_batch_t *b=data;
    for(size_t i=0;i<b->count&&!b->failed;++i) {
        texture_read_t *j=&b->jobs[i];
        if(fiber_event_clear(b->retirement)<0)arch_panic("DOTR retirement event reset failed");
        b->request=gdrom_direct_read_sectors_dma_async(j->destination,
            j->fad,j->bytes/2048,b->type,15000,NULL,NULL,NULL);
        if(!b->request) {b->failed=true;break;}
        b->dma_pending=true;
        /* Only the owner pump clears the request and signals retirement. */
        if(fiber_event_wait(b->retirement)<0)
            arch_panic("DOTR texture await failed; destination retained");
        assert(!b->request);
        b->dma_pending=false;
        bool complete=b->status.state==CDROM_REQUEST_COMPLETE&&b->status.completed_bytes==j->bytes;
        if(!complete) {b->failed=true;break;}
        b->retired=i+1;b->progress_ms=timer_ms_gettime64();
        if(fiber_event_set(b->available)<0)arch_panic("DOTR texture notification failed");
    }
    b->loading_done=true;
    if(fiber_event_set(b->available)<0)arch_panic("DOTR texture final notification failed");
}

static void texture_verifier(void *data) {
    texture_batch_t *b=data;
    for(size_t i=0;i<b->count&&!b->failed;++i) {
        while(i>=b->retired&&!b->loading_done&&!b->failed) {
            /* One owner thread: no producer can run between this check and
             * parking, except after wait transfers control to the owner. */
            if(fiber_event_clear(b->available)<0||fiber_event_wait(b->available)<0)
                arch_panic("DOTR texture verifier wait failed");
        }
        if(b->failed||i>=b->retired)break;
        const texture_read_t *j=&b->jobs[i];uint32_t crc=0xffffffff;
        for(size_t offset=0;offset<j->bytes&&!b->failed;offset+=2048) {
            crc=crc32_vram_update(crc,(const uint8_t *)j->destination+offset,2048);
            b->overlap_slices+=b->dma_pending;
            b->progress_ms=timer_ms_gettime64();
            if(fiber_switch(b->owner)<0)arch_panic("DOTR texture verifier yield failed");
        }
        if(b->failed)break;
        if(~crc!=j->crc) {
            printf("DOTR GD_TO_PVR CRC FAIL path=%s got=%08lx expected=%08lx\n",
                j->path,(unsigned long)~crc,(unsigned long)j->crc);
            b->failed=true;break;
        }
        ++b->verified;
    }
}

static bool load_direct_batch(texture_read_t *jobs,size_t count) {
    if(!count)return true;
    TEXTURE_IO_BEGIN();
    assert(!texture_batch_active);texture_batch_active=true;
    const char *stage="drive probe",*path="(batch)";
    gdrom_direct_probe_result_t probe;
    if(gdrom_direct_probe(&probe,4000)<0)goto setup_failed;
    if(probe.result!=ERR_OK&&probe.result!=ERR_DISC_CHG) {errno=EIO;goto setup_failed;}
    /* All ordinary blocking filesystem work precedes fiber dispatch. */
    for(size_t i=0;i<count;++i) {
        texture_read_t *j=&jobs[i];iso9660_file_info_t info;
        stage="file open";path=j->path;
        file_t fd=fs_open(j->path,O_RDONLY);if(fd<0)goto setup_failed;
        stage="file extent";
        int result=fs_iso9660_get_file_info(fd,&info);int error=errno;fs_close(fd);errno=error;
        if(result<0)goto setup_failed;
        size_t source_bytes=j->source_bytes?j->source_bytes:j->bytes;
        if(!j->bytes||j->bytes%2048||j->source_offset%2048||j->source_offset>source_bytes||
            j->bytes>source_bytes-j->source_offset||info.size!=source_bytes||info.sector_count!=source_bytes/2048
            ||info.extent_fad<150||info.ext_attr_length||info.file_unit_size||info.interleave_gap
            ||(info.flags&~ISO9660_FILE_HIDDEN)||!j->destination||((uintptr_t)j->destination&31)) {
            printf("DOTR texture extent rejected path=%s bytes=%lu file=%lu sectors=%lu destination=%p\n",
                path,(unsigned long)j->bytes,(unsigned long)info.size,(unsigned long)info.sector_count,j->destination);
            errno=EINVAL;goto setup_failed;
        }
        if(j->source_offset/2048>UINT32_MAX-info.extent_fad) {errno=EINVAL;goto setup_failed;}
        j->fad=info.extent_fad+j->source_offset/2048;
        TEXTURE_IO_CHECKPOINT();
    }
    texture_batch_t b={.jobs=jobs,.count=count,.progress_ms=timer_ms_gettime64(),
        .type=probe.status.disc_type==CD_CDROM_XA||probe.status.disc_type==CD_CDI
            ?GDROM_DIRECT_SECTOR_MODE2_FORM1:GDROM_DIRECT_SECTOR_MODE1};
    stage="fiber attach";
    b.owner=fiber_attach_ex(KFIBER_ATTACH_MATH_CONTEXT);
    if(!b.owner)goto setup_failed;
    stage="fiber/event create";
    b.retirement=fiber_event_create(false);b.available=fiber_event_create(false);
    kfiber_t *loader=NULL,*verifier=NULL;
    if(b.retirement&&b.available) {
        loader=fiber_create(texture_loader_stack,sizeof(texture_loader_stack),texture_loader,&b);
        verifier=fiber_create(texture_verifier_stack,sizeof(texture_verifier_stack),texture_verifier,&b);
    }
    if(!loader||!verifier) {
        /* No child has run: there are no admitted DMA operations. */
        if(loader&&fiber_destroy(loader)<0)arch_panic("DOTR loader setup cleanup failed");
        if(verifier&&fiber_destroy(verifier)<0)arch_panic("DOTR verifier setup cleanup failed");
        if(b.available&&fiber_event_destroy(b.available)<0)arch_panic("DOTR event setup cleanup failed");
        if(b.retirement&&fiber_event_destroy(b.retirement)<0)arch_panic("DOTR retirement setup cleanup failed");
        goto setup_failed;
    }
    uint64_t began=timer_ms_gettime64(),stop_deadline=0;
    while(fiber_get_state(loader)!=KFIBER_STATE_FINISHED||fiber_get_state(verifier)!=KFIBER_STATE_FINISHED) {
        uint64_t now=timer_ms_gettime64();
        if(!stop_deadline&&(b.failed||now-b.progress_ms>=30000)) {
            b.failed=true;stop_deadline=now+15000;
            if((b.request&&cdrom_request_cancel(b.request)<0)||fiber_event_set(b.available)<0)
                arch_panic("DOTR texture cancellation failed; destinations retained");
        }
        if(stop_deadline&&now>=stop_deadline)
            arch_panic("DOTR texture retirement timeout; destinations retained");
        if(b.request) {
            if(cdrom_request_get_status(b.request,&b.status)<0)
                arch_panic("DOTR texture status failed; destination retained");
            if(b.status.state!=CDROM_REQUEST_QUEUED&&b.status.state!=CDROM_REQUEST_RUNNING) {
                /* Terminal status alone is not a release fence. The request
                 * destructor checks the remaining driver-owned lifetime. */
                if(cdrom_request_destroy(b.request)==0) {
                    b.request=NULL;
                    if(fiber_event_set(b.retirement)<0)arch_panic("DOTR retirement notification failed");
                } else if(errno!=EBUSY)arch_panic("DOTR texture retirement failed");
            }
        }
        if(fiber_get_state(loader)==KFIBER_STATE_READY&&fiber_switch(loader)<0)
            arch_panic("DOTR loader dispatch failed");
        if(fiber_get_state(verifier)==KFIBER_STATE_READY&&fiber_switch(verifier)<0)
            arch_panic("DOTR verifier dispatch failed");
        /* Back on the owner stack, never inside either child fiber. */
        TEXTURE_IO_CHECKPOINT();
        if(fiber_get_state(loader)==KFIBER_STATE_READY||fiber_get_state(verifier)==KFIBER_STATE_READY)thd_pass();
        else if(fiber_get_state(loader)!=KFIBER_STATE_FINISHED)thd_sleep(1);
    }
    if(fiber_destroy(loader)<0||fiber_destroy(verifier)<0||fiber_event_destroy(b.available)<0||fiber_event_destroy(b.retirement)<0)
        arch_panic("DOTR texture batch cleanup failed");
    texture_batch_active=false;
    printf("DOTR GD_TO_PVR FIBERS %s textures=%lu verified=%lu pending_read_crc_slices=%lu elapsed_ms=%llu staging_bytes=0\n",
        b.failed?"FAIL":"PASS",(unsigned long)count,(unsigned long)b.verified,
        (unsigned long)b.overlap_slices,(unsigned long long)(timer_ms_gettime64()-began));fflush(stdout);
    if(b.failed||b.verified!=count) {errno=EIO;return false;}
    return true;
setup_failed:
    {int error=errno;
    texture_batch_active=false;
    printf("DOTR texture batch setup failed stage=%s path=%s errno=%d\n",stage,path,error);
    errno=error;return false;}
}

static bool load_direct(const char *path,size_t size,uint32_t crc,pvr_ptr_t destination) {
    texture_read_t job={.path=path,.bytes=size,.crc=crc,.destination=destination};
    return load_direct_batch(&job,1);
}
