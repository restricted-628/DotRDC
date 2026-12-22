/* Execute the overlay ABI, projection and packet sorter together. */
#include "common.h"
static volatile unsigned cases,failures;
static _Alignas(16) u64 stream[64];
static u64 *cursor;
static _Alignas(16) f32 matrix[16];
static unsigned fallback;
#include "dreamcast/overlay_projection_work.h"
_Alignas(16) u64 gsRegisterSets[2][7][2];
void RhView_GetWorldScreenMatrix(void *out) { ++fallback; __builtin_memcpy(out,matrix,64); }
s32 RhBase_GetVifPacketArea(void) { return (s32)cursor; }
void RhBase_SetVifPacketArea(s32 p) { cursor=(u64 *)p; }
void RhBase_GetZBufInfo(void *out) { (void)out; ++failures; }
static unsigned reads[4];
static s32 word(unsigned i,void *p) { ++reads[i]; return (s32)p; }
static void *pointer(unsigned i,void *p) { ++reads[i]; return p; }
static s32 sort_depth(s32 z) { ++reads[3]; return z; }
static void pipe_chain(void) {
    static const s32 depths[]={-1,0,3,6,7,23};
    for(unsigned test=0;test<6;++test) for(unsigned skip=0;skip<=1;++skip) {
        struct {u32 tag; void *next;} slots[8]={0};
        struct {void *slots; u32 pad[2]; s32 shift;} ot={slots,{0,0},3};
        _Alignas(16) u64 pk[]={((u64)(skip?7:4)<<16)|1,1,0xfedcba9876543210ULL};
        unsigned bucket=(u32)depths[test]>6?6:(unsigned)depths[test];
        __builtin_memset(stream,0x6b,sizeof(stream));
        __builtin_memset(reads,0,sizeof(reads));
        void *base=stream+2; slots[bucket].next=slots;
        void *a=func_00207650(word(0,base),pointer(1,pk),word(2,&ot),sort_depth(depths[test]));
        void *b=func_00207650(pointer(0,a),word(1,pk),pointer(2,&ot),sort_depth(depths[test]));
        for(unsigned i=0;i<4;++i) failures+=reads[i]!=2;
        if(skip) {
            failures+=a!=base || b!=base || slots[bucket].next!=slots;
            for(unsigned i=0;i<64;++i) failures+=stream[i]!=0x6b6b6b6b6b6b6b6bULL;
        } else {
            failures+=a!=stream+12 || b!=stream+22 || slots[bucket].next!=a ||
                      (u32)(stream[2]>>32)!=(u32)slots || (u32)(stream[12]>>32)!=(u32)base;
            failures+=stream[10]!=pk[2] || stream[11]!=1 || stream[20]!=pk[2] || stream[21]!=1 ||
                      stream[22]!=0x6b6b6b6b6b6b6b6bULL;
        }
        ++cases;
    }
}
__attribute__((noinline)) int dotr_projection_result(void) { return failures!=0; }
static void maximum_work(void) {
    extern unsigned char dotr_effect_scratchpad[0x4000];
    _Alignas(16) f32 points[16][4];
    _Alignas(16) u64 packet[2+18];
    __builtin_memset(dotr_effect_scratchpad,0xa5,0x4000);
    _Static_assert(sizeof(dotr_overlay_projection_work)==256,"sixteen XYZW vectors");
    matrix[0]=matrix[5]=matrix[10]=matrix[15]=1;
    for(unsigned calcq=0;calcq<2;++calcq) {
        __builtin_memset(packet,0,sizeof(packet));
        packet[0]=18; packet[1]=0x4444444444444444ULL;
        for(unsigned i=0;i<16;++i) {
            points[i][0]=i+1; points[i][1]=40; points[i][2]=20; points[i][3]=-1;
        }
        f32 depth=0;
        s32 ok=calcq?Ex3d_RotTransPersAutoCalcQ(points,(void *)SCRATCHPAD_ADDR,matrix,packet,&depth)
                    :Ex3d_RotTransPersAuto(points,(void *)SCRATCHPAD_ADDR,matrix,packet,&depth);
        failures+=!ok || depth!=1 || packet[18]!=0 || packet[19]!=0;
        for(unsigned i=0;i<16;++i)
            failures+=dotr_overlay_projection_work[i][0]!=i+1 ||
                      packet[2+i]!=(((u64)20<<32)|(40u*16u<<16)|((i+1)*16u));
        for(unsigned i=0;i<0x4000;++i) failures+=dotr_effect_scratchpad[i]!=0xa5;
        ++cases;
    }
}
int main(void) {
    maximum_work();
    pipe_chain();
    matrix[0]=matrix[5]=matrix[10]=matrix[15]=1; matrix[3]=0.5f;
    for(int tex=0;tex<=1;++tex) for(int implicit=0;implicit<=1;++implicit)
    for(int list=0;list<=1;++list) for(int bad=-1;bad<4;++bad) {
        struct {u32 tag; void *next;} slots[8]={0};
        struct {void *slots; u32 pad[2]; s32 shift;} ot={slots,{0,0},3};
        slots[3].next=slots;
        _Alignas(16) u64 packet[20], initial[20];
        f32 pos[4][4];
        unsigned stride=tex?3:2, n=stride*4;
        u64 tags=0; for(unsigned i=0;i<4;++i)
            tags|=(tex?0x412ULL:0x41ULL)<<(4*stride*i);
        for(unsigned i=0;i<20;++i) packet[i]=0xcd87000000000100ULL+i;
        packet[0]=n|((u64)(tex?0x24:4)<<16); packet[1]=tags;
        __builtin_memcpy(initial,packet,sizeof(packet));
        for(int i=0;i<4;++i) {
            pos[i][0]=2*(i+1);pos[i][1]=i==bad?-1:30;pos[i][2]=60;pos[i][3]=-123;
        }
        __builtin_memset(stream,0x5d,sizeof(stream)); cursor=stream+2; fallback=0;
        unsigned char *scratch=(void *)dotr_overlay_projection_work;
        __builtin_memset(scratch,0x38,80);
        s32 rv=tex?func_00108FF0(pos,packet,(s32)(implicit?NULL:matrix),list?&ot:NULL)
                  :func_00108F90(pos,packet,implicit?NULL:matrix,(s32)(list?&ot:NULL));
        failures+=rv!=0 || fallback!=(unsigned)implicit;
        for(unsigned i=0;i<4;++i) {
            unsigned slot=2+(i+1)*stride-1;
            f32 inv=1.0f/(2+i);
            u64 xyz=(initial[slot]&0xff00000000000000ULL)|
                (u16)((pos[i][0]*inv)*16)|((u64)(u16)((30*inv)*16)<<16)|
                ((u64)(u32)(60*inv)<<32);
            if(bad<0 || (int)i<bad) initial[slot]=xyz;
            failures+=pos[i][3]!=1;
        }
        failures+=__builtin_memcmp(initial,packet,sizeof(packet))!=0;
        for(unsigned i=64;i<80;++i) failures+=scratch[i]!=0x38;
        u64 *first=stream+2;
        if(bad>=0) {
            failures+=cursor!=first || slots[3].next!=slots;
            for(unsigned i=0;i<64;++i) failures+=stream[i]!=0x5d5d5d5d5d5d5d5dULL;
        } else {
            unsigned offset=tex?12:8;
            failures+=cursor!=first+offset+2*n || slots[3].next!=(list?(void *)first:(void *)slots);
            failures+=(u32)(first[0]>>32)!=(list?(u32)slots:0u);
            for(unsigned i=0;i<n;++i) failures+=first[offset+2*i]!=packet[2+i] ||
                                                   first[offset+2*i+1]!=((tags>>(4*i))&15);
            if(tex) failures+=first[8]!=packet[n+3] || first[9]!=6 ||
                               first[10]!=packet[n+4] || first[11]!=0x14;
            failures+=stream[1]!=0x5d5d5d5d5d5d5d5dULL || *cursor!=0x5d5d5d5d5d5d5d5dULL;
        }
        ++cases;
    }
    for(int implicit=0;implicit<2;++implicit) for(int bad=-1;bad<2;++bad) {
        struct {u32 tag; void *next;} slots[8]={0};
        struct {void *slots; u32 pad[2]; s32 shift;} ot={slots,{0,0},3};
        _Alignas(16) u64 packet[10]={0x00110004,0x4141,0x1122334455667788ULL,
            0xa500010203040506ULL,0x8899aabbccddeeffULL,0xc300050403020100ULL};
        f32 pos[2][4]={{2,30,60,99},{4,30,60,-1}};
        u64 expected[10]; __builtin_memcpy(expected,packet,sizeof(packet));
        if(bad>=0) pos[bad][1]=-1;
        for(int i=0;i<2 && (bad<0 || i<bad);++i) {
            f32 inv=1.0f/(2+i);
            expected[3+2*i]=(expected[3+2*i]&0xff00000000000000ULL)
                | (u16)(16*(pos[i][0]*inv)) | ((u64)(u16)(16*(30*inv))<<16)
                | ((u64)(bad<0?0xffffff:(u32)(60*inv))<<32);
        }
        cursor=stream+2; fallback=0;
        failures+=func_00109050(pos,packet,implicit?NULL:matrix,(s32)&ot)!=0;
        failures+=fallback!=(unsigned)implicit || __builtin_memcmp(expected,packet,sizeof(packet))!=0;
        failures+=slots[0].next!=(bad<0?(void *)(stream+2):NULL);
        failures+=(cursor==stream+2)!=(bad>=0);
        for(int i=1;i<8;++i) failures+=slots[i].next!=NULL;
        ++cases;
    }
    return dotr_projection_result();
}
