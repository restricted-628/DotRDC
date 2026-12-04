/* The sound reader is serviced by the original application's SzFile queue,
 * never by a callback in an IRQ. Native substitute for the SDFS transfer
 * record and single EE staging address. No IOP RPC is provided here. */
#include "dreamcast/file_disc.h"
static struct {
    char path[128];
    u8 *dst;
    u32 pos,left,skip,take;
    int active,bounce,result,waiting;
} sd_read;
static _Alignas(32) u8 sd_sector[2048];
static void sd_read_complete(void *,s32);

static int sd_read_post(void) {
    unsigned skip=sd_read.pos&2047, n=sd_read.left, offset=sd_read.pos;
    u8 *buf=sd_read.dst;
    /* Whole runs directly to the caller; partial head/tail through a
     * private sector. Never round the destination capacity upwards. */
    sd_read.skip=skip;
    sd_read.bounce=skip || n<2048;
    if(sd_read.bounce) {
        /* Loose named files accept byte reads, including a short final
         * sector. Mapped disc records reject unaligned requests before
         * enqueue; only those need the sector scratch path below. */
        sd_read.take=n;
        if(SzFile_ReadRequestParam(0x1400,2,(s32)sd_read.path,(s32)buf,n,
                                  offset,n,(s32)sd_read_complete,0)) {
            sd_read.bounce=0;
            return 1;
        }
        sd_read.take=n<2048-skip ? n : 2048-skip;
        offset-=skip; buf=sd_sector; n=2048;
    } else {
        n &= ~2047u; sd_read.take=n;
    }
    return SzFile_ReadRequestParam(0x1400,2,(s32)sd_read.path,(s32)buf,
                                   n,offset,n,(s32)sd_read_complete,0)!=0;
}
static void sd_read_complete(void *request,s32 ok) {
    (void)request;
    if(ok) {
        if(sd_read.bounce) __builtin_memcpy(sd_read.dst,sd_sector+sd_read.skip,sd_read.take);
        sd_read.pos+=sd_read.take;
        sd_read.dst+=sd_read.take;
        sd_read.left-=sd_read.take;
        if(sd_read.left && sd_read_post()) return;
    }
    sd_read.result=ok && !sd_read.left;
    sd_read.active=0;
}
static int sd_read_start(const char *file,u8 *buf,int pos,int bytes) {
    if(!dotr_file_can_wait() || sd_read.active || sd_read.waiting || !file || !*file || pos<0 || bytes<=0 || !buf ||
       (unsigned)bytes>0x3ffff000u || (unsigned)pos>0x3ffff000u-(unsigned)bytes ||
       (u32)buf>0xffffffffu-(unsigned)bytes) return 0;
    const char *dir=(const char *)dotr_disc_env("SDDIR");
    if(!dir) dir=".";
    unsigned d=__builtin_strlen(dir),f=__builtin_strlen(file);
    if(d>=sizeof(sd_read.path)-1 || f>=sizeof(sd_read.path)-1-d) return 0;
    __builtin_memcpy(sd_read.path,dir,d); sd_read.path[d]='/';
    __builtin_memcpy(sd_read.path+d+1,file,f+1);
    sd_read.pos=pos; sd_read.left=bytes; sd_read.dst=buf;
    sd_read.active=1; sd_read.result=0;
    if(sd_read_post()) return 1;
    sd_read.active=0; return 0;
}
s32 SDFS_IsUsingNow(void) { return sd_read.active; }
s32 SDFS_ReadToEE(s32 file,s32 destination,s32 position,s32 size) {
    return sd_read_start((const char *)file,(u8 *)destination,position,size) ? 1 : -1;
}
s32 SDFS_ReadToEEBlock(s32 file,s32 destination,s32 position,s32 size) {
    extern void thd_pass(void);
    if(!sd_read_start((const char *)file,(u8 *)destination,position,size))
        return 0;
    sd_read.waiting=1;
    while(sd_read.active) { SzFile_DoRequest(); if(sd_read.active) thd_pass(); }
    sd_read.waiting=0;
    return sd_read.result;
}
