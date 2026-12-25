#include <dc/video.h>
#include <dc/maple.h>
#include <dc/maple/vmu.h>
#include <dc/vmufs.h>
#include <dc/vmu_pkg.h>
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#include "dreamcast/block_workers.h"
#include <kos/thread.h>
#else
#include <lz4.h>
#endif
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "dreamcast/save.h"
#include "dreamcast/vmu_load_menu.h"
#include "dreamcast/vmu_save_menu.h"
#include <kos/fs.h>
#include <fcntl.h>
#include "dreamcast/scanout.h"

#ifdef __sh__
#include <kos/init.h>
#include <kos/irq.h>
/* Load and execute the game's overlays in directly mapped P1 RAM. */
#ifdef DOTR_DC_DEVELOPMENT_SERVICES
KOS_INIT_FLAGS(INIT_DEFAULT & ~INIT_MMU);
#else
/* Explicit disc allowlist. Keep the PTY console (including diagnostics),
 * /dev/null, Maple controllers, VMUs and GD-ROM/VFS. No host transport.
 * Build this TU with -fdata-sections so unused init pointers can die too. */
KOS_INIT_FLAGS(INIT_IRQ | INIT_FS_PTY | INIT_FS_NULL | INIT_CONTROLLER |
               INIT_VMU | INIT_CDROM | INIT_NO_DCLOAD);
#endif
#endif

/* VMUFS borrows the service's volume record, never game-state pointers. */
static struct {
    int port;
    vmufs_request_t *req;
    vmufs_volume_info_t volume;
} mc;
static int mc_open;
static dotr_vms_status_t finish_probe(int wait);

void dotr_vms_probe_reset(void) {
    if(mc.req) {
        mc.port=-1;
        finish_probe(0);
    }
}
static vmufs_request_t *save_req;
static uint8_t *save_file;
static const char save_name[]="DOTR-SAVE", save_id[]="DotRDC";

static maple_device_t *save_device(int port) {
    if((unsigned)port>1 || !mc_open) return NULL;
    maple_device_t *d=maple_enum_dev(port,1);
    return d && (d->info.functions&MAPLE_FUNC_MEMCARD) ? d : NULL;
}

static unsigned vms_blocks(size_t payload_bytes) {
    return (sizeof(vmu_hdr_t)+payload_bytes+VMUFS_BLOCK_SIZE-1)/VMUFS_BLOCK_SIZE;
}

enum { VMS_LZ4_HEADER = 8 };
static const char vms_lz4_magic[]="DRL1";

#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
/* The menu needs an exact block count before it can admit the write.
 * Yield the game thread, never the carrier, until the stack job retires. */
static int vms_codec(lz4_block_direction_t direction,lz4_block_job_t *job) {
    while(dotr_block_submit(direction,job)<0) {
        if(errno!=EAGAIN) return 0;
        thd_pass();
    }
    size_t bytes;
    int rc;
    while(!(rc=lz4_block_poll(job,&bytes))) thd_pass();
    return rc>0 ? (int)bytes : 0;
}

/* Large decoded records need not stay resident through gameplay. All
 * jobs below are collected synchronously before resizing or discarding. */
static void *vms_buffer;
static size_t vms_capacity;
static void release_vms_buffer(void) {
    free(vms_buffer);
    vms_buffer=NULL;
    vms_capacity=0;
}

struct vms_output {
    uint8_t *record;
    const uint8_t *expected;
};

static int consume_vms(void *payload,size_t length,void *extra,size_t capacity,void *data) {
    (void)extra;
    (void)capacity;
    struct vms_output *out=data;
    int ok=out->expected ? dotr_save_matches(payload,length,out->expected)
                         : dotr_save_decode(payload,length,out->record);
    return ok ? 0 : EILSEQ;
}
#endif

/* DRL1: four magic bytes, the little-endian inner DRS length, then
 * one LZ4 Block. Only store it if the new VMS needs fewer blocks. */
static uint8_t *compress_vms_payload(const uint8_t *payload,size_t *length,uint8_t *scratch) {
    size_t limit=(vms_blocks(*length)-1)*VMUFS_BLOCK_SIZE;
    if(limit<=sizeof(vmu_hdr_t)+VMS_LZ4_HEADER) return NULL;
    size_t capacity=limit-sizeof(vmu_hdr_t)-VMS_LZ4_HEADER;
    /* A result saving at least one block fits the consumed capture record. */
    _Static_assert((DOTR_SAVE_MAX+sizeof(vmu_hdr_t)-1)/VMUFS_BLOCK_SIZE*VMUFS_BLOCK_SIZE
                   <= DOTR_SAVE_BYTES+sizeof(vmu_hdr_t),
                   "compressed save must fit a capture record");
    uint8_t *packed=scratch ? scratch : malloc(VMS_LZ4_HEADER+capacity);
    if(!packed) return NULL;

#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    lz4_block_job_t job={.source=payload,.source_bytes=*length,
        .destination=packed+VMS_LZ4_HEADER,.destination_bytes=capacity};
    int bytes=vms_codec(LZ4_BLOCK_ENCODE,&job);
