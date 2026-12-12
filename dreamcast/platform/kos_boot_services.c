#include <dc/video.h>
#include <dc/maple.h>
#include <dc/maple/vmu.h>
#include <dc/vmufs.h>
#include <dc/vmu_pkg.h>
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

#ifdef DOTR_VMU_LZ4
#include <lz4.h>
#endif

#ifdef __sh__
#include <kos/init.h>
#include <kos/irq.h>
/* Load and execute the game's overlays in directly mapped P1 RAM. */
KOS_INIT_FLAGS(INIT_DEFAULT & ~INIT_MMU);
#endif

/* Taku uses one outstanding memory-card command on its game thread. Map
 * controller port 0/1, slot 0 to A1/B1, never to "first VMU found". */
static struct {
    int active, cmd, result;
    int *type, *free_kib, *formatted;
    vmufs_request_t *req;
    vmufs_volume_info_t volume;
} mc;
static int mc_open;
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

#ifdef DOTR_VMU_LZ4
enum { VMS_LZ4_HEADER = 8 };
static const char vms_lz4_magic[]="DRL1";

/* DRL1: four magic bytes, the little-endian inner DRS length, then
 * one LZ4 Block. Only store it if the new VMS needs fewer blocks. */
static uint8_t *compress_vms_payload(const uint8_t *payload,size_t *length) {
    size_t limit=(vms_blocks(*length)-1)*VMUFS_BLOCK_SIZE;
    if(limit<=sizeof(vmu_hdr_t)+VMS_LZ4_HEADER) return NULL;
    size_t capacity=limit-sizeof(vmu_hdr_t)-VMS_LZ4_HEADER;
    uint8_t *packed=malloc(VMS_LZ4_HEADER+capacity);
    if(!packed) return NULL;

    size_t state_bytes=(size_t)LZ4_sizeofState();
    void *state=aligned_alloc(8,(state_bytes+7)&~(size_t)7);
    if(!state) {
        free(packed);
        return NULL;
    }
    int bytes=LZ4_compress_fast_extState(state,(const char *)payload,
                    (char *)packed+VMS_LZ4_HEADER,(int)*length,(int)capacity,1);
    free(state);
    if(bytes<=0) {
        free(packed);
        return NULL;
    }
    memcpy(packed,vms_lz4_magic,4);
    for(unsigned i=0;i<4;i++) packed[4+i]=(uint8_t)(*length>>(8*i));
    *length=VMS_LZ4_HEADER+(size_t)bytes;
    return packed;
}
#endif

static uint8_t *prepare_vms_payload(const uint8_t *record,size_t *length) {
    if(!*length) return NULL;
    uint8_t *payload=malloc(*length);
    if(!payload) return NULL;
    if(dotr_save_encode(record,payload,*length)!=*length) {
        free(payload);
        return NULL;
    }
#ifdef DOTR_VMU_LZ4
    uint8_t *packed=compress_vms_payload(payload,length);
    if(packed) {
        free(payload);
        return packed;
    }
#endif
    return payload;
}

