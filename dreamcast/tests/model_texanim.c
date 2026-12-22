/* Real named CD queue, texture binding, animation converter and packet walk. */
#include "common.h"
#include "dreamcast/file_disc.h"
extern int printf(const char *,...);
extern void thd_pass(void);
static unsigned cases,failures;
static _Alignas(16) u8 model[0x210];
static _Alignas(16) u64 packet[14];
static s32 slot[4];
static void check(int ok) {
    ++cases;
    if(!ok) { ++failures; printf("texanim check %u failed\n",cases); }
}
static void drain(void) {
    unsigned t=dotr_disc_time_us();
    while(SzFile_InqRequest(-1) && dotr_disc_time_us()-t<5000000u) {
        SzFile_DoRequest(); thd_pass();
    }
    check(!SzFile_InqRequest(-1));
}
static void render(void) {
    modelSlots[0]=(void *)model;
    modelSlots[0]->slots[0]=(void *)model;
    *(float *)(model+0x19c)=1.0f;
    packet[12]=0x12345678;
    for(int i=0;i<2;i++) {
        if(i) model[0x20d]|=1; /* freeze at cell 1 */
        __builtin_memset(packet,0xff,96);
        check(SzModel_LoadTexAnim_Pipe((s32)packet,0,0x42,slot)==(s32)(packet+12));
        const u64 expected[]={0x10000005,0x5100000511000000ULL,
            0x1000000000008004ULL,14,0x1304004213040042ULL,0x50,
            0x000d000e00020009ULL,0x51,0x0000000900000008ULL,0x52,2,0x53};
        for(unsigned j=0;j<12;j++) check(packet[j]==expected[j]);
        check(packet[12]==0x12345678);
    }
    modelSlots[0]->lv[0]=-1;
    check(SzModel_LoadTexAnim_Pipe((s32)packet,0,0x42,slot)==(s32)packet);
}
static void boundaries(void) {
    /* XY uses a second conversion of the grid field, unlike X and Y. */
    static u8 grid[]="LOOP:*:XY:8x3:1:8x9:1,2:14,13";
    u8 *xy=lSzModel_TexAnimConv(slot[0],grid);
    check(xy && (xy[0]>>5)==4 && xy[2]==0x38);
    if(xy) SzMem_Free((s32)xy);
    static u8 rows[]="# ignore\r\nLOOP2:a:X:4:1:8x9:2,3:4,5\r\n"
        "loop:A:Y:2:2:0x999:999,-1:0,1\nREVERSE2:!:RX:3:2/4:8x9:2,3:4,5\n"
        "REVERSE:*:RY:4:2/4:8x9:2,3:4,5\nSHOT3:a:2:4:8x9:2,3:4,5\n"
        "SHOT2:a:2:4:8x9:2,3:4,5\nSHOT:a:2:4:8x9:2,3:4,5\nBAD";
    u8 *p=lSzModel_TexAnimConv(slot[0],rows);
    check(p!=NULL);
    if(p) {
        static const u8 masks[]={1,1,255,255,1,1,1};
        static const u8 grids[]={0x14,0x21,0x13,0x41,0x11,0x11,0x11};
        for(int i=0;i<7;i++) {
            u8 *r=p+24*i;
            check((r[0]&1)==(i==6));check(((r[0]>>2)&7)==i);
            check(r[1]==masks[i]);check(r[2]==grids[i]);
        }
        u16 *clamp=(void *)(p+24+8);
        check(clamp[0]==1 && clamp[1]==256 && clamp[2]==255 && clamp[3]==0);
        SzMem_Free((s32)p);
    }
    static char batch[1800]; static const char row[]="LOOP:*:X:3:1:8x9:1,2:14,13\n";
    unsigned n=0;
    for(int i=0;i<48;i++) { __builtin_memcpy(batch+n,row,sizeof(row)-1); n+=sizeof(row)-1; }
    p=lSzModel_TexAnimConv(slot[0],(u8 *)batch);
    check(p!=NULL);
    if(p) {
        for(int i=0;i<48;i++) check((p[24*i]&1)==(i==47));
        SzMem_Free((s32)p);
    }
    /* The last byte belongs to the input; extra capacity must not be parsed. */
    u32 req[9]={0}; s32 dest[4]={slot[0]};
    req[2]=sizeof(row)+8; req[4]=sizeof(row)-2; req[5]=SzMem_Alloc(req[2]); req[7]=(u32)dest;
    if(!req[5]) { check(0); return; }
    __builtin_memcpy((void *)req[5],row,sizeof(row)-2);
    __builtin_memset((u8 *)req[5]+req[4],'9',req[2]-req[4]);
    lSzModel_LoadTexAnimFileCB(req,1);
    check(dest[2] && *(u16 *)(dest[2]+18)==13);
    if(dest[2]) SzMem_Free(dest[2]);
    req[5]=SzMem_Alloc(1);req[4]=0;
    lSzModel_LoadTexAnimFileCB(req,1);check(!dest[2]);
    dest[2]=123; req[5]=0;
    lSzModel_LoadTexAnimFileCB(req,0);check(dest[2]==123);
    check(!lSzModel_TexAnimConv(0,rows));
    __builtin_memset(batch,'a',150); batch[150]=0;
    check(!lSzModel_TexAnimConv(slot[0],(u8 *)batch));
}
static u8 *packed;
static void received(void *request,s32 ok) { packed=ok?(u8 *)((u32 *)request)[5]:NULL; }
static void retail(const char *name) {
    packed=NULL;
    check(!!SzFile_ReadRequest(3,(s32)name,0,-1,(s32)received,0));
    drain();
    check(packed!=NULL);
    if(!packed) return;
    __builtin_memset(model,0,sizeof(model));modelSlots[0]=(void *)model;
    *(void **)(model+0x138)=packed; *(void **)(model+0x13c)=packed+16;
    u32 *tab=(u32 *)(packed+*(u32 *)(packed+0x38)), *r=tab+4;
    u8 *tex=packed+r[0],*rows=packed+r[2];
    check(SzModel_BindTextureFile(0) && (u8 *)r[0]==tex && (u8 *)r[2]==rows);
    check(((u8 **)tex)[3]==tex && r[3]==0);
    for(unsigned i=0;i<9;i++) {
        unsigned x=(i%4)*64;
        __builtin_memset(packet,0xdf,sizeof(packet));
        check(SzModel_LoadTexAnim_Pipe((s32)packet,0,0x42,r)==(s32)(packet+(x?12:0)));
        check(rows[3]==i%4 && ((u32 *)rows)[5]==i+1);
        if(x) {
            check(packet[4]==0x1304004213040042ULL && packet[6]==x);
            check(packet[8]==0x0000008000000040ULL && packet[11]==0x53);
        } else check(packet[0]==0xdfdfdfdfdfdfdfdfULL);
    }
    modelSlots[0]=NULL;SzMem_Free((s32)packed);
}
int main(void) {
    SzMem_Init();SzFile_Init();check(RhFile_Init());
    check(!!SzFile_ReadRequest(0,(s32)"first.tm2",0,-1,(s32)lSzModel_LoadTextureFileCB,(s32)slot));
    check(!!SzFile_ReadRequest(0,(s32)"first.anm",0,-1,(s32)lSzModel_LoadTexAnimFileCB,(s32)slot));
    drain();
    check(slot[0] && ((u32 *)slot[0])[3]==(u32)slot[0]);
    check(slot[2] && *(u16 *)(slot[2]+18)==13);
    if(slot[0] && slot[2]) {render();boundaries();}
    retail("pack2.rh0");retail("pack3.rh0");
    if(slot[0]) SzMem_Free(slot[0]);
    if(slot[2]) SzMem_Free(slot[2]);
    check(RhFile_Term());
    printf("DOTR model-texanim %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
    return !!failures;
}
