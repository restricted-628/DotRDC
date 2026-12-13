/* Synthetic faces, real reader, manager and primitive builder. Capture the
 * packet at the sort boundary, without requiring a texture or display. */
#include "common.h"
#include "dreamcast/campaign_face.h"
#include <errno.h>
static volatile unsigned cases, failures;
static unsigned rng;
static void check(int ok) { ++cases; failures+=!ok; }
static u16 rects[3][4]={{0},{2,5,9,16},{4,7,14,22}};
static u8 patterns[1][8]={{2,1}};
static u16 records[5][4]={{0},{2,0x101,12,34},{0x8000,1,2,3},
                          {0x0204,0x102,5,6},{0x0200,0x102,3,4}};
static void *table[]={rects,patterns,records};
struct Quad_00245980 **faceSetIndex[]={(void *)table};
s32 func_0019A5C8(void) { ++rng; return 0; }
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
static unsigned issued, requests;
s32 SzText_LoadRequest(s32 cat,s32 id) { check(cat==7 && !id); ++requests; return 0x12000; }
s32 RhBase_GetUserGsAddress(void) { return 16; }
u16 SzText_InitClutManage(s16 a,s32 n) { check(a==16 && n==2); return 4; }
s32 SzText_DoRequest_Pipe(s32 p,s32 cat,s32 a,s32 *sz) {
    check(p==100 && cat==7 && a==20 && !sz); return 101;
}
s32 RhText_SetTextureFlush(s32 p) { check(p==101); return 102; }
s32 SzText_FreeRequest(s32 cat,s32 id) { check(cat==7 && id==-1); return 0; }
s32 ExAssignTexture(void *p,void *t,s32 mode) { check(p && t==(void *)0x12000 && mode==1); return 0; }
s32 ExAssignAlpha(void *p,s64 a) { check(p && a==0x44); return 0; }
s32 ExAssignClamp(void *p,s64 c) {
    u16 *r=rects[1+issued%2];
    check(p && (u64)c==(10ULL|((u64)r[1]<<4)|((u64)r[3]<<14)|((u64)r[0]<<24)|((u64)r[2]<<34)));
    return 0;
}
static u64 word(const u8 *p) { u64 n; __builtin_memcpy(&n,p,8); return n; }
s32 ExSortPrim_Pipe(s32 cursor,s32 prim,s32 ot,s32 z) {
    const u8 *p=(void *)prim;
    int anim=issued%2, alt=issued>=4;
    u16 *r=rects[1+anim];
    unsigned x=(0x6c0+10+(anim?(alt?5:3):12))*16;
    unsigned y=(0x720+18+(anim?(alt?6:4):34))*16;
    check(cursor==102+anim && !ot && !z);
    check(p[16]==128 && p[19]==128);
    for(unsigned i=0;i<4;++i) {
        u64 uv=word(p+24+16*i),xyz=word(p+32+16*i);
        check((uv&0x3fff)==(unsigned)r[(i&1)?3:1]*16 &&
              ((uv>>16)&0x3fff)==(unsigned)r[(i&2)?2:0]*16);
        check((u16)xyz==x+((i&1)?16*(r[3]-r[1]):0) &&
              (u16)(xyz>>16)==y+((i&2)?16*(r[2]-r[0]):0) &&
              ((xyz>>32)&0xffffff)==0xfffff8);
    }
    ++issued; return cursor+1;
}
#else
static int ready(void *context, unsigned resource) {
    check(resource==0);
    return *(int *)context;
}
#endif
__attribute__((noinline)) int dotr_face_result(void) { return failures!=0; }
int main(void) {
    struct { u8 slot,resource,pat,mask; u16 x,y; } req={255,0,0,2,10,18};
    ShFace_Init(3); check(gSh_FaceMode==3);
    for(unsigned i=0;i<8;++i) {
        req.slot=255; check(ShFace_Request(&req)==1 && req.slot==i);
    }
    req.slot=255; check(!ShFace_Request(&req) && req.slot==255);
    for(u8 i=0;i<7;++i) ShFace_Close(&i);
    req.slot=0; check(!ShFace_Request(&req));
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
    for(int i=0;i<3;++i) check(ShFace_Draw_Pipe(100)==104);
    check(rng==9 && requests==3 && issued==6);
    ShFace_Init(0); check(!gSh_FaceMode && ShFace_Draw_Pipe(100)==102);
    req.slot=255; check(ShFace_Request(&req) && req.slot==0);
#else
    dotr_campaign_face_part_t parts[2];
    int state=0;
    size_t n=99;
    check(dotr_campaign_face_capture(parts,2,&n,ready,&state)==-ENOTSUP);
    ShFace_Init(0);
    req.slot=255; check(ShFace_Request(&req) && req.slot==0);
    state=-EAGAIN;
    check(dotr_campaign_face_capture(parts,2,&n,ready,&state)==-EAGAIN);
    state=0;
    check(dotr_campaign_face_capture(parts,1,&n,ready,&state)==-ENOSPC);
    check(n==99 && !rng);
    for(int tick=0; tick<3; ++tick) {
        check(!dotr_campaign_face_capture(parts,2,&n,ready,&state) && n==2);
        check(rng==3*(tick+1));
        for(int i=0;i<2;++i) {
            const u16 *r=rects[i+1];
            check(parts[i].u0==r[1] && parts[i].v0==r[0] &&
                  parts[i].u1==r[3] && parts[i].v1==r[2]);
            check(!parts[i].resource && parts[i].x==10+(i?(tick==2?5:3):12) &&
                  parts[i].y==18+(i?(tick==2?6:4):34));
        }
    }
    ShFace_Close(&req.slot);
    check(!dotr_campaign_face_capture(parts,2,&n,ready,&state) && !n && rng==9);
#endif
    return dotr_face_result();
}