#else
    /* Raw blocks only. Borrow the linked fast encoder's state on the heap,
     * never on the game stack or for the lifetime of the async write. */
    size_t state_bytes=(size_t)LZ4_sizeofState();
    void *state=aligned_alloc(8,(state_bytes+7)&~(size_t)7);
    if(!state) {
        if(!scratch) free(packed);
        return NULL;
    }
    int bytes=LZ4_compress_fast_extState(state,(const char *)payload,
                    (char *)packed+VMS_LZ4_HEADER,(int)*length,(int)capacity,1);
    free(state);
#endif
    if(bytes<=0) {
        if(!scratch) free(packed);
        return NULL;
    }
    memcpy(packed,vms_lz4_magic,4);
    for(unsigned i=0;i<4;i++) packed[4+i]=(uint8_t)(*length>>(8*i));
    *length=VMS_LZ4_HEADER+(size_t)bytes;
    return packed;
}

static uint8_t *prepare_vms_payload(const uint8_t *record,size_t *length,
                                    uint8_t *inner,uint8_t *packed_work) {
    uint8_t *payload=inner;
    if(inner) *length=dotr_save_encode(record,inner,DOTR_SAVE_BYTES);
    if(!inner || !*length) {
        /* No free second slot on overwrite. A dense DRS1 can also be
         * five bytes larger than a slot. Never truncate either record. */
        if(!*length) *length=dotr_save_encode(record,NULL,0);
        if(!*length) return NULL;
        payload=malloc(*length);
        if(!payload) return NULL;
        if(dotr_save_encode(record,payload,*length)!=*length) {
            free(payload);
            return NULL;
        }
    }
    uint8_t *packed=compress_vms_payload(payload,length,packed_work);
    if(packed) {
        if(payload!=inner) free(payload);
        return packed;
    }
    return payload;
}

unsigned dotr_vms_blocks(const uint8_t *record) {
    size_t length=dotr_save_encode(record,NULL,0);
    if(!length) return 0;
    if(vms_blocks(length)>1) {
        uint8_t *payload=prepare_vms_payload(record,&length,NULL,NULL);
        if(!payload) return 0;
        free(payload);
    }
    return vms_blocks(length);
}
int dotr_vms_fits(int port,const uint8_t *record) {
    maple_device_t *d=save_device(port);
    vmufs_volume_info_t v;
    if(!d || vmufs_get_volume_info(d,&v)<0 ||
       (v.state!=VMUFS_VOLUME_READY && v.state!=VMUFS_VOLUME_DEGRADED)) return -1;
    unsigned blocks=dotr_vms_blocks(record);
    return blocks ? v.validation.free_blocks>=blocks : -1;
}
int dotr_vms_exists(int port) {
    maple_device_t *d=save_device(port);
    vmu_dir_t entry;
    if(!d) return -1;
    errno=0;
    if(vmufs_get_file_info(d,save_name,&entry)==0) return 1;
    return errno==ENOENT ? 0 : -1;
}

static int decode_vms_payload(const uint8_t *payload,size_t length,
                              uint8_t *scratch,const uint8_t *expected) {
    if(length>=4 && !memcmp(payload,vms_lz4_magic,4)) {
        if(length<=VMS_LZ4_HEADER || length>DOTR_SAVE_MAX) return 0;
        uint32_t decoded_length=0;
        for(unsigned i=0;i<4;i++) decoded_length|=(uint32_t)payload[4+i]<<(8*i);
        if(decoded_length<5 || decoded_length>DOTR_SAVE_MAX) return 0;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
        if(decoded_length>DOTR_BLOCK_SCRATCH && decoded_length>vms_capacity) {
            release_vms_buffer();
            vms_buffer=malloc(decoded_length);
            if(!vms_buffer) return 0;
            vms_capacity=decoded_length;
        }
        struct vms_output output={scratch,expected};
        lz4_block_job_t job={.source=payload+VMS_LZ4_HEADER,
            .source_bytes=length-VMS_LZ4_HEADER,.destination_bytes=decoded_length,
            .destination=decoded_length>DOTR_BLOCK_SCRATCH ? vms_buffer : NULL,
            .consume=consume_vms,.data=&output};
        return vms_codec(LZ4_BLOCK_DECODE,&job)>0;
#else
        uint8_t *unpacked=malloc(decoded_length);
        if(!unpacked) return 0;
        int n=LZ4_decompress_safe((const char *)payload+VMS_LZ4_HEADER,
                    (char *)unpacked,(int)(length-VMS_LZ4_HEADER),(int)decoded_length);
        if(n!=(int)decoded_length) {
            free(unpacked);
            return 0;
        }
        int ok=expected ? dotr_save_matches(unpacked,decoded_length,expected)
                        : dotr_save_decode(unpacked,decoded_length,scratch);
        free(unpacked);
        return ok;
#endif
    }
    return expected ? dotr_save_matches(payload,length,expected)
                    : dotr_save_decode(payload,length,scratch);
}