unsigned dotr_vms_blocks(const uint8_t *record) {
    size_t length=dotr_save_encode(record,NULL,0);
    if(!length) return 0;
#ifdef DOTR_VMU_LZ4
    if(vms_blocks(length)>1) {
        uint8_t *payload=prepare_vms_payload(record,&length);
        if(!payload) return 0;
        free(payload);
    }
#endif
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
#ifdef DOTR_VMU_LZ4
    uint8_t *unpacked=NULL;
    if(length>=4 && !memcmp(payload,vms_lz4_magic,4)) {
        if(length<=VMS_LZ4_HEADER || length>DOTR_SAVE_MAX) return 0;
        uint32_t decoded_length=0;
        for(unsigned i=0;i<4;i++) decoded_length|=(uint32_t)payload[4+i]<<(8*i);
        if(decoded_length<5 || decoded_length>DOTR_SAVE_MAX) return 0;
        unpacked=malloc(decoded_length);
        if(!unpacked) return 0;
        int n=LZ4_decompress_safe((const char *)payload+VMS_LZ4_HEADER,
                    (char *)unpacked,(int)(length-VMS_LZ4_HEADER),(int)decoded_length);
        if(n!=(int)decoded_length) {
            free(unpacked);
            return 0;
        }
        payload=unpacked;
        length=decoded_length;
    }
#endif
    int ok=expected ? dotr_save_matches(payload,length,expected)
                    : dotr_save_decode(payload,length,scratch);
#ifdef DOTR_VMU_LZ4
    free(unpacked);
#endif
    return ok;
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
    return read_named_record(d,save_name,scratch,expected);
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
static uint8_t *build_save_package(const uint8_t *record,int *bytes) {
    size_t len=dotr_save_encode(record,NULL,0);
    uint8_t *payload=prepare_vms_payload(record,&len);
    if(!payload) return NULL;
    vmu_pkg_t pkg={0};
    strcpy(pkg.app_id,save_id);
    strcpy(pkg.desc_short,"DotRDC save");
    strcpy(pkg.desc_long,"Duelists of the Roses");
    pkg.data=payload; pkg.data_len=(int)len;
    uint8_t *file=NULL;
    int built=vmu_pkg_build(&pkg,&file,bytes)==0;
    free(payload);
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
    uint8_t *file=build_save_package(record,&bytes);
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
    for(unsigned port=0;port<MAPLE_PORT_COUNT;port++) {
        for(unsigned unit=1;unit<MAPLE_UNIT_COUNT;unit++) {
            uint32_t generation;
            if(picker_device(port,unit,&generation)) {
                unsigned i=picker.view.card_count++;
                picker.card_generations[i]=generation;
                picker.view.cards[i]=(struct dotr_vmu_picker_card){
                    .key=i+1,.port=port,.unit=unit,.status=DOTR_VMU_CARD_CHECKING
                };
            }
        }
    }
    picker_publish();
}

static void picker_save_cards(void) {
    picker_cards(DOTR_VMU_PICKER_SAVE);
    picker.stage=picker.view.card_count ? DOTR_VMU_SAVE_PICK_CARD : DOTR_VMU_SAVE_NO_VMU;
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

static void picker_choose_card(unsigned index) {
    if(picker_select_card(index)) picker.stage=DOTR_VMU_SAVE_PICK_FILE;
    else picker_save_cards();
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
    picker.package=build_save_package(record,&picker.bytes);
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
        if(!mc_open || save_req || mc.active || picker.load_stage!=DOTR_VMU_LOAD_CLOSED) {
            picker.stage=DOTR_VMU_SAVE_FAILED;
            break;
        }
        picker_watch();
        picker_save_cards();
        break;
    case DOTR_VMU_SAVE_NO_VMU:
        if(action==DOTR_VMU_SAVE_ACKNOWLEDGE) {
            picker.stage=DOTR_VMU_SAVE_CLOSED;
            break;
        }
        /* A newly attached VMU can appear while the notice is visible. */
        __attribute__((fallthrough));
    case DOTR_VMU_SAVE_PICK_CARD:
        if(action==DOTR_VMU_SAVE_BACK) picker.stage=DOTR_VMU_SAVE_CLOSED;
        else if(picker.bus_generation!=picker_bus_generation) picker_save_cards();
        else if(action==DOTR_VMU_SAVE_SELECT_CARD && current &&
                input->key<=picker.view.card_count)
            picker_choose_card(input->key-1);
        break;
    case DOTR_VMU_SAVE_PICK_FILE:
        if(action==DOTR_VMU_SAVE_BACK || !picker_target()) picker_save_cards();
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
        if(action==DOTR_VMU_SAVE_BACK) picker_choose_card(picker.view.selected_card);
        else picker_check(record,old,capture,verify);
        break;
    case DOTR_VMU_SAVE_OVERWRITE:
        if(action==DOTR_VMU_SAVE_BACK) {
            picker_discard();
            picker_choose_card(picker.view.selected_card);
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
            picker_choose_card(picker.view.selected_card);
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
    return picker_load_file_is_current(d,name) &&
           read_named_record(d,name,record,NULL) && verify(record) &&
           picker_load_file_is_current(d,name) && restore(record);
}

void dotr_vmu_load_step(const struct dotr_vmu_load_input *input,
                        struct dotr_vmu_load_output *output,uint8_t *record,
                        int (*verify)(uint8_t *),int (*restore)(const uint8_t *)) {
    enum dotr_vmu_load_action action=input ? input->action : DOTR_VMU_LOAD_POLL;
    int current=input && input->key && input->revision==picker.view.revision;
    switch(picker.load_stage) {
    case DOTR_VMU_LOAD_CLOSED:
        if(action!=DOTR_VMU_LOAD_BEGIN) break;
        if(!mc_open || save_req || mc.active || picker.stage!=DOTR_VMU_SAVE_CLOSED) {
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

int func_00194380(int port,int slot,int *type,int *space,int *formatted) {
    if(mc.active) return -200;
    if(!mc_open) return -100;
    if((unsigned)port>1 || slot!=0) return -210;
    mc.result=0;
    maple_device_t *dev=maple_enum_dev(port,slot+1);
    if(dev && (dev->info.functions&MAPLE_FUNC_MEMCARD)) {
        mc.req=vmufs_get_volume_info_async(dev,&mc.volume,NULL,NULL);
        if(!mc.req) {
            /* The game consumes card errors through mcSync. */
            mc.result=-5;
        }
    }
    mc.active=1; mc.cmd=1;
    mc.type=type; mc.free_kib=space; mc.formatted=formatted;
    return 0;
}

static int finish_info(int poll,int publish,int *cmd,int *result) {
    if(!mc.active) return -1;
    int type=0,kib=0,formatted=0;
    if(cmd) *cmd=mc.cmd;
    if(mc.req) {
        vmufs_request_status_t s;
        int r=poll?vmufs_request_get_status(mc.req,&s):vmufs_request_wait(mc.req,0,&s);
        if(r<0 || s.state==VMUFS_REQUEST_QUEUED || s.state==VMUFS_REQUEST_RUNNING)
            return 0;
        if(vmufs_request_destroy(mc.req)<0) return 0;
        mc.req=NULL;
        if(s.state!=VMUFS_REQUEST_COMPLETE || s.result!=0) mc.result=-5;
        else if(mc.volume.state==VMUFS_VOLUME_UNFORMATTED) {
            /* Use the game's unusable-card notice. DotRDC cannot format a VMU. */
            type=1;
        } else if(mc.volume.state==VMUFS_VOLUME_READY || mc.volume.state==VMUFS_VOLUME_DEGRADED) {
            type=2; formatted=1; kib=(int)(mc.volume.validation.free_blocks/2);
        } else mc.result=-5; /* Do not offer to format a corrupt/unknown volume. */
    }
    if(publish) {
        if(mc.type) *mc.type=type;
        if(mc.free_kib) *mc.free_kib=kib;
        if(mc.formatted) *mc.formatted=formatted;
        if(result) *result=mc.result;
    }
    mc.active=0; mc.type=mc.free_kib=mc.formatted=NULL;
    return 1;
}
int func_00194248(int mode,int *cmd,int *result) {
    return finish_info(mode!=0,1,cmd,result);
}
int dotr_card_service_end(void) {
    if(save_req && dotr_vms_finish(1)==0) return 0;
    if(mc.active && finish_info(0,0,NULL,NULL)!=1) return 0;
    picker_discard();
    picker.submitted=0;
    picker.stage=DOTR_VMU_SAVE_CLOSED;
    picker.load_stage=DOTR_VMU_LOAD_CLOSED;
    mc_open=0;
    return 1;
}
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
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
