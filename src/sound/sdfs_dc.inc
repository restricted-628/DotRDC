/* The sound reader is serviced by the original application's SzFile queue,
 * never by a callback in an IRQ. Native substitute for the SDFS transfer
 * record and single EE staging address. No IOP RPC is provided here. */
#include "dreamcast/file_disc.h"
static struct {
    int active,result,waiting;
} sd_read;

static void sd_read_complete(void *request,s32 ok) {
    (void)request;
    sd_read.result=ok;
    sd_read.active=0;
}
static int sd_read_start(const char *file,u8 *buf,int pos,int bytes) {
    if(!dotr_file_can_wait() || sd_read.active || sd_read.waiting || !file || !*file || pos<0 || bytes<=0 || !buf ||
       (unsigned)bytes>0x3ffff000u || (unsigned)pos>0x3ffff000u-(unsigned)bytes ||
       (u32)buf>0xffffffffu-(unsigned)bytes) return 0;
    const char *dir=(const char *)dotr_disc_env("SDDIR");
    if(!dir) dir=".";
    unsigned d=__builtin_strlen(dir),f=__builtin_strlen(file);
    char path[128];
    if(d>=sizeof(path)-1 || f>=sizeof(path)-1-d) return 0;
    __builtin_memcpy(path,dir,d); path[d]='/';
    __builtin_memcpy(path+d+1,file,f+1);
    sd_read.active=1; sd_read.result=0;
    if(dotr_file_queue_sound(path,buf,pos,bytes,sd_read_complete)) return 1;
    sd_read.active=0; return 0;
}
s32 SDFS_IsUsingNow(void) { return sd_read.active; }
s32 SDFS_ReadToEE(s32 file,s32 destination,s32 position,s32 size) {
    return sd_read_start((const char *)file,(u8 *)destination,position,size) ? 1 : -1;
}
s32 SDFS_ReadToEEBlock(s32 file,s32 destination,s32 position,s32 size) {
    extern void thd_pass(void);
    if(!dotr_file_can_block() || !sd_read_start((const char *)file,(u8 *)destination,position,size))
        return 0;
    sd_read.waiting=1;
    while(sd_read.active) { SzFile_DoRequestS(); if(sd_read.active) thd_pass(); }
    sd_read.waiting=0;
    return sd_read.result;
}