static int read_named_record(maple_device_t *d,const char *name,uint8_t *scratch,
                             const uint8_t *expected) {
    void *file=NULL;
    int bytes=0, ok=0;
    vmu_pkg_t pkg;
    if(!d || (!scratch && !expected) || vmufs_read(d,name,&file,&bytes)<0) return 0;
    if(bytes>0 && vmu_pkg_parse(file,(size_t)bytes,&pkg)==0 &&
       !strcmp(pkg.app_id,save_id) && pkg.data_len>0)
        ok=decode_vms_payload(pkg.data,(size_t)pkg.data_len,scratch,expected);
    free(file);
    return ok;
}
static int read_record(maple_device_t *d,uint8_t *scratch,const uint8_t *expected) {
    int ok=read_named_record(d,save_name,scratch,expected);
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    release_vms_buffer();
#endif
    return ok;
}
int dotr_vms_load(int port,uint8_t *scratch) { return read_record(save_device(port),scratch,NULL); }
int dotr_vms_writing(void) { return save_req!=NULL; }
/* Poll result: 0 pending, 1 committed, -2 insufficient space, -1 failure.
 * A failed post-commit cleanup is not an invitation to retry the write. */
int dotr_vms_finish(int wait) {
    vmufs_request_status_t s;
    if(!save_req) return -1;
    int rv=wait ? vmufs_request_wait(save_req,0,&s) : vmufs_request_get_status(save_req,&s);
    if(rv<0 || s.state==VMUFS_REQUEST_QUEUED || s.state==VMUFS_REQUEST_RUNNING) return 0;
    if(vmufs_request_destroy(save_req)<0) return 0;
    free(save_file); save_file=NULL; save_req=NULL;
    if(s.state==VMUFS_REQUEST_COMPLETE && s.result==0) return 1;
    if(s.committed && s.result==-8) {
        printf("DotR: VMU save committed; old blocks could not be reclaimed\n");
        return 1;
    }
    return s.result==-7 || s.error==ENOSPC ? -2 : -1;
}
static uint8_t *build_save_package(const uint8_t *record,int *bytes,
                                   uint8_t *inner,uint8_t *packed_work) {
    size_t len=0;
    uint8_t *payload=prepare_vms_payload(record,&len,inner,packed_work);
    if(!payload) return NULL;
    vmu_pkg_t pkg={0};
    strcpy(pkg.app_id,save_id);
    strcpy(pkg.desc_short,"DotRDC save");
    strcpy(pkg.desc_long,"Duelists of the Roses");
    pkg.data=payload; pkg.data_len=(int)len;
    uint8_t *file=NULL;
    int built=vmu_pkg_build(&pkg,&file,bytes)==0;
    if(payload!=inner && payload!=packed_work) free(payload);
    return built ? file : NULL;
}

/* Takes custody of file on success. The caller frees it on refusal. */
static int submit_save_package(maple_device_t *d,const char *name,uint8_t *file,
                               int bytes,int flags) {
    if(save_req) return -1;
    save_req=vmufs_write_async(d,name,file,bytes,flags,NULL,NULL);
    if(!save_req) return -1;
    save_file=file;
    return 0;
}

int dotr_vms_write(int port,const uint8_t *record,const uint8_t *old) {
    maple_device_t *d=save_device(port);
    if(!d || save_req || !record) return -1;
    if(old && !read_record(d,NULL,old)) return -1;
    int bytes=0;
    uint8_t *file=build_save_package(record,&bytes,NULL,NULL);
    if(!file) return -1;
    int result=submit_save_package(d,save_name,file,bytes,old?VMUFS_OVERWRITE:0);
    if(result<0) free(file);
    return result;
}

static const char picker_names[DOTR_VMU_PICKER_SAVE_SLOTS][DOTR_VMU_PICKER_FILENAME_LEN]={
    "DOTR-SAVE","DOTR-SAVE-02","DOTR-SAVE-03"
};
static volatile uint32_t picker_generation[MAPLE_PORT_COUNT][MAPLE_UNIT_COUNT];
static volatile uint32_t picker_bus_generation;
static uint32_t picker_revision;
static struct {
    struct dotr_vmu_picker_view view;
    enum dotr_vmu_save_stage stage;
    enum dotr_vmu_load_stage load_stage;
    uint32_t bus_generation, generation;
    uint32_t card_generations[DOTR_VMU_PICKER_MAX_CARDS];
    vmu_dir_t entries[DOTR_VMU_PICKER_SAVE_SLOTS];
    uint8_t port, unit, bank;
    unsigned slot;
    int scan_pending, overwrite, submitted;
    int bytes;
    uint8_t *package;
} picker;

/* The VMU callback owns these counters while the game is running. */
static void picker_attachment_changed(maple_device_t *dev,void *unused) {
    (void)unused;
    if((unsigned)dev->port<MAPLE_PORT_COUNT && (unsigned)dev->unit<MAPLE_UNIT_COUNT) {
        ++picker_generation[dev->port][dev->unit];
        ++picker_bus_generation;
    }
}

