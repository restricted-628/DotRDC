#include "common.h"
#include "dreamcast/file_disc.h"

static volatile unsigned cases, failures;
#define CHECK(x) do { if (!(x)) ++failures; } while (0)
static void *track;
static int accept, bound, freed, refuse_label;
static s32 last_free;
static char name[]="DATA/TEST.RH2";
static _Alignas(16) u32 image[24]={0x324852,0,96,0,96};
s8 D_002BD0C1[128]={['T']=1};
char D_002D074B[1], D_002D0760[1];
u16 D_002CE9FC[1];
void *dotr_file_queue_texture(const char *path,int category,void *address,int size,
                              int offset,int length,dotr_file_owned_complete_t cb,void *user) {
    CHECK(category==4 && path==name && cb==lSzText_LoadFileCB);
    (void)address;(void)size;(void)offset;(void)length;
    if (accept) track=user;
    return accept ? user : NULL;
}
u8 *SzFile_GetEnv(s32 key) { (void)key; ++failures; return NULL; }
s32 func_0019B648(char *s,const char *fmt,...) {(void)s;(void)fmt;++failures;return -1;}
char *SzMem_StrDup(char *s) { CHECK(s==name); return refuse_label ? NULL : name; }
void SzMem_Free(s32 p) { ++freed; last_free=p; }
void RhText_BindAddress(s32 address) { CHECK(address==(s32)image); ++bound; }
__attribute__((noinline)) int dotr_textures_result(void) { return failures != 0; }
int main(void) {
    u32 request[8]={0};
    SzText_Init();
    CHECK(!SzText_GetItem(4,15) && !SzText_LoadRequest(4,15));
    CHECK(SzText_InitClutManage(100,1)==32 && SzText_GetClutGsAddr(31)==100);
    CHECK(SzText_GetClutGsAddr(2)==-1 && SzText_GetClutGsAddr(1)==131);
    ++cases;
    /* Neither mapped address is dereferenced. Use both real SH-4 RAM aliases. */
    CHECK(SzText_AddFile(4,15,NULL,(s32)0x8c120040u));
    CHECK(SzText_GetReadyItem(4,15)==SzText_GetItem(4,15));
    CHECK((u32)SzText_LoadRequest(4,15)==0x8c120040u && SzText_SleepRequest(4,15,1));
    CHECK(SzText_FreeRequest(4,15) && !SzText_FreeRequest(4,15));
    CHECK(SzText_AddFile(4,15,NULL,(s32)0xac120040u));
    CHECK((u32)SzText_LoadRequest(4,15)==0xac120040u && SzText_Free(4,15) && !freed);
    ++cases;
    accept=0;
    CHECK(!SzText_LoadFileEx(4,15,name,0,16,0,16) && !SzText_GetItem(4,15));
    CHECK(freed==1 && last_free==(s32)name); freed=0;
    ++cases;
    accept=1;
    refuse_label=1;
    CHECK(!SzText_LoadFileEx(4,15,name,0,16,0,16) && !track && !SzText_GetItem(4,15));
    refuse_label=0;
    CHECK(!SzText_LoadFileEx(4,32768,name,0,16,0,16) && !track);
    CHECK(SzText_LoadFileEx(4,15,name,0,16,0,16) && track==SzText_GetItem(4,15));
    CHECK(!SzText_AddFile(4,15,NULL,(s32)image));
    CHECK(!SzText_GetReadyItem(4,15) && !SzText_LoadRequest(4,15) && !SzText_Free(-1,-1));
    CHECK(!SzText_LoadFileEx(4,15,name,0,16,0,16)); ++cases;
    request[7]=(u32)track; lSzText_LoadFileCB(request,0);
    CHECK(freed==1 && last_free==(s32)name && !SzText_GetItem(4,15)); ++cases;
    CHECK(SzText_LoadFileEx(4,15,name,0,16,0,16));
    request[2]=request[4]=sizeof(image);
    request[5]=(u32)image; request[7]=(u32)track; lSzText_LoadFileCB(request,1);
    CHECK(bound==1 && SzText_GetReadyItem(4,15)==track && SzText_LoadRequest(4,15)==(s32)image);
    CHECK(SzText_Free(4,15) && freed==3 && last_free==(s32)image); ++cases;
    CHECK(SzText_LoadFileEx(4,15,name,(s32)image,16,0,16));
    request[7]=(u32)track; lSzText_LoadFileCB(request,1);
    CHECK(bound==2 && SzText_Free(4,-1) && freed==4 && last_free==(s32)name); ++cases;
    for(int i=0;i<1024;++i) CHECK(SzText_AddFile(3,i,NULL,(s32)(0x8c000004u+i*4u)));
    CHECK(!SzText_AddFile(3,1024,NULL,4) && (u32)SzText_LoadRequest(3,1023)==0x8c001000u);
    CHECK(SzText_Free(-1,-1) && !SzText_GetItem(3,1023) && freed==4); ++cases;
    return dotr_textures_result();
}
