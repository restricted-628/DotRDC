/* Real group selection and service; device completion and remap controlled. */
#include "common.h"
#include "sound/group_queue_dc.h"
#include "dreamcast/sfx_device.h"

static s32 work[0x2a80/4];
s32 *g_SDValue=work;
s16 soundState[6];
volatile unsigned checks,failures;
#define CHECK(v) do { ++checks; if (!(v)) ++failures; } while(0)
static int starts,polls,stops,maps,accept=1,result=1,reselect;
static unsigned slot,member;
static int group;
void SD_SEStop(s32 channel,s32 cue) {
    CHECK((unsigned)channel<4 && cue==-1); ++stops;
}
s32 SzDuel_Xax2New(s32 id) { ++maps; return id==999 ? 999 : id+10; }
int dotr_sfx_device_reselect(unsigned s,int id,unsigned m) {
    CHECK(!sound_groups_pending() && m==(s<2 ? 0 : id+10));
    return reselect;
}
int dotr_sfx_device_begin(unsigned s,int id,unsigned m) {
    ++starts; slot=s; group=id; member=m;
    CHECK((work[0]&0x4000) && sound_groups_pending());
    return accept;
}
int dotr_sfx_device_poll(void) { ++polls; return result; }

__attribute__((noinline)) void bank_result(void) { __asm__ volatile(""); }
int main(void) {
    for(int i=0;i<4;++i) soundState[i]=-1;
    *((u8 *)soundState+8)=1;
    SD_ClearXferQueue();
    CHECK(!dotr_sfx_queue_group(0,0,0));
    work[0]=1; work[1]=4;
    CHECK(!SzSound_TransferSEGrp(0,1,0) && !SzSound_TransferSEGrp(3,999,0));
    CHECK(!sound_groups_pending() && !stops && maps==1);
    CHECK(SzSound_TransferSEGrp(0,0,0) && SzSound_TransferSEGrp(0,0,0) && stops==1);
    CHECK(SzSound_TransferSEGrp(1,0,0) && sound_groups_pending());
    dotr_sfx_service_groups();
    CHECK(slot==0 && group==0 && member==0);
    result=0; dotr_sfx_service_groups();
    CHECK(starts==1 && polls==1 && (work[0]&0x4000));
    result=1; dotr_sfx_service_groups(); dotr_sfx_service_groups();
    CHECK(starts==2 && slot==1 && !member);
    dotr_sfx_service_groups();
    CHECK(!sound_groups_pending() && !(work[0]&0x4000));
    for(int i=0;i<7;++i) CHECK(SzSound_TransferSEGrp(2,100+i,1));
    CHECK(!SzSound_TransferSEGrp(2,107,1) && soundState[2]==106);
    int previous=maps;
    for(unsigned i=0;i<7;++i) {
        dotr_sfx_service_groups();
        CHECK(slot==2 && group==100+i && member==110+i && maps==previous);
        result=-1; dotr_sfx_service_groups();
        CHECK(soundState[2]==(i==6 ? -1 : 106));
    }
    CHECK(!sound_groups_pending() && starts==9);
    CHECK(SzSound_TransferSEGrp(2,106,0));
    accept=0; dotr_sfx_service_groups();
    CHECK(soundState[2]==-1 && !sound_groups_pending());
    reselect=1;
    CHECK(SzSound_TransferSEGrp(3,356,0) && soundState[3]==356 && !sound_groups_pending());
    CHECK(starts==10 && !(work[0]&0x4000));
    bank_result();
    return failures!=0;
}