static maple_device_t *picker_device(unsigned port,unsigned unit,uint32_t *generation) {
#ifdef __sh__
    irq_mask_t mask=irq_disable();
#endif
    maple_device_t *d=maple_enum_dev(port,unit);
    *generation=picker_generation[port][unit];
    if(d && !(d->info.functions&MAPLE_FUNC_MEMCARD)) d=NULL;
#ifdef __sh__
    irq_restore(mask);
#endif
    return d;
}

static maple_device_t *picker_target(void) {
    uint32_t generation;
    maple_device_t *d=picker_device(picker.port,picker.unit,&generation);
    return generation==picker.generation ? d : NULL;
}

static int picker_same_bank(maple_device_t *d) {
    vmu_memcard_bank_info_t bank;
    return d && vmu_memcard_get_bank_info(d,&bank)==MAPLE_EOK &&
           bank.current_bank==picker.bank && picker_target()==d;
}

static void picker_publish(void) {
    if(++picker_revision==0) ++picker_revision;
    picker.view.revision=picker_revision;
}

static void picker_discard(void) {
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    release_vms_buffer();
#endif
    free(picker.package);
    picker.package=NULL;
}

static void picker_cards(enum dotr_vmu_picker_mode mode) {
    picker_discard();
    picker.scan_pending=0;
    picker.bus_generation=picker_bus_generation;
    picker.view=(struct dotr_vmu_picker_view){
        .mode=mode,.selected_card=DOTR_VMU_PICKER_NO_CARD
    };
    /* Campaign Save targets the first VMU on player one's controller.
     * Continue still lets the player recover files from any port. */
    const unsigned ports=mode==DOTR_VMU_PICKER_SAVE ? 1 : MAPLE_PORT_COUNT;
    for(unsigned port=0;port<ports;port++) {
        for(unsigned unit=1;unit<MAPLE_UNIT_COUNT;unit++) {
            uint32_t generation;
            if(picker_device(port,unit,&generation)) {
                unsigned i=picker.view.card_count++;
                picker.card_generations[i]=generation;
                picker.view.cards[i]=(struct dotr_vmu_picker_card){
                    .key=i+1,.port=port,.unit=unit,.status=DOTR_VMU_CARD_CHECKING
                };
                if(mode==DOTR_VMU_PICKER_SAVE) break;
            }
        }
    }
    picker_publish();
}

static void picker_load_cards(void) {
    picker_cards(DOTR_VMU_PICKER_LOAD);
    picker.load_stage=picker.view.card_count ? DOTR_VMU_LOAD_PICK_CARD : DOTR_VMU_LOAD_NO_VMU;
}

static void picker_watch(void) {
#ifdef __sh__
    irq_mask_t mask=irq_disable();
#endif
    maple_attach_callback(MAPLE_FUNC_MEMCARD,picker_attachment_changed,NULL);
    maple_detach_callback(MAPLE_FUNC_MEMCARD,picker_attachment_changed,NULL);
#ifdef __sh__
    irq_restore(mask);
#endif
}

static enum dotr_vmu_picker_card_status picker_volume_status(vmufs_volume_state_t state) {
    switch(state) {
    case VMUFS_VOLUME_READY: return DOTR_VMU_CARD_READY;
    case VMUFS_VOLUME_DEGRADED: return DOTR_VMU_CARD_DEGRADED;
    case VMUFS_VOLUME_UNFORMATTED: return DOTR_VMU_CARD_UNFORMATTED;
    case VMUFS_VOLUME_CORRUPT: return DOTR_VMU_CARD_CORRUPT;
    case VMUFS_VOLUME_UNSUPPORTED: return DOTR_VMU_CARD_UNSUPPORTED;
    }
    return DOTR_VMU_CARD_IO_ERROR;
}

static unsigned picker_decimal(uint8_t bcd) {
    unsigned hi=bcd>>4, lo=bcd&15;
    return hi<10 && lo<10 ? 10*hi+lo : 100u;
}

static struct dotr_vmu_picker_stamp picker_stamp(const vmu_timestamp_t *stamp) {
    unsigned c=picker_decimal(stamp->cent),y=picker_decimal(stamp->year);
    unsigned m=picker_decimal(stamp->month),d=picker_decimal(stamp->day);
    unsigned h=picker_decimal(stamp->hour),min=picker_decimal(stamp->min);
    if(c>99 || y>99 || !m || m>12 || !d || d>31 || h>23 || min>59)
        return (struct dotr_vmu_picker_stamp){0};
    return (struct dotr_vmu_picker_stamp){100*c+y,m,d,h,min};
}

