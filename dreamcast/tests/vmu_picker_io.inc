/* In-memory Maple/VMUFS endpoints. The picker, codec and package CRC are real. */
static maple_device_t device;
static vmu_dir_t directory[3];
static uint8_t disk[3][DOTR_SAVE_MAX+sizeof(vmu_hdr_t)];
static unsigned lengths[3],writes,loads,reserved;
static const char *names[]={"DOTR-SAVE","DOTR-SAVE-02","DOTR-SAVE-03"};
static int request;
static unsigned lookup(const char *name) {
    for(unsigned i=0;i<3;i++) if(!strcmp(name,names[i])) return i;
    check(0);
    return 0;
}
static unsigned port_a, other_probes;
maple_device_t *maple_enum_dev(int p,int u) {
    if(p) ++other_probes;
    return (!p && (port_a & (1u<<u))) || (p==1 && u==1) ? &device : NULL;
}
void maple_attach_callback(uint32_t f,maple_user_callback_t cb,void *arg) {}
void maple_detach_callback(uint32_t f,maple_user_callback_t cb,void *arg) {}
int vmu_memcard_get_bank_info(maple_device_t *dev,vmu_memcard_bank_info_t *out) {
    out->current_bank=0;
    return MAPLE_EOK;
}
int vmufs_get_volume_info(maple_device_t *dev,vmufs_volume_info_t *out) {
    unsigned used=reserved;
    for(unsigned i=0;i<3;i++) used+=directory[i].filesize;
    check(used<=200);
    out->state=VMUFS_VOLUME_READY;
    out->validation.free_blocks=200-used;
    out->validation.free_dir_entries=10;
    return 0;
}
int vmufs_readdir(maple_device_t *dev,vmu_dir_t **out,int *count) {
    *out=malloc(sizeof(directory));
    *count=0;
    for(unsigned i=0;i<3;i++) if(lengths[i]) (*out)[(*count)++]=directory[i];
    return 0;
}
int vmufs_get_file_info(maple_device_t *dev,const char *name,vmu_dir_t *out) {
    unsigned i=lookup(name);
    if(!lengths[i]) { errno=ENOENT; return -1; }
    *out=directory[i];
    return 0;
}
int vmufs_read(maple_device_t *dev,const char *name,void **out,int *bytes) {
    unsigned i=lookup(name);
    *bytes=lengths[i];
    *out=malloc(*bytes);
    memcpy(*out,disk[i],*bytes);
    return 0;
}
vmufs_request_t *vmufs_write_async(maple_device_t *dev,const char *name,
        const void *data,size_t n,int flags,vmufs_request_callback_t cb,void *ctx) {
    unsigned i=lookup(name);
    check(!request && n<=sizeof(disk[i]) && flags==(lengths[i]?VMUFS_OVERWRITE:0));
    request=1;
    ++writes;
    memcpy(disk[i],data,n);
    lengths[i]=n;
    directory[i].filetype=VMUFS_FILETYPE_DATA;
    directory[i].filesize=(n+511)/512;
    memcpy(directory[i].filename,name,strlen(name));
    return (void *)&request;
}
int vmufs_request_get_status(const vmufs_request_t *req,vmufs_request_status_t *out) {
    *out=(vmufs_request_status_t){.state=VMUFS_REQUEST_COMPLETE};
    return 0;
}
int vmufs_request_wait(vmufs_request_t *req,uint32_t timeout,vmufs_request_status_t *out) {
    return vmufs_request_get_status(req,out);
}
int vmufs_request_destroy(vmufs_request_t *req) { check(request); request=0; return 0; }
static int snapshot(uint8_t *r) { memcpy(r,source,sizeof(source)); return 1; }
static int valid_record(uint8_t *r) { return 1; }
static int restore_record(const uint8_t *r) { ++loads; return !memcmp(r,source,sizeof(source)); }
static void save_step(unsigned action,unsigned key,unsigned stage) {
    struct dotr_vmu_save_input in={action,picker.view.revision,key};
    struct dotr_vmu_save_output out;
    dotr_vmu_save_step(&in,&out,capture,spare,snapshot,valid_record);
    check(out.stage==stage);
}
static void load_step(unsigned action,unsigned key,unsigned stage) {
    struct dotr_vmu_load_input in={action,picker.view.revision,key};
    struct dotr_vmu_load_output out;
    dotr_vmu_load_step(&in,&out,capture,valid_record,restore_record);
    check(out.stage==stage);
}
static void choose(unsigned key,unsigned stage) {
    save_step(DOTR_VMU_SAVE_BEGIN,0,DOTR_VMU_SAVE_PICK_FILE);
    save_step(DOTR_VMU_SAVE_POLL,0,DOTR_VMU_SAVE_PICK_FILE);
    save_step(DOTR_VMU_SAVE_SELECT_FILE,key,DOTR_VMU_SAVE_CHECKING);
    save_step(DOTR_VMU_SAVE_POLL,0,stage);
}
static void picker_io(void) {
    mc_open=1;
    device.info.functions=MAPLE_FUNC_MEMCARD;
    /* B1 is always attached. Campaign Save never offers it or redirects
     * an open file list after the selected device disappears. */
    save_step(DOTR_VMU_SAVE_BEGIN,0,DOTR_VMU_SAVE_NO_VMU);
    port_a=1u<<2;
    device.unit=2;
    picker_attachment_changed(&device,NULL);
    save_step(DOTR_VMU_SAVE_POLL,0,DOTR_VMU_SAVE_PICK_FILE);
    check(!picker.port && picker.unit==2 && picker.view.card_count==1);
    save_step(DOTR_VMU_SAVE_BACK,0,DOTR_VMU_SAVE_CLOSED);
    port_a|=1u<<1;
    save_step(DOTR_VMU_SAVE_BEGIN,0,DOTR_VMU_SAVE_PICK_FILE);
    check(!picker.port && picker.unit==1 && picker.view.card_count==1);
    save_step(DOTR_VMU_SAVE_POLL,0,DOTR_VMU_SAVE_PICK_FILE);
    port_a=1u<<2;
    device.unit=1;
    picker_attachment_changed(&device,NULL);
    save_step(DOTR_VMU_SAVE_SELECT_FILE,1,DOTR_VMU_SAVE_FAILED);
    save_step(DOTR_VMU_SAVE_ACKNOWLEDGE,0,DOTR_VMU_SAVE_CLOSED);
    check(!other_probes && !writes);
    port_a=1u<<1;
    for(unsigned key=1;key<=3;key++) {
        source[0]=key;
        choose(key,DOTR_VMU_SAVE_SAVING);
        check(writes==key-1);
        save_step(DOTR_VMU_SAVE_PRESENTED,0,DOTR_VMU_SAVE_SAVING);
        check(writes==key && lengths[key-1]);
        save_step(DOTR_VMU_SAVE_POLL,0,DOTR_VMU_SAVE_COMPLETE);
        save_step(DOTR_VMU_SAVE_ACKNOWLEDGE,0,DOTR_VMU_SAVE_CLOSED);
        check(!live);
    }
    source[0]=4;
    reserved=200-directory[0].filesize-directory[1].filesize-directory[2].filesize;
    choose(2,DOTR_VMU_SAVE_NO_SPACE);
    save_step(DOTR_VMU_SAVE_ACKNOWLEDGE,0,DOTR_VMU_SAVE_CLOSED);
    reserved=0;
    /* A smaller replacement would fit. Decline it, then read all originals. */
    memcpy(restored,source,sizeof(source));
    memset(source,0,sizeof(source));
    choose(2,DOTR_VMU_SAVE_OVERWRITE);
    save_step(DOTR_VMU_SAVE_BACK,0,DOTR_VMU_SAVE_PICK_FILE);
    save_step(DOTR_VMU_SAVE_BACK,0,DOTR_VMU_SAVE_CLOSED);
    check(!live && writes==3);
    memcpy(source,restored,sizeof(source));
    for(unsigned key=1;key<=3;key++) {
        source[0]=key;
        load_step(DOTR_VMU_LOAD_BEGIN,0,DOTR_VMU_LOAD_PICK_CARD);
        check(picker.view.card_count==2 && picker.view.cards[1].port==1);
        load_step(DOTR_VMU_LOAD_SELECT_CARD,1,DOTR_VMU_LOAD_PICK_FILE);
        load_step(DOTR_VMU_LOAD_POLL,0,DOTR_VMU_LOAD_PICK_FILE);
        load_step(DOTR_VMU_LOAD_SELECT_FILE,key,DOTR_VMU_LOAD_CHECKING);
        load_step(DOTR_VMU_LOAD_POLL,0,DOTR_VMU_LOAD_LOADING);
        check(loads==key-1);
        load_step(DOTR_VMU_LOAD_PRESENTED,0,DOTR_VMU_LOAD_COMPLETE);
        load_step(DOTR_VMU_LOAD_ACKNOWLEDGE,0,DOTR_VMU_LOAD_CLOSED);
        check(loads==key && !live);
    }
    /* Accept a small replacement and make sure Continue sees the new bytes. */
    memset(source,0,sizeof(source));
    choose(2,DOTR_VMU_SAVE_OVERWRITE);
    save_step(DOTR_VMU_SAVE_OVERWRITE_YES,0,DOTR_VMU_SAVE_SAVING);
    check(writes==3);
    save_step(DOTR_VMU_SAVE_PRESENTED,0,DOTR_VMU_SAVE_SAVING);
    save_step(DOTR_VMU_SAVE_POLL,0,DOTR_VMU_SAVE_COMPLETE);
    save_step(DOTR_VMU_SAVE_ACKNOWLEDGE,0,DOTR_VMU_SAVE_CLOSED);
    check(writes==4 && !live);
    load_step(DOTR_VMU_LOAD_BEGIN,0,DOTR_VMU_LOAD_PICK_CARD);
    load_step(DOTR_VMU_LOAD_SELECT_CARD,1,DOTR_VMU_LOAD_PICK_FILE);
    load_step(DOTR_VMU_LOAD_POLL,0,DOTR_VMU_LOAD_PICK_FILE);
    load_step(DOTR_VMU_LOAD_SELECT_FILE,2,DOTR_VMU_LOAD_CHECKING);
    load_step(DOTR_VMU_LOAD_POLL,0,DOTR_VMU_LOAD_LOADING);
    load_step(DOTR_VMU_LOAD_PRESENTED,0,DOTR_VMU_LOAD_COMPLETE);
    load_step(DOTR_VMU_LOAD_ACKNOWLEDGE,0,DOTR_VMU_LOAD_CLOSED);
    check(loads==4 && !live);
}
