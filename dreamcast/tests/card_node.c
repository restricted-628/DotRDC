/* Production card setup, six-plane clip and projection with a synthetic camera. */
#include "common.h"
static volatile unsigned cases, failures;
DuelStateBytes duelState;
_Alignas(16) u8 viewClipPlanes[6*5*sizeof(f32)];
static _Alignas(16) u8 card[0x98], vertices[8*48], scratch[8*48];
static _Alignas(16) u64 stream[96];
static u64 *cursor;
_Alignas(16) u64 D_00293D80_207aa0[2][7][2];
s32 RhBase_GetVifPacketArea(void) { return (s32)cursor; }
void RhBase_SetVifPacketArea(s32 next) { cursor=(u64 *)next; }
void RhBase_GetZBufInfo(void *out) { (void)out; ++failures; }
f32 SzView_GetScreenDistance(s32 view) { failures+=view!=0; return 200; }
void RhView_GetViewScreenMatrix(void *out) {
    f32 matrix[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 256,256,0,1};
    __builtin_memcpy(out,matrix,sizeof(matrix));
}
__attribute__((noinline)) int dotr_card_node_result(void) { return failures!=0; }
int main(void) {
    for(int wide=0;wide<=1;++wide) for(int clip=0;clip<=1;++clip)
    for(int plane=0;plane<5;++plane) {
        f32 w=wide?128:60, h=wide?184:90;
        f32 thresholds[]={-512,-h,0,h,512};
        int clipped[]={4,5,4,3,0};
        int n=clip?clipped[plane]:4;
        __builtin_memset(vertices,0x65,sizeof(vertices));
        __builtin_memset(scratch,0xa5,sizeof(scratch));
        __builtin_memset(card,0,sizeof(card));
        /* Set six inclusive half-spaces, with only plane zero cutting. */
        f32 planes[6][5]={{0}}; for(int i=0;i<6;++i) planes[i][4]=1;
        planes[0][0]=planes[0][1]=1; planes[0][3]=-thresholds[plane];
        __builtin_memcpy(viewClipPlanes,planes,sizeof(planes));
        void *v=vertices,*s=scratch;
        __builtin_memcpy(card+0x78,&v,4); __builtin_memcpy(card+0x7c,&s,4);
        card[0x81]=wide?0x10:0; card[0x83]=0xb0;
        failures+=SzDuel_GetCardNodeOnScreen(card,clip,0,0)!=1;
        u16 count; __builtin_memcpy(&count,card+0x82,2);
        failures+=count!=(0xb000|n);
        __builtin_memset(stream,0x6a,sizeof(stream)); cursor=stream+2;
        func_001DBCF0(card);
        failures+=cursor!=stream+2+(n?18+6*n:0);
        failures+=*cursor!=0x6a6a6a6a6a6a6a6aULL;
        for(int i=0;i<n;++i) {
            f32 p[12]; __builtin_memcpy(p,vertices+48*i,48);
            failures+=p[0]<256-w || p[0]>256+w || p[1]<256-h || p[1]>256+h;
            failures+=clip && p[0]+p[1]-512<thresholds[plane]-0.01f;
            failures+=p[2]!=200 || p[3]!=1 || p[7]!=1;
            u64 packed; __builtin_memcpy(&packed,vertices+48*i+16,8);
            failures+=packed!=((u16)(p[0]*16)|((u64)(u16)(p[1]*16)<<16)|((u64)200<<32));
            u64 *entry=stream+2+16+i*6;
            failures+=entry[4]!=packed || entry[5]!=4;
        }
        for(unsigned i=6*48;i<sizeof(vertices);++i) failures+=vertices[i]!=0x65 || scratch[i]!=0xa5;
        ++cases;
    }
    return dotr_card_node_result();
}