static int picker_select_card(unsigned index) {
    const struct dotr_vmu_picker_card *card=&picker.view.cards[index];
    picker.port=card->port;
    picker.unit=card->unit;
    picker.generation=picker.card_generations[index];
    if(!picker_target()) return 0;
    picker.view.selected_card=index;
    picker.view.row_count=picker.view.mode==DOTR_VMU_PICKER_SAVE ?
                         DOTR_VMU_PICKER_MAX_ROWS : DOTR_VMU_PICKER_SAVE_SLOTS;
    for(unsigned i=0;i<DOTR_VMU_PICKER_SAVE_SLOTS;i++) {
        struct dotr_vmu_picker_row *row=&picker.view.rows[i];
        *row=(struct dotr_vmu_picker_row){
            .kind=DOTR_VMU_ROW_FILE,.status=DOTR_VMU_ROW_CHECKING,.slot=i+1
        };
        memcpy(row->filename,picker_names[i],sizeof(row->filename));
    }
    picker.view.rows[DOTR_VMU_PICKER_SAVE_SLOTS]=(struct dotr_vmu_picker_row){
        .kind=DOTR_VMU_ROW_NEW_SAVE,.status=DOTR_VMU_ROW_CHECKING
    };
    picker.scan_pending=1;
    picker_publish();
    return 1;
}

static void picker_save_files(void) {
    picker.stage=picker.view.card_count && picker_select_card(0)
        ? DOTR_VMU_SAVE_PICK_FILE : DOTR_VMU_SAVE_NO_VMU;
}

static void picker_save_begin(void) {
    picker_cards(DOTR_VMU_PICKER_SAVE);
    picker_save_files();
}

/* A single bounded metadata scan on the menu storage step. Full packages
 * are read only after the player chooses an occupied row. */
static void picker_scan_files(void) {
    picker.scan_pending=0;
    struct dotr_vmu_picker_card *card=&picker.view.cards[picker.view.selected_card];
    maple_device_t *d=picker_target();
    vmu_memcard_bank_info_t bank;
    vmufs_volume_info_t volume;
    vmu_dir_t *dir=NULL;
    int count=0;
    card->status=DOTR_VMU_CARD_IO_ERROR;
    if(d && vmu_memcard_get_bank_info(d,&bank)==MAPLE_EOK &&
       vmufs_get_volume_info(d,&volume)==0) {
        picker.bank=bank.current_bank;
        card->status=picker_volume_status(volume.state);
        if(card->status==DOTR_VMU_CARD_READY || card->status==DOTR_VMU_CARD_DEGRADED) {
            if(vmufs_readdir(d,&dir,&count)!=0 || !picker_same_bank(d)) {
                card->status=DOTR_VMU_CARD_IO_ERROR;
            } else {
                card->free_blocks=volume.validation.free_blocks;
                card->free_directory_entries=volume.validation.free_dir_entries;
            }
        }
    }
    int available=card->status==DOTR_VMU_CARD_READY || card->status==DOTR_VMU_CARD_DEGRADED;
    struct dotr_vmu_picker_row *create=&picker.view.rows[DOTR_VMU_PICKER_SAVE_SLOTS];
    create->status=available ? DOTR_VMU_ROW_NO_SLOT : DOTR_VMU_ROW_UNAVAILABLE;
    for(unsigned i=0;i<DOTR_VMU_PICKER_SAVE_SLOTS;i++) {
        struct dotr_vmu_picker_row *row=&picker.view.rows[i];
        row->status=available ? DOTR_VMU_ROW_EMPTY : DOTR_VMU_ROW_UNAVAILABLE;
        if(!available) continue;
        for(int j=0;j<count;j++) {
            if(strncmp(dir[j].filename,row->filename,VMU_FILENAME_SIZE)!=0) continue;
            picker.entries[i]=dir[j];
            picker.entries[i].dirty=0;
            row->blocks=dir[j].filesize;
            row->stamp=picker_stamp(&dir[j].timestamp);
            row->status=DOTR_VMU_ROW_UNSUPPORTED;
            if(dir[j].filetype==VMUFS_FILETYPE_DATA && dir[j].hdroff==0 &&
               dir[j].filesize<=vms_blocks(DOTR_SAVE_MAX)) {
                row->status=DOTR_VMU_ROW_CANDIDATE;
                row->key=i+1;
            }
            break;
        }
        if(row->status!=DOTR_VMU_ROW_EMPTY || picker.view.mode!=DOTR_VMU_PICKER_SAVE) continue;
        row->key=i+1;
        if(!create->slot) {
            create->slot=row->slot;
            memcpy(create->filename,row->filename,sizeof(create->filename));
            create->status=DOTR_VMU_ROW_READY;
            create->key=DOTR_VMU_PICKER_MAX_ROWS;
        }
    }
    free(dir);
    picker_publish();
}

static const struct dotr_vmu_picker_row *picker_find_row(dotr_vmu_picker_key_t key) {
    for(unsigned i=0;i<picker.view.row_count;i++)
        if(picker.view.rows[i].key==key) return &picker.view.rows[i];
    return NULL;
}

static enum dotr_vmu_save_stage picker_space(maple_device_t *d) {
    vmufs_volume_info_t volume;
    if(vmufs_get_volume_info(d,&volume)!=0 ||
       (volume.state!=VMUFS_VOLUME_READY && volume.state!=VMUFS_VOLUME_DEGRADED) ||
       !picker_same_bank(d))
        return DOTR_VMU_SAVE_FAILED;
    size_t blocks=(picker.bytes+VMUFS_BLOCK_SIZE-1)/VMUFS_BLOCK_SIZE;
    if(volume.validation.free_blocks<blocks ||
       (!picker.overwrite && !volume.validation.free_dir_entries))
        return DOTR_VMU_SAVE_NO_SPACE;
    return DOTR_VMU_SAVE_SAVING;
}

