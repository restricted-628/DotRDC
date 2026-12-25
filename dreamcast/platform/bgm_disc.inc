/* A single ISO cursor. Phase 100 owns it until bind; then only the borrowed
 * producer touches it until cancellation has retired that producer. No driver
 * callback enters libADX. Both layouts use music.cache, never a DMA bounce. */
#ifdef DOTR_BGM_LOOKAHEAD
enum { WINDOWS=2 };
#else
enum { WINDOWS=1 };
#endif
enum { SPAN=CACHE/WINDOWS };
/* Resolve fixed-disc extents once per executor attachment, after ISO
 * mount. Never carry a physical address in the generated cue catalogue. */
static const struct { unsigned id,offset,length,total; } cue_index[]={
#define DOTR_BGM_MEMBER_INDEX
#include "bgm_volumes.generated.h"
#undef DOTR_BGM_MEMBER_INDEX
};
static uint32_t cue_fad[sizeof cue_index/sizeof *cue_index];
static gdrom_direct_sector_type_t sector_mode;
static int disc_mount(void) {
    gdrom_direct_probe_result_t probe;
    if(fs_iso9660_get_backend()!=FS_ISO9660_BACKEND_DIRECT ||
       gdrom_direct_probe(&probe,500)<0 || !probe.status_valid || probe.result!=ERR_OK) {
        errno=EIO;
        return -1;
    }
    sector_mode=probe.status.disc_type==CD_CDROM_XA || probe.status.disc_type==CD_CDI ?
        GDROM_DIRECT_SECTOR_MODE2_FORM1 : GDROM_DIRECT_SECTOR_MODE1;
    for(size_t i=0;i<sizeof cue_index/sizeof *cue_index;++i) {
        unsigned family=cue_index[i].id%1000;
        if(i && cue_index[i-1].id%1000==family) {
            cue_fad[i]=cue_fad[i-1];
            continue;
        }
        char path[32];
        snprintf(path,sizeof path,"/cd/BGM/F%04u.ACX",family);
        iso9660_file_info_t f;
        if(fs_iso9660_get_path_info(path,&f)<0) return -1;
        if(f.size!=cue_index[i].total || !f.extent_lba || f.extent_fad!=f.extent_lba+150u ||
           f.sector_count!=(f.size+2047u)/2048u || f.ext_attr_length || f.file_unit_size ||
           f.interleave_gap || (f.flags & (ISO9660_FILE_DIRECTORY|ISO9660_FILE_MULTI_EXTENT))) {
            errno=EBADMSG;
            return -1;
        }
        cue_fad[i]=f.extent_fad;
    }
    return 0;
}
static struct {
    cdrom_request_t *request;
    uint32_t fad;
    unsigned base[WINDOWS], valid[WINDOWS], writing;
    int opening;
} disc;

static int disc_poll(void) {
    if(!disc.request) return 0;
    cdrom_request_status_t s;
    if(cdrom_request_get_status(disc.request,&s)<0 ||
       s.state==CDROM_REQUEST_QUEUED || s.state==CDROM_REQUEST_RUNNING ||
       cdrom_request_destroy(disc.request)<0) return 1;
    disc.request=NULL;
    unsigned i=disc.writing, bytes=music.bytes-disc.base[i];
    if(bytes>SPAN) bytes=SPAN;
    unsigned padded=(bytes+2047u)&~2047u;
    if(s.state!=CDROM_REQUEST_COMPLETE || s.data_bytes!=padded ||
       s.completed_bytes!=padded) {
        errno=s.error ? s.error : EIO;
        return -1;
    }
    disc.valid[i]=bytes;
    return 0;
}

static int disc_drain(void) {
    if(!disc.request) return 0;
    cdrom_request_cancel(disc.request);
    const uint64_t deadline=timer_ms_gettime64()+2000;
    while(disc_poll()>0) {
        if(timer_ms_gettime64()>=deadline) { errno=ETIMEDOUT; return -1; }
        thd_pass();
    }
    return 0;
}

