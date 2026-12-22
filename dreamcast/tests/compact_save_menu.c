/* SH-4 simulator: real save, trade and custom menus, initializer and payload
 * codec. Only the card service is replaced; no physical VMU is touched. */
#include "common.h"
#include "dreamcast/save.h"
extern u8 campaign_bytes[0x14c] __asm__("_campaignState");
static u8 disk[2][DOTR_SAVE_MAX], readback[DOTR_SAVE_BYTES];
static size_t disk_len[2];
static _Alignas(32) u8 trade_tmp[DOTR_SAVE_BYTES];
static int allocated;
void *malloc(size_t n) { if(allocated || n>sizeof(trade_tmp)) return 0;allocated=1;return trade_tmp; }
void free(void *p) { if(p==trade_tmp) allocated=0; }
static int blocks=1, pending, writes, damage;
static volatile unsigned cases, failures, fresh_payload;
static void check(int ok) { ++cases; failures+=!ok; }
static dotr_vms_status_t media[2]={DOTR_VMS_READY,DOTR_VMS_READY};
static int probes[2];
void dotr_vms_probe_reset(void) {}
dotr_vms_status_t dotr_vms_probe(int port) {
    if((unsigned)port>=2) { check(0); return DOTR_VMS_ERROR; }
    ++probes[port];
    return media[port];
}
int dotr_vms_exists(int port) { return (unsigned)port<2 && disk_len[port]>0; }
int dotr_vms_load(int port,u8 *p) {
    if((unsigned)port>1 || !dotr_save_decode(disk[port],disk_len[port],p)) return 0;
    if(damage) p[8]^=1;
    return 1;
}
int dotr_vms_fits(int port,const u8 *p) {
    return (unsigned)port<2 && (128+dotr_save_encode(p,0,0)+511)/512 <= (unsigned)blocks;
}
int dotr_vms_writing(void) { return pending!=0; }
int dotr_vms_write(int port,const u8 *p,const u8 *old) {
    if((unsigned)port>1 || pending || (!!old != !!disk_len[port])) return -1;
    if(old && (!dotr_vms_load(port,readback) || __builtin_memcmp(old,readback,sizeof(readback)))) return -1;
    if(!dotr_vms_fits(port,p)) return -2;
    disk_len[port]=dotr_save_encode(p,disk[port],sizeof(disk[port])); pending=2; ++writes;
    return 0;
}
int dotr_vms_finish(int wait) { (void)wait; return !--pending; }
static int save_until(int end) {
    int r=TkMc_Save_Main(1);
    for(int i=0;i<20 && r!=end;i++) r=TkMc_Save_Main(0);
    return r;
}
static int load_until(int end) {
    int r=TkMc_Load_Main(1);
    for(int i=0;i<20 && r!=end;i++) r=TkMc_Load_Main(0);
    return r;
}
__attribute__((noinline)) int dotr_compact_result(void) { return failures!=0; }
int main(void) {
    SzData_Initialize(); SzData_SetRoseFlag(0);
    u8 *active=SzData_GetData(0), *peer=SzData_GetData(1);
    __builtin_memset(campaign_bytes,0,0x14c);
    media[0]=DOTR_VMS_PENDING;
    check(TkMc_Save_Main(1)==0 && TkMc_Save_Main(0)==0 && writes==0);
    media[0]=DOTR_VMS_ABSENT;
    check(TkMc_Save_Main(0)==2 && probes[1]==0);
    media[0]=DOTR_VMS_UNFORMATTED;
    check(save_until(4)==4 && writes==0 && probes[1]==0);
    media[0]=DOTR_VMS_READY;
    check(load_until(7)==7);
    blocks=0; check(save_until(5)==5 && writes==0);
    blocks=1; check(save_until(0x100)==0x100 && writes==1);
    fresh_payload=disk_len[0]; check(fresh_payload==13); /* header literal + default run */
    active[53]=0xa6; campaign_bytes[0x14b]=0x75;
    check(save_until(1)==1 && writes==1);
    for(int i=0;i<3;i++) check(TkMc_Save_Main(0)==1 && writes==1);
    check(TkMc_Save_Main(2)==9 && writes==1);
    check(TkMc_Save_Main(0)==9 && pending && writes==2);
    check(TkMc_Save_Main(1)==9 && writes==2);
    check(TkMc_Save_Main(0)==0x100 && !pending);
    active[53]=0x11; campaign_bytes[0x14b]=0x22;
    damage=1; check(load_until(10)==10 && active[53]==0x11 && campaign_bytes[0x14b]==0x22);
    check(save_until(10)==10 && writes==2);
    damage=0; check(load_until(0x100)==0x100 && active[53]==0xa6 && campaign_bytes[0x14b]==0x75);
    check(peer[53]==0);
    check(dotr_vms_load(0,readback));
    readback[4+53]=0x3f; readback[DOTR_SAVE_BYTES-1]=0xf3;
    LkCheckData((u16 *)readback);
    disk_len[1]=dotr_save_encode(readback,disk[1],sizeof(disk[1]));
    for(int custom=1;custom>=0;--custom) {
        int r=custom?TkMc_Custom_Main(1):TkMc_Trade_Load_Main(1);
        for(int i=0;i<20 && r!=0x100;i++)
            r=custom?TkMc_Custom_Main(0):TkMc_Trade_Load_Main(0);
        check(r==0x100 && active[53]==0xa6 && peer[53]==0x3f && campaign_bytes[0x14b]==0xf3);
    }
    active[53]=0x3f; peer[53]=0xa6;
    media[1]=DOTR_VMS_PENDING;
    TkMc_Trade_Save_Main(1);
    TkMc_Trade_Save_Main(0);
    check(writes==2 && !pending);
    media[1]=DOTR_VMS_ABSENT;
    check(TkMc_Trade_Save_Main(0)==(2|0x80) && writes==2);
    media[1]=DOTR_VMS_READY;
    int r=TkMc_Trade_Save_Main(1);
    for(int i=0;i<30 && r!=0x100;i++) r=TkMc_Trade_Save_Main(0);
    check(r==0x100 && writes==4 && !allocated);
    check(dotr_vms_load(0,readback) && readback[57]==0x3f && readback[DOTR_SAVE_BYTES-1]==0x75 && LkCheckData((u16 *)readback));
    check(dotr_vms_load(1,readback) && readback[57]==0xa6 && readback[DOTR_SAVE_BYTES-1]==0xf3 && LkCheckData((u16 *)readback));
    r=TkMc_Trade_Load_Main(1);
    for(int i=0;i<20 && r!=0x100;i++) r=TkMc_Trade_Load_Main(0);
    check(r==0x100);
    disk[1][0]^=1;
    r=TkMc_Trade_Save_Main(1);
    for(int i=0;i<20 && r!=10;i++) r=TkMc_Trade_Save_Main(0);
    check(r==10 && writes==4 && !allocated);
    disk[1][0]^=1;
    r=TkMc_Trade_Load_Main(1);
    for(int i=0;i<20 && r!=0x100;i++) r=TkMc_Trade_Load_Main(0);
    check(r==0x100);
    active[53]=0x19; peer[53]=0x27;
    r=TkMc_Trade_Save_Main(1);
    for(int i=0;i<20 && (writes<5 || pending);i++) r=TkMc_Trade_Save_Main(0);
    check(writes==5 && !pending && r!=0x100);
    size_t saved_len=disk_len[1];
    disk_len[1]=0; /* Remove B after A retires, before B submits. */
    r=TkMc_Trade_Save_Main(0);
    check(r==(10|0x80) && writes==5 && !allocated);
    disk_len[1]=saved_len;
    check(dotr_vms_load(0,readback) && readback[57]==0x19 && readback[DOTR_SAVE_BYTES-1]==0x75);
    check(dotr_vms_load(1,readback) && readback[57]==0xa6 && readback[DOTR_SAVE_BYTES-1]==0xf3);
    r=TkMc_Trade_Save_Main(1);
    for(int i=0;i<20 && r!=10;i++) r=TkMc_Trade_Save_Main(0);
    check(r==10 && writes==5);
    check(TakuSave_card_format()==13 && TakuSave_card_unformat()==13 && writes==5);
    return dotr_compact_result();
}