static int picker_resolve_file(maple_device_t *d,const char *name) {
    vmu_dir_t info;
    errno=0;
    int result=vmufs_get_file_info(d,name,&info);
    if(!picker.overwrite) return result<0 && errno==ENOENT;
    return result==0 && info.filetype==VMUFS_FILETYPE_DATA && info.hdroff==0 &&
           info.filesize<=vms_blocks(DOTR_SAVE_MAX);
}

static void picker_check(uint8_t *record,uint8_t *old,int (*capture)(uint8_t *),
                         int (*verify)(uint8_t *)) {
    maple_device_t *d=picker_target();
    const char *name=picker_names[picker.slot];
    picker.stage=DOTR_VMU_SAVE_FAILED;
    if(!picker_same_bank(d) || !picker_resolve_file(d,name) ||
       (picker.overwrite && (!read_named_record(d,name,old,NULL) || !verify(old))) ||
       !capture(record)) return;
    /* Consume the capture only after DRS encoding. Keep the confirmed old
     * record intact for the second compare just before async submission.
     * Only the final, independently owned VMS survives this menu step. */
    picker.package=build_save_package(record,&picker.bytes,picker.overwrite ? NULL : old,record);
    if(!picker.package) return;
    picker.stage=picker_space(d);
    if(picker.stage!=DOTR_VMU_SAVE_SAVING) picker_discard();
    else if(picker.overwrite) picker.stage=DOTR_VMU_SAVE_OVERWRITE;
}

static void picker_submit(const uint8_t *old) {
    maple_device_t *d=picker_target();
    const char *name=picker_names[picker.slot];
    picker.stage=DOTR_VMU_SAVE_FAILED;
    if(picker.package && picker_same_bank(d) && picker_resolve_file(d,name) &&
       (!picker.overwrite || read_named_record(d,name,NULL,old))) {
        picker.stage=picker_space(d);
        if(picker.stage==DOTR_VMU_SAVE_SAVING) {
            if(submit_save_package(d,name,picker.package,picker.bytes,
                                   picker.overwrite?VMUFS_OVERWRITE:0)==0) {
                picker.package=NULL;
                picker.submitted=1;
            } else {
                picker.stage=DOTR_VMU_SAVE_FAILED;
            }
        }
    }
    picker_discard();
}

void dotr_vmu_save_step(const struct dotr_vmu_save_input *input,
                        struct dotr_vmu_save_output *output,uint8_t *record,
                        uint8_t *old,int (*capture)(uint8_t *),
                        int (*verify)(uint8_t *)) {
    enum dotr_vmu_save_action action=input ? input->action : DOTR_VMU_SAVE_POLL;
    int current=input && input->key && input->revision==picker.view.revision;
    switch(picker.stage) {
    case DOTR_VMU_SAVE_CLOSED:
        if(action!=DOTR_VMU_SAVE_BEGIN) break;
        dotr_vms_probe_reset();
        if(!mc_open || save_req || mc.req || picker.load_stage!=DOTR_VMU_LOAD_CLOSED) {
            picker.stage=DOTR_VMU_SAVE_FAILED;
            break;
        }
        picker_watch();
        picker_save_begin();
        break;
    case DOTR_VMU_SAVE_NO_VMU:
        if(action==DOTR_VMU_SAVE_ACKNOWLEDGE || action==DOTR_VMU_SAVE_BACK) {
            picker.stage=DOTR_VMU_SAVE_CLOSED;
            break;
        }
        /* A newly attached VMU can appear while the notice is visible. */
        if(picker.bus_generation!=picker_bus_generation) picker_save_begin();
        break;
    case DOTR_VMU_SAVE_PICK_FILE:
        if(action==DOTR_VMU_SAVE_BACK) picker.stage=DOTR_VMU_SAVE_CLOSED;
        /* Never silently move an open file list to another attachment. */
        else if(!picker_target()) picker.stage=DOTR_VMU_SAVE_FAILED;
        else if(picker.scan_pending) picker_scan_files();
        else if(action==DOTR_VMU_SAVE_SELECT_FILE && current) {
            const struct dotr_vmu_picker_row *row=picker_find_row(input->key);
            if(row) {
                picker.slot=row->slot-1;
                picker.overwrite=row->status==DOTR_VMU_ROW_CANDIDATE;
                picker.stage=DOTR_VMU_SAVE_CHECKING;
            }
        }
        break;
    case DOTR_VMU_SAVE_CHECKING:
        if(action==DOTR_VMU_SAVE_BACK) picker_save_files();
        else picker_check(record,old,capture,verify);
        break;
    case DOTR_VMU_SAVE_OVERWRITE:
        if(action==DOTR_VMU_SAVE_BACK) {
            picker_discard();
            picker_save_files();
        } else if(action==DOTR_VMU_SAVE_OVERWRITE_YES) {
            picker.stage=DOTR_VMU_SAVE_SAVING;
        }
        break;
    case DOTR_VMU_SAVE_SAVING:
        if(picker.submitted) {
            int result=dotr_vms_finish(0);
            if(result) {
                picker.submitted=0;
                if(!picker_same_bank(picker_target())) picker.stage=DOTR_VMU_SAVE_FAILED;
                else if(result==1) picker.stage=DOTR_VMU_SAVE_COMPLETE;
                else picker.stage=result==-2 ? DOTR_VMU_SAVE_NO_SPACE : DOTR_VMU_SAVE_FAILED;
            }
        } else if(action==DOTR_VMU_SAVE_PRESENTED) picker_submit(old);
        else if(action==DOTR_VMU_SAVE_BACK) {
            picker_discard();
            picker_save_files();
        }
        break;
    case DOTR_VMU_SAVE_NO_SPACE:
    case DOTR_VMU_SAVE_COMPLETE:
    case DOTR_VMU_SAVE_FAILED:
        if(action==DOTR_VMU_SAVE_ACKNOWLEDGE || action==DOTR_VMU_SAVE_BACK)
            picker.stage=DOTR_VMU_SAVE_CLOSED;
        break;
    }
    output->stage=picker.stage;
    output->view=picker.view;
}

