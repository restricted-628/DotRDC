/* Production asset queue, SDFS adapter and scheduler. Only storage, the
 * card-number mapping and the game heap endpoints are controlled. */
#include "system/szfile.c"
#include "sound/sdfs_dc.inc"
volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) ++failures; } while(0)
const struct dotr_disc_file dotr_disc_files[97]={
    {"DATA/MODEL.MRG",17777,3},
    {"SOUND/BGM/PCMLIST.BIN",55111,2},
    {"SOUND/MONSTER/SEGRP.MRG",84848,3*(SOUND_GROUP_STRIDE/2048)},
    {"M008/BODY.RH2",94100,1}
};
static _Alignas(32) unsigned char buf[4097];
static char loose[96];
static const char *want;
static unsigned expected_off,expected_bytes,logical_bytes,opens,reads,freed,closes,done,polls;
static unsigned char *expected_dst;
static int read_fail,allow_alloc,texture_ok,texture_done;
s32 gSzView_pCamera;
u16 gSzView_wFrame;
static int camera_frees;
static void expect(const char *name,unsigned size,unsigned off,unsigned bytes,void *dst){
    want=name;logical_bytes=size;expected_off=off;expected_bytes=bytes;expected_dst=dst;
}
unsigned char *dotr_disc_env(const char *key){CHECK(!__builtin_strcmp(key,"SDDIR"));return (u8 *)".";}
s32 SzDuel_Xax2New(s32 n){CHECK(n==7 || n==999);return n==7 ? 2 : -1;}
char *SzMem_StrDup(char *s){CHECK(__builtin_strlen(s)<sizeof loose);return __builtin_strcpy(loose,s);}
s32 SzMem_Alloc(s32 n){(void)n;++failures;return 0;}
void *memalign(unsigned a,unsigned n){
    CHECK(allow_alloc && a==32 && n==((expected_bytes+15)&~15u));
    return allow_alloc ? buf : NULL;
}
void SzMem_Free(s32 p){
    if(p==(s32)buf) { ++camera_frees; return; }
    CHECK(p==(s32)loose);++freed;
}
s8 *RhMem_FillMemory(s8 *p,s8 v,s32 n){return __builtin_memset(p,v,n);}
unsigned dotr_disc_time_us(void){return 0;}
void thd_pass(void){}
int dotr_disc_open(const char *n){CHECK(!__builtin_strcmp(n,want));++opens;return 7;}
int dotr_disc_size(int fd){CHECK(fd==7);return logical_bytes;}
void dotr_disc_close(int fd){CHECK(fd==7);++closes;}
void *dotr_disc_submit(int fd,unsigned off,void *dst,unsigned n){
    CHECK(fd==7 && dst==expected_dst && off==expected_off && n==expected_bytes);
    ++reads;polls=0;return buf;
}
int dotr_disc_retire(void *r,unsigned bytes){
    CHECK(r==buf && bytes==expected_bytes);
    if (!polls++) return 0;
    if(read_fail) return -1;
    for(unsigned i=0;i<bytes;i++)expected_dst[i]=(unsigned char)(expected_off+i);
    return 1;
}
static void model_done(void *req,int ok){
    Record_001FEDA0 *r=req;
    if(r->arg9==75) CHECK(r->limit==expected_bytes && (r->size==expected_bytes));
    CHECK(ok && r->mode==(int)buf && (r->arg9==74 || r->arg9==75));++done;
}
static void tex_complete(void *req,int ok){
    Record_001FEDA0 *r=req;
    CHECK(ok==texture_ok && r->arg9==(int)&texture_ok && r->type==0x1004);
    if(ok) CHECK(r->mode==(int)expected_dst && r->limit==expected_bytes);
    ++texture_done;
}
static void textures(void){
    unsigned initial=reads;
    read_fail=0; texture_ok=1;
    expect(dotr_disc_files[0].path,6144,2048,2048,buf);
    CHECK(dotr_file_queue_texture("data/model.mrg",4,NULL,2048,2048,2048,tex_complete,&texture_ok));
    allow_alloc=1;
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(texture_done==1 && reads==initial+1 && opens==closes);
    /* Same basename in a different directory must not select the mapped file.
     * The callback sees actual bytes, not sector or allocation padding. */
    expect("ALT/MODEL.MRG",97,0,97,buf);
    buf[97]=0xa5;
    CHECK(dotr_file_queue_texture("alt/model.mrg",4,NULL,-1,0,-1,tex_complete,&texture_ok));
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(texture_done==2 && reads==initial+2 && buf[97]==0xa5);
    allow_alloc=0; texture_ok=0;
    CHECK(dotr_file_queue_texture("alt/model.mrg",4,buf,2,96,2,tex_complete,&texture_ok));
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(texture_done==3 && reads==initial+2 && opens==closes);
    CHECK(!dotr_file_queue_texture("DATA/MODEL.MRG",10,buf,16,0,16,tex_complete,&texture_ok));
    CHECK(!dotr_file_queue_texture("DATA/MODEL.MRG",4,buf,-1,0,-1,tex_complete,&texture_ok));
}
__attribute__((noinline)) void asset_result(void){__asm__ volatile("");}
int main(void){
    SzFile_Init();
    Record_001FEDA0 member={0};
    /* Input callers may still spell the same relative file in ISO form;
     * the generated map and the path sent to KOS are native. */
    CHECK(matches_disc_path(".\\data\\model.mrg;1",dotr_disc_files[0].path));
    CHECK(!matches_disc_path("alt/model.mrg",dotr_disc_files[0].path));
    CHECK(init_named_asset(&member,"./M007.GRP",0x1400,2,0,-1,2048,-1,0,0,0,ARCHIVE_ALIAS));
    CHECK(member.id==3 && member.size==SOUND_GROUP_STRIDE &&
          member.offset==2*SOUND_GROUP_STRIDE+2048 && member.limit==SOUND_GROUP_STRIDE-2048);
    CHECK(!dotr_file_queue_sound("./PCMLIST.BIN",buf,0x3ffff000,1,model_done));
    expect(dotr_disc_files[0].path,6144,2048,2048,buf);
    CHECK(dotr_file_queue_model("./model.mrg",3,buf,2048,2048,2048,model_done,74));
    SzFile_DoRequestS();CHECK(reads==1 && !done);SzFile_DoRequestS();CHECK(!done);
    SzFile_DoRequestS();CHECK(done==1 && !freed && closes==1);
    CHECK(!dotr_file_queue_model("./model.mrg",3,buf,2048,1,2048,model_done,74));
    expect(dotr_disc_files[1].path,4096,9,2050,buf+1);
    __builtin_memset(buf,0xa5,sizeof(buf));
    CHECK(SDFS_ReadToEE((s32)"BGM/pcmlist.bin",(s32)(buf+1),9,2050)==1);
    CHECK(SDFS_IsUsingNow() && !SDFS_ReadToEEBlock((s32)"other",(s32)buf,0,1));
    while(SDFS_IsUsingNow()) SzFile_DoRequestS();
    CHECK(reads==2 && buf[0]==0xa5 && buf[1]==9 && buf[2050]==(u8)(9+2049) && buf[2051]==0xa5);
    CHECK(!SDFS_ReadToEEBlock((s32)"BGM/pcmlist.bin",(s32)buf,4095,2) && reads==2);
    expect(dotr_disc_files[2].path,3*SOUND_GROUP_STRIDE,2*SOUND_GROUP_STRIDE+5,3,buf);
    CHECK(SDFS_ReadToEEBlock((s32)"amb\\m007.gRp;1",(s32)buf,5,3) && reads==3 && buf[2]==7);
    CHECK(!SDFS_ReadToEEBlock((s32)"M007.GRP",(s32)buf,SOUND_GROUP_STRIDE-1,2));
    CHECK(!SDFS_ReadToEEBlock((s32)"M999.GRP",(s32)buf,0,2));
    CHECK(opens==4 && !freed);
    expect("./PCMLIST.BI",79,77,2,buf+1); /* prefix must not alias the table */
    CHECK(SDFS_ReadToEEBlock((s32)"pcmlist.bi",(s32)(buf+1),77,2) && freed==1);
    CHECK(!SDFS_ReadToEEBlock((s32)"pcmlist.bi",(s32)buf,78,2) && freed==2 && reads==4);
    read_fail=1;expect(dotr_disc_files[1].path,4096,0,2048,buf);
    CHECK(!SDFS_ReadToEEBlock((s32)"pcmlist.bin",(s32)buf,0,2048) && reads==5);
    CHECK(!SDFS_IsUsingNow() && opens==closes && !SzFile_InqRequest(-1));
    CHECK(!dotr_file_movie_enter() && !SDFS_ReadToEEBlock((s32)"pcmlist.bin",(s32)buf,0,2048));
    dotr_file_movie_leave();
    textures();
    allow_alloc=1;
    for(int i=0;i<2;++i){
        expect(i ? dotr_disc_files[3].path : "M007/BODY.RH2",97,0,97,buf);
        buf[97]=0xa5;
        CHECK(dotr_file_queue_model(i ? "m008/body.rh2" : "m007/body.rh2",3,NULL,-1,0,-1,model_done,75));
        while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
        CHECK(done==2+i && buf[97]==0xa5 && opens==closes);
    }
    unsigned before=opens;
    CHECK(!SzView_InitCamera(-1) && !SzView_InitCamera(10000) && opens==before);
    CHECK(!dotr_file_movie_enter() && !SzView_InitCamera(7) && opens==before);
    dotr_file_movie_leave();
    expect("CAM0007/CAM0007.CAM",97,0,97,buf);
    CHECK(SzView_InitCamera(7) && !gSzView_pCamera && opens==before);
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(gSzView_pCamera==(s32)buf && gSzView_wFrame==0x0d0c);
    CHECK(!camera_frees && !SzFile_InqRequest(-1));
    expect("CAM9999/CAM9999.CAM",13,0,13,buf);
    CHECK(SzView_InitCamera(9999) && !gSzView_pCamera && camera_frees==1);
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(!gSzView_pCamera && camera_frees==2);
    read_fail=1;
    expect("CAM1234/CAM1234.CAM",97,0,97,buf);
    CHECK(SzView_InitCamera(1234));
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(!gSzView_pCamera && camera_frees==3);
    CHECK(opens==before+3 && opens==closes && !SzFile_InqRequest(-1));
    expect("CAM0007/CAM0007.CAM",97,0,97,buf);
    CHECK(SzView_InitCamera(7));
    SzView_TermCamera();
    while(SzFile_InqRequest(-1)) SzFile_DoRequestS();
    CHECK(!gSzView_pCamera && camera_frees==4 && opens==closes);
    Record_001FEDA0 *cam=dotr_file_queue_camera("./MODEL.MRG",2048,2048,model_done,74);
    CHECK(cam && cam->id==1 && cam->type==0x400 && cam->count==1 && !cam->mode &&
          cam->offset==2048 && cam->limit==2048 && cam->arg9==74);
    asset_result();return !!failures;
}
