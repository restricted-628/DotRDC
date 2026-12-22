/* Link the optimized game objects, not recompiled copies of the kernels. */
#include <string.h>
#include <sh4zam/shz_xmtrx.h>
#include "dreamcast/geom_transform.h"

extern void RhGeom_InvertMatrix(void *,void *);
extern void *RhMem_CopyMemory16(void *,void *,int);
extern void *RhMem_CopyMemory4(void *,void *,int);
extern unsigned char *RhMem_CopyMemory(unsigned char *, unsigned char *, int);
extern signed char *RhMem_FillMemory(signed char *,signed char,int);
extern void *RhMem_FillMemory4(void *,int,int);
extern int TaLogic015_GetSpellPlay(int,unsigned char *,void *,int);
extern int TaLogic015_IsOpenMoveUnit(int,int,int,int,int,int);
extern int TaLogic015_SetSpecialComboQue(int,void *,void *);
extern int TaLogic006_SetSpecialComboQue(int,void *,void *);
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x)){++failures; if(!first) first=__LINE__;} } while(0)

static void cameras(void) {
    const float seed[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    shz_mat4x4_t saved, after;
    memcpy(&saved,seed,sizeof saved);
    shz_xmtrx_load_4x4(&saved);
    for(int i=0;i<128;++i) {
        float eye[4]={i*7-400,640,160-i,1}, dir[4]={i%5-2,-4,i%7+1,0};
        float view[16], pose[16], reference[16]={0};
        dotr_camera_pair(view,pose,eye,dir,i*511);
        shz_xmtrx_store_4x4(&after);
        CHECK(!memcmp(&after,&saved,sizeof saved));
        RhGeom_InvertMatrix(reference,pose);
        for(int j=0;j<16;++j)
            CHECK(__builtin_fabsf(view[j]-reference[j]) < (j<12 ? 0.00001f : 0.002f));
    }
}

static int hand[5], length;
void TaHand_GetNextHand(int side,int *out) { (void)side; memcpy(out,hand,sizeof hand); }
int TaHand_GetNextHandNum(int side) { (void)side; return length; }
int TaHand_GetCardKind(int id) { return id << 5; }
void SzDuel_InitCardInfo(void *out,int id) { *(int *)out=id; }

int SzDuel_GetUnit(int side,int id) { return side || id; }
int SzDuel_GetUnitStatus(int side,int id,int flag) { return id==2 || flag; }
int SzDuel_GetField(int x,int z) { return x+7*z; }
int CheckLandAgreement2(int land,int side,int id) { return land%3; }
int TaHand_CanAffordSummonCost(int side,int id) { return side==0; }
int Ta_GetHandEnchant(int a,int b) { return a==0 && b==2 ? 0 : -1; }
long long TaEnc_GetEncScore(int id) { return id*50; }

static void opponents(void) {
    for(int a=0;a<49;++a) for(int b=0;b<49;++b) {
        int d=__builtin_abs(a%7-b%7)+__builtin_abs(a/7-b/7);
        for(int id=0;id<3;++id)
            CHECK(TaLogic015_IsOpenMoveUnit(0,id,a%7,a/7,b%7,b/7)==
                  (d==2 && id==1 && a%3==1));
    }
    for(int score=0;score<=1;++score) {
        int (*queue)(int,void *,void *)=score ? TaLogic015_SetSpecialComboQue :
                                                TaLogic006_SetSpecialComboQue;
        unsigned char combo[12]={0};
        short info[31]={0};
        length=5;
        hand[0]=hand[2]=0;
        hand[1]=hand[4]=2;
        hand[3]=1;
        CHECK(queue(0,combo,info)==1);
        CHECK(!combo[5] && combo[6]==2 && combo[7]==1 && combo[8]==4);
        CHECK(combo[9]==255 && combo[10]==255 && !combo[11]);
        CHECK(info[28]==score*200 && info[29]==score*200);
        CHECK(queue(1,combo,info)==-1 && combo[6]==255);
        CHECK(queue(0,combo,0)==-1);
    }
}

static void spells(void) {
    for(length=0;length<=5;++length) {
        for(int bits=0;bits<(1<<(2*length));++bits) {
            for(int i=0;i<5;++i) hand[i]=(bits>>(2*i))&3;
            for(int mode=-1;mode<4;++mode) {
                int want=-1, id=-1;
                unsigned char combo[12]={0};
                for(int i=0;i<length && want<0;++i) if(hand[i]==mode) want=i;
                for(int i=0;i<length && want<0;++i) if(hand[i] && hand[i]!=2) want=i;
                for(int i=0;i<length && want<0;++i) if(hand[i]) want=i;
                int rc=TaLogic015_GetSpellPlay(0,combo,&id,mode<0?999:mode);
                CHECK(rc==(want<0?-1:1) && id==(want<0?-1:hand[want]));
                CHECK(combo[5]==0 && combo[6]==(unsigned char)want && !combo[11]);
                for(int j=7;j<11;++j) CHECK(combo[j]==255);
            }
        }
    }
}

static void spans(void) {
    _Alignas(32) unsigned char data[512];
    for(int n=-1;n<=16;++n) {
        int len=n>0?n*16:0;
        for(int j=0;j<512;++j) data[j]=(unsigned char)(j*37+j/256);
        CHECK(RhMem_CopyMemory16(data+256,data,n)==data+256+len);
        CHECK(!memcmp(data,data+256,len));
        CHECK(RhMem_CopyMemory16(data+16,data,n)==data+16+len);
        for(int j=0;j<len;++j) CHECK(data[16+j]==data[j%16]);
        CHECK(RhMem_CopyMemory4(data+256,data,n)==data+256+len/4);
        CHECK(!memcmp(data,data+256,len/4));
        CHECK(RhMem_CopyMemory4(data+4,data,n)==data+4+len/4);
        for(int j=0;j<len/4;++j) CHECK(data[4+j]==data[j%4]);
        CHECK(RhMem_CopyMemory(data+256,data,n)==data+256+len/16);
        CHECK(!memcmp(data,data+256,len/16));
        CHECK(RhMem_CopyMemory(data+1,data,n)==data+1+len/16);
        for(int j=1;j<=n;++j) CHECK(data[j]==data[0]);
        CHECK(RhMem_FillMemory((signed char *)data,-2,n)==(signed char *)data+len/16);
        for(int j=0;j<n;++j) CHECK(data[j]==254);
        for(int v=0;v<=1;++v) {
            int word=v?0x12345678:0x55555555;
            CHECK(RhMem_FillMemory4(data,word,n)==data+len/4);
            for(int j=0;j<n;++j) CHECK(!memcmp(data+j*4,&word,4));
        }
    }
}

__attribute__((noinline)) int cpu_result(void) { return failures!=0; }
int main(void) {
    cameras();
    spans();
    spells();
    opponents();
    return cpu_result();
}