/* Match the exact directory entry the player activated on the selected
 * attachment and visible bank. vmufs_get_file_info clears dirty. */
static int picker_load_file_is_current(maple_device_t *d,const char *name) {
    vmu_dir_t info;
    return picker_same_bank(d) && vmufs_get_file_info(d,name,&info)==0 &&
           !memcmp(&info,&picker.entries[picker.slot],sizeof(info)) && picker_target()==d;
}

static int picker_read_load(uint8_t *record,int (*verify)(uint8_t *),
                            int (*restore)(const uint8_t *)) {
    maple_device_t *d=picker_target();
    const char *name=picker_names[picker.slot];
    int ok=picker_load_file_is_current(d,name) &&
           read_named_record(d,name,record,NULL) && verify(record) &&
           picker_load_file_is_current(d,name) && restore(record);
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    release_vms_buffer();
#endif
    return ok;
}

void dotr_vmu_load_step(const struct dotr_vmu_load_input *input,
                        struct dotr_vmu_load_output *output,uint8_t *record,
                        int (*verify)(uint8_t *),int (*restore)(const uint8_t *)) {
    enum dotr_vmu_load_action action=input ? input->action : DOTR_VMU_LOAD_POLL;
    int current=input && input->key && input->revision==picker.view.revision;
    switch(picker.load_stage) {
    case DOTR_VMU_LOAD_CLOSED:
        if(action!=DOTR_VMU_LOAD_BEGIN) break;
        dotr_vms_probe_reset();
        if(!mc_open || save_req || mc.req || picker.stage!=DOTR_VMU_SAVE_CLOSED) {
            picker.load_stage=DOTR_VMU_LOAD_FAILED;
            break;
        }
        picker_watch();
        picker_load_cards();
        break;
    case DOTR_VMU_LOAD_NO_VMU:
        if(action==DOTR_VMU_LOAD_ACKNOWLEDGE) {
            picker.load_stage=DOTR_VMU_LOAD_CLOSED;
            break;
        }
        __attribute__((fallthrough));
    case DOTR_VMU_LOAD_PICK_CARD:
        if(action==DOTR_VMU_LOAD_BACK) picker.load_stage=DOTR_VMU_LOAD_CLOSED;
        else if(picker.bus_generation!=picker_bus_generation) picker_load_cards();
        else if(action==DOTR_VMU_LOAD_SELECT_CARD && current &&
                input->key<=picker.view.card_count) {
            if(picker_select_card(input->key-1)) picker.load_stage=DOTR_VMU_LOAD_PICK_FILE;
            else picker_load_cards();
        }
        break;
    case DOTR_VMU_LOAD_PICK_FILE:
        if(action==DOTR_VMU_LOAD_BACK || !picker_target()) picker_load_cards();
        else if(picker.scan_pending) picker_scan_files();
        else if(action==DOTR_VMU_LOAD_SELECT_FILE && current) {
            const struct dotr_vmu_picker_row *row=picker_find_row(input->key);
            if(row && row->status==DOTR_VMU_ROW_CANDIDATE) {
                picker.slot=row->slot-1;
                picker.load_stage=DOTR_VMU_LOAD_CHECKING;
            }
        }
        break;
    case DOTR_VMU_LOAD_CHECKING:
        if(action==DOTR_VMU_LOAD_BACK) picker_load_cards();
        else picker.load_stage=picker_load_file_is_current(picker_target(),picker_names[picker.slot]) ?
                               DOTR_VMU_LOAD_LOADING : DOTR_VMU_LOAD_FAILED;
        break;
    case DOTR_VMU_LOAD_LOADING:
        if(action==DOTR_VMU_LOAD_BACK) picker_load_cards();
        else if(action==DOTR_VMU_LOAD_PRESENTED)
            picker.load_stage=picker_read_load(record,verify,restore) ?
                              DOTR_VMU_LOAD_COMPLETE : DOTR_VMU_LOAD_FAILED;
        break;
    case DOTR_VMU_LOAD_COMPLETE:
    case DOTR_VMU_LOAD_FAILED:
        if(action==DOTR_VMU_LOAD_ACKNOWLEDGE || action==DOTR_VMU_LOAD_BACK)
            picker.load_stage=DOTR_VMU_LOAD_CLOSED;
        break;
    }
    output->stage=picker.load_stage;
    output->view=picker.view;
}

