/* Exercise the game's actual request traversal and transfer builder, with
 * private, unmodified RH2 header/packet tables supplied by the verifier. */
#define DOTR_DC_LEGACY_SCREEN_TEST 1
#include "system/sztext.c"
#include "homing_tables.inc"
static _Alignas(16) unsigned char packets[4096];
static volatile unsigned checks,errors,first;
static void check(int yes,int line){++checks;if(!yes){if(!errors)first=line;++errors;}}
#define EXPECT(x) check(!!(x),__LINE__)
void *RhMem_CopyMemory16(void *dst,void *src,s32 count){
    __builtin_memcpy(dst,src,count*16); return (u8 *)dst+count*16;
}
__attribute__((noinline)) void layout_done(void){__asm__ volatile("");}
static void test(unsigned interloper) {
    __builtin_memset(item_storage,0,sizeof(item_storage));
    for(unsigned i=0;i<16;i++){
        Entry_002008A0 *s=&textureItems[i]; s->id=i; s->category=4; s->occupied=(int)headers[i];
    }
    unsigned ids[]={0,15,7,13,14};
    for(unsigned i=0;i<4+interloper;i++) EXPECT(SzText_LoadRequest(4,ids[i])==(int)headers[ids[i]]);
    EXPECT(SzText_InitClutManage(0x3bc0,2)==64);
    int size=0,start=0x3c00,out=SzText_DoRequest_Pipe((int)packets,4,start,&size);
    unsigned offset=0;
    for(unsigned i=0;i<16;i++){
        if(i!=0 && i!=7 && i!=13 && i!=15 && !(interloper && i==14)) continue;
        u64 tex;int bytes;__builtin_memcpy(&tex,headers[i]+48,8);
        __builtin_memcpy(&bytes,headers[i]+20,4);
        EXPECT((tex&0x3fff)==(unsigned)start);
        EXPECT(((tex>>37)&0x3fff)>=0x3bc0 && ((tex>>37)&0x3fff)<0x3c00);
        for(int j=0;j<bytes/48;j++){
            u16 page;__builtin_memcpy(&page,packets+offset+j*48+36,2);
            EXPECT((page&0x3fff)==(j?start+32*(j-1):(int)(tex>>37&0x3fff)));
        }
        if(i==13) EXPECT((bytes/48-1)*32==64);
        offset+=bytes; start+=(bytes/48-1)*32;
    }
    EXPECT(size==start-0x3c00 && out==(int)packets+offset);
    u64 radial,next;__builtin_memcpy(&radial,headers[13]+48,8);
    __builtin_memcpy(&next,headers[interloper?14:15]+48,8);
    EXPECT((radial&0x3fff)+64==(next&0x3fff));
    EXPECT((radial>>37&0x3fff)!=(next>>37&0x3fff));
}
int main(void){test(0);test(1);layout_done();return 0;}