static int disc_start(unsigned base) {
    const unsigned i=(base/SPAN)%WINDOWS;
    unsigned bytes=music.bytes-base;
    if(bytes>SPAN) bytes=SPAN;
    disc.valid[i]=0;
    disc.base[i]=base;
    disc.writing=i;
    disc.request=gdrom_direct_read_sectors_dma_async(music.cache+i*SPAN,disc.fad+base/2048u,
                   (bytes+2047u)/2048u,sector_mode,3000,NULL,NULL,NULL);
    return disc.request ? 1 : -1;
}

/* 1 pending, 0 ready, -1 terminal. An out-of-order loop rewind may need
 * to retire an unrelated lookahead first. Never expose sector padding. */
static int disc_window(unsigned pos,const uint8_t **view,size_t *available) {
    unsigned first=music.member.offset & ~2047u;
    unsigned base=first+((pos-first) & ~(SPAN-1u)), i=(base/SPAN)%WINDOWS;
    int rc=disc_poll();
    if(rc<0) return -1;
    if(disc.base[i]!=base || pos-base>=disc.valid[i])
        return rc ? rc : disc_start(base);
    *view=music.cache+i*SPAN+(pos-base);
    *available=disc.valid[i]-(pos-base);
    return 0;
}

static ptrdiff_t header_read(void *ctx,uint64_t pos,void *dst,size_t bytes) {
    (void)ctx;
    unsigned i=disc.writing;
    if(pos<disc.base[i] || pos-disc.base[i]>=disc.valid[i]) return -1;
    size_t offset=pos-disc.base[i];
    if(bytes>disc.valid[i]-offset) bytes=disc.valid[i]-offset;
    memcpy(dst,music.cache+i*SPAN+offset,bytes);
    return bytes;
}

/* The host libACX listing is sealed with the volume digests. Use it to go
 * straight to the first ADX window; the native decoder still checks the header. */
static int disc_open_member(int id) {
    for(size_t i=0;i<sizeof cue_index/sizeof *cue_index;++i) {
        if(cue_index[i].id!=(unsigned)id) continue;
        if(!cue_fad[i]) { errno=ENODEV; return -1; }
        music.bytes=cue_index[i].total;
        music.archive=(struct kosdec_acx){header_read,NULL,music.bytes,(unsigned)id/1000+1};
        music.member=(struct kosdec_acx_member){&music.archive,(unsigned)id/1000,
                                               cue_index[i].offset,cue_index[i].length};
        memset(&disc,0,sizeof disc);
        disc.fad=cue_fad[i];
        disc.opening=id+1;
        return 0;
    }
    errno=ENOENT;
    return -1;
}

/* libACX has validated the member. Only the owner can replace the cache,
 * between completed jobs. Never expose padding or the next member to ADX. */
static struct kosdec_adx_input_result member_window(void *ctx,uint32_t off,const uint8_t **view) {
    const struct kosdec_acx_member *m=ctx;
    if(off>=m->bytes) return (struct kosdec_adx_input_result){KOSDEC_ADX_INPUT_END,0};
    size_t n;
    int rc=disc_window(m->offset+off,view,&n);
    if(rc) return (struct kosdec_adx_input_result){
        rc>0 ? KOSDEC_ADX_INPUT_WAIT : KOSDEC_ADX_INPUT_ERROR,0};
    if(n>m->bytes-off) n=m->bytes-off;
#ifdef DOTR_BGM_LOOKAHEAD
    unsigned next=m->offset+off+n;
    if(!disc.request && n<m->bytes-off &&
       disc.base[(next/SPAN)%WINDOWS]!=next)
        (void)disc_start(next);
#endif
    return (struct kosdec_adx_input_result){KOSDEC_ADX_INPUT_DATA,n};
}