/* Original mcInit binds the service; absence of media isn't an init error.
 * The KOS VMU root exists even when no unit is plugged in. No card writes. */
int dotr_card_service_ready(void) {
    file_t root=fs_open("/vmu",O_RDONLY|O_DIR);
    if(root==FILEHND_INVALID) return 0;
    if(fs_close(root)<0) return 0;
    mc_open=1;
    return 1;
}

static dotr_vms_status_t finish_probe(int wait) {
    vmufs_request_status_t s;
    int r=wait ? vmufs_request_wait(mc.req,0,&s) : vmufs_request_get_status(mc.req,&s);
    if(r<0 || s.state==VMUFS_REQUEST_QUEUED || s.state==VMUFS_REQUEST_RUNNING)
        return DOTR_VMS_PENDING;
    if(vmufs_request_destroy(mc.req)<0) return DOTR_VMS_PENDING;
    mc.req=NULL;
    if(s.state!=VMUFS_REQUEST_COMPLETE || s.result) return DOTR_VMS_ERROR;
    switch(mc.volume.state) {
    case VMUFS_VOLUME_UNFORMATTED: return DOTR_VMS_UNFORMATTED;
    case VMUFS_VOLUME_READY:
    case VMUFS_VOLUME_DEGRADED: return DOTR_VMS_READY;
    default: return DOTR_VMS_ERROR;
    }
}

dotr_vms_status_t dotr_vms_probe(int port) {
    if(!mc_open || (unsigned)port>1) return DOTR_VMS_ERROR;
    if(mc.req) {
        dotr_vms_status_t result=finish_probe(0);
        /* A port change drains the previous request without publishing it. */
        return mc.port==port ? result : DOTR_VMS_PENDING;
    }
    maple_device_t *dev=save_device(port);
    if(!dev) return DOTR_VMS_ABSENT;
    mc.port=port;
    mc.req=vmufs_get_volume_info_async(dev,&mc.volume,NULL,NULL);
    return mc.req ? finish_probe(0) : DOTR_VMS_ERROR;
}

int dotr_card_service_end(void) {
    if(save_req && dotr_vms_finish(1)==0) return 0;
    if(mc.req && finish_probe(1)==DOTR_VMS_PENDING) return 0;
    picker_discard();
    picker.submitted=0;
    picker.stage=DOTR_VMU_SAVE_CLOSED;
    picker.load_stage=DOTR_VMU_LOAD_CLOSED;
    mc_open=0;
    return 1;
}
#ifdef DOTR_TEST_BOOT_REFERENCE
extern int *sceGsGetGParam(void);
int sceGsSyncV(int mode) {
    (void)mode; /* original waits regardless of this argument */
    vid_scanout_status_t s;
    vid_waitvbl();
    if(!((short *)sceGsGetGParam())[0]) return 1;
    if(vid_get_scanout_status(&s)<0) return -1;
    return s.field;
}
#endif

#if defined(__sh__) || defined(DOTR_BOOT_FRAME_TEST)
#include <arch/arch.h>
#include <dc/minifont.h>
#include <unistd.h>

/* Only after the first /cd probe failed and before game display admission. */
void dotr_boot_disc_failure(void) {
    static const char message[] = "Could not read the DotRDC game disc.";
    static const char hint[] = "Insert the game disc, then start again.";
    enum { x = 32, y = 48, line_step = 24, glyph_width = 8,
           glyph_height = 16, message_seconds = 3 };
    vid_framebuffer_info_t fb;

    /* Let libc and KOS retire owners before entering the system menu. */
    arch_set_exit_path(ARCH_EXIT_MENU);
    if(vid_get_framebuffer_info(VID_FRAMEBUFFER_DISPLAYED, &fb) < 0 ||
       !fb.address || fb.index < 0 || fb.pixel_mode != PM_RGB565 ||
       fb.stride_bytes != fb.width * sizeof(uint16_t) ||
       fb.height < y + line_step + glyph_height ||
       fb.width < x + (sizeof(hint) - 1) * glyph_width ||
       fb.capacity_bytes < (size_t)fb.stride_bytes * fb.height)
        return;

    uint16_t *screen = fb.address;
    minifont_draw_str(screen + y * fb.width + x, fb.width, message);
    minifont_draw_str(screen + (y + line_step) * fb.width + x, fb.width, hint);
    sleep(message_seconds);
}
#endif
