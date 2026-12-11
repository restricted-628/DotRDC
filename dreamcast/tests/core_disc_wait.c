/* Real game queue and blocking callers; transport completion is controlled. */
#include "system/szfile.c"

static unsigned char data[2048] __attribute__((aligned(32)));
static int yields, polls, reads, closes, calls, fail;
volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) ++failures; } while(0)
const struct dotr_disc_file dotr_disc_files[97]={{"ONE.BIN",17,1}};
char D_002D0638[]="CDVD",D_002D063D[]="/SEGRP.MRG";
#define SECTOR ((s32)0x80000011)
unsigned char *dotr_disc_env(const char *key){ (void)key; return NULL; }
int dotr_disc_open(const char *n){CHECK(!__builtin_strcmp(n,"ONE.BIN"));return 3;}
int dotr_disc_size(int fd){CHECK(fd==3);return 2048;}
void dotr_disc_close(int fd){CHECK(fd==3);++closes;}
void *dotr_disc_submit(int fd,unsigned off,void *dst,unsigned bytes){
    CHECK(fd==3 && !off && dst==data && bytes==sizeof(data));++reads;polls=0;return data;
}
int dotr_disc_retire(void *r,unsigned bytes){
    CHECK(r==data && bytes==sizeof(data));return ++polls<2 ? 0 : fail ? -1 : 1;
}
void thd_pass(void){++yields;}
s8 *RhMem_FillMemory(s8 *p,s8 val,s32 n){return __builtin_memset(p,val,n);}
void *memalign(unsigned a,unsigned n){(void)a;(void)n;++failures;return NULL;}
s32 SzMem_Alloc(s32 n){(void)n;++failures;return 0;}
void SzMem_Free(s32 p){(void)p;++failures;}
char *SzMem_StrDup(char *s){(void)s;++failures;return NULL;}
char *func_0019C478(const char *s,s32 c){return __builtin_strrchr(s,c);}
s32 func_0019BEF0(const char *s){return __builtin_strlen(s);}
s32 SzDuel_Xax2New(s32 n){(void)n;++failures;return 0;}
static void other_done(void *r,s32 ok){
    (void)r; CHECK(ok==1); ++calls;
    CHECK(!SzFile_Read(SECTOR,(s32)data,2048)); /* may not wait in a callback */
}
__attribute__((noinline)) void wait_result(void){__asm__ volatile("");}
int main(void){
    CHECK(!SzFile_Read(SECTOR,(s32)data,2048));
    SzFile_Init();
    CHECK(!dotr_file_movie_enter());
    CHECK(!SzFile_Read(SECTOR,(s32)data,2048) && !SzFile_InqRequest(-1));
    dotr_file_movie_leave();
    CHECK(SzFile_ReadRequestParam(0x400,0,SECTOR,(s32)data,2048,0,2048,(s32)other_done,0));
    Record_001FEDA0 *r=SzFile_ReadParam(1,SECTOR,(s32)data,2048,0,2048);
    CHECK(r && r->mode==(s32)data && !r->arg8 && !r->arg9);
    CHECK(reads==1 && closes==1 && yields==2 && !calls && SzFile_InqRequest(0x400));
    fail=1;
    CHECK(!SzFile_ReadParam(1,SECTOR,(s32)data,2048,0,2048));
    CHECK(reads==2 && closes==2 && yields==4 && !calls && SzFile_InqRequest(0x400));
    fail=0;
    CHECK(SzFile_Read(SECTOR,(s32)data,2048));
    CHECK(calls==1 && reads==4 && closes==4 && !SzFile_InqRequest(-1));
    wait_result();return !!failures;
}
unsigned dotr_disc_time_us(void){return 0;}
