#include "common.h"
#include "disc_oracle.h"
extern unsigned dotr_disc_time_us(void);
extern void thd_pass(void);
extern int printf(const char *,...);
static unsigned failed, calls, groups, sequence;
static unsigned char named[81], raw[2048];

static unsigned checksum(const u8 *p,unsigned n) {
    unsigned a=2166136261u;
    while(n--) a=(a^*p++)*16777619u;
    return a;
}
unsigned verify_cue(const u8 *record) {
    return record && *(u8 **)(record+4) &&
        checksum(*(u8 **)(record+4),2048)==CUE_CHECKSUM;
}

static void done(void *request,int ok) {
    const unsigned *r=request;
    unsigned tag=r[7]; ++calls;
    sequence=sequence*10+tag;
    failed += !!ok != (tag!=2);
    failed += !SzFile_InqGroup(0x800);
}
static void group_done(s32 id) {
    ++groups; failed+=id!=0x800 || calls!=3;
}

unsigned verify_disc_queue(void) {
    int a,b,c;
    named[0]=named[80]=0x5a;
    failed+=!SzFile_EntryGroup(0x800,(s32)group_done);
    a=SzFile_ReadRequestParam(0x800,1,(s32)"./queue.bin",(s32)(named+1),79,0,79,(s32)done,1);
    b=SzFile_ReadRequestParam(0x800,3,(s32)"./absent.bin",0,16,0,16,(s32)done,2);
    c=SzFile_ReadRequestParam(0x800,2,(s32)(0x80000000u|ORIGINAL_SECTOR),(s32)raw,2048,0,2048,(s32)done,3);
    failed+=!a||!b||!c||calls||RhFile_Term();
    SzFile_Init(); /* a live queue must not be discarded */
    unsigned start=dotr_disc_time_us();
    while(SzFile_InqRequest(-1) && dotr_disc_time_us()-start < 15000000u) {
        SzFile_DoRequest(); thd_pass();
    }
    failed+=sequence!=231 || groups!=1 || SzFile_InqGroup(0x800)!=0 || !RhFile_Term();
    for(unsigned i=0;i<79;i++) failed+=named[i+1]!=(u8)(7*i+5);
    failed+=named[0]!=0x5a || named[80]!=0x5a || checksum(raw,2048)!=MODULE_CHECKSUM;
    /* Exercise the blocking wrapper and its real callback ABI as well. */
    failed+=!SzFile_Read((s32)"./queue.bin",(s32)(named+1),79);
    failed+=SzFile_Read((s32)"./absent.bin",(s32)(named+1),79)!=0;
    printf("DOTR disc queue order=%u groups=%u failures=%u\n",sequence,groups,failed);
    return failed;
}
